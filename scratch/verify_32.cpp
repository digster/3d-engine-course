// scratch/verify_32.cpp — the numeric harness behind Lesson 3.2.
//
//   A. a/w is AFFINE in screen space, so interpolating a/w and 1/w and dividing
//      recovers the attribute EXACTLY. Affine interpolation of a does not.
//   B. The worked example: u = 0 at the near plane, u = 1 at the far plane, read
//      at the screen midpoint.
//   C. DEPTH IS THE CONTROL. Device depth must come out bit-identical whether or
//      not the perspective correction is applied to everything else — it was
//      already correct, so if it moves, the new code is wrong.
//   D. The 2-D path is untouched: with inv_w = 1 at every corner, the two
//      interpolation modes must produce identical pixels.
//   E. Tessellation convergence — how much subdivision affine interpolation needs
//      before the error stops being visible, measured in pixels.
//
// Build:
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_32.cpp src/gfx/{raster,framebuffer,depth_buffer,colour}.cpp \
//       -o scratch/verify_32

#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/mesh.hpp"
#include "gfx/raster.hpp"
#include "gfx/viewport.hpp"
#include "math/mat4.hpp"
#include "math/vec2.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    if (!ok) { ++failures; }
}

constexpr float k_pi = 3.14159265358979f;
constexpr int k_w = 320;
constexpr int k_h = 180;
// The floor scene draws through the WHOLE framebuffer — see main.cpp's
// k_full_viewport and scratch/fit_floor.cpp for why it cannot use the inset
// rectangle the Module 2 scenes use.
constexpr engine::viewport k_floor_vp{0.0f, 0.0f, static_cast<float>(k_w),
                                      static_cast<float>(k_h), 0.0f, 1.0f};
constexpr float k_fovy = 55.0f * k_pi / 180.0f;
constexpr float k_aspect = 16.0f / 9.0f;
constexpr float k_near = 0.3f;
constexpr float k_far = 100.0f;
constexpr Uint32 k_bg = 0xFF0C0E14u;

// ---------------------------------------------------------------------------
// A. Is a/w affine in screen space? Is a?
// ---------------------------------------------------------------------------

struct dvec3 { double x, y, z; };

struct proj_params { double f, aspect, A, B; };

[[nodiscard]] proj_params make_proj(double fovy, double aspect, double n, double fz)
{
    const double range = n - fz;
    return {1.0 / std::tan(fovy * 0.5), aspect, fz / range, fz * n / range};
}

[[nodiscard]] dvec3 to_ndc(const proj_params& p, dvec3 v)
{
    const double w = -v.z;
    return {(p.f / p.aspect) * v.x / w, p.f * v.y / w, (p.A * v.z + p.B) / w};
}

struct bary { double w0, w1, w2; };

[[nodiscard]] bary bary_at(double ax, double ay, double bx, double by, double cx, double cy,
                           double px, double py)
{
    const double area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    const double e0 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
    const double e1 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
    const double e2 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    return {e0 / area, e1 / area, e2 / area};
}

void test_affinity()
{
    std::printf("\nA. Is a/w affine in screen space? (raw a as the control)\n");

    const proj_params p = make_proj(k_fovy, k_aspect, k_near, k_far);

    std::mt19937 rng(20260801u);
    std::uniform_real_distribution<double> xy(-2.5, 2.5);
    std::uniform_real_distribution<double> z(-12.0, -1.0);
    std::uniform_real_distribution<double> u01(0.05, 0.9);
    std::uniform_real_distribution<double> coef(-1.5, 1.5);

    double worst_correct = 0.0;
    double worst_affine = 0.0;
    int samples = 0;

    for (int t = 0; t < 200000; ++t)
    {
        const dvec3 v[3] = {{xy(rng), xy(rng), z(rng)},
                            {xy(rng), xy(rng), z(rng)},
                            {xy(rng), xy(rng), z(rng)}};

        const dvec3 e1{v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z};
        const dvec3 e2{v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z};
        const dvec3 n{e1.y * e2.z - e1.z * e2.y,
                      e1.z * e2.x - e1.x * e2.z,
                      e1.x * e2.y - e1.y * e2.x};
        if (std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) < 1e-2) { continue; }
        const double d = n.x * v[0].x + n.y * v[0].y + n.z * v[0].z;

        const dvec3 ndc[3] = {to_ndc(p, v[0]), to_ndc(p, v[1]), to_ndc(p, v[2])};
        const double area2 = (ndc[1].x - ndc[0].x) * (ndc[2].y - ndc[0].y)
                           - (ndc[1].y - ndc[0].y) * (ndc[2].x - ndc[0].x);
        if (std::fabs(area2) < 1e-3) { continue; }

        // ANY attribute that is linear over the surface. A texture coordinate, a
        // vertex colour channel, a normal component — all of them are of this
        // form, which is why one derivation covers the lot.
        const double al = coef(rng), be = coef(rng), ga = coef(rng), de = coef(rng);
        auto attrib = [&](dvec3 q) { return al * q.x + be * q.y + ga * q.z + de; };

        const double a0 = attrib(v[0]), a1 = attrib(v[1]), a2 = attrib(v[2]);
        const double iw0 = -1.0 / v[0].z, iw1 = -1.0 / v[1].z, iw2 = -1.0 / v[2].z;

        double sfrac = u01(rng), ufrac = u01(rng);
        if (sfrac + ufrac > 0.95) { const double k = 0.95 / (sfrac + ufrac); sfrac *= k; ufrac *= k; }
        const double px = ndc[0].x + sfrac * (ndc[1].x - ndc[0].x) + ufrac * (ndc[2].x - ndc[0].x);
        const double py = ndc[0].y + sfrac * (ndc[1].y - ndc[0].y) + ufrac * (ndc[2].y - ndc[0].y);

        const dvec3 dir{px * p.aspect / p.f, py / p.f, -1.0};
        const double denom = n.x * dir.x + n.y * dir.y + n.z * dir.z;
        if (std::fabs(denom) < 1e-3) { continue; }
        const double tt = d / denom;
        if (tt <= 0.0) { continue; }
        const dvec3 hit{dir.x * tt, dir.y * tt, dir.z * tt};
        if (hit.z > -0.31 || hit.z < -100.0) { continue; }

        const double truth = attrib(hit);

        const bary b = bary_at(ndc[0].x, ndc[0].y, ndc[1].x, ndc[1].y, ndc[2].x, ndc[2].y, px, py);

        // Perspective-correct: interpolate a/w and 1/w, then divide.
        const double num = b.w0 * a0 * iw0 + b.w1 * a1 * iw1 + b.w2 * a2 * iw2;
        const double den = b.w0 * iw0 + b.w1 * iw1 + b.w2 * iw2;
        worst_correct = std::max(worst_correct, std::fabs(num / den - truth));

        // Affine: interpolate a directly. The control.
        const double naive = b.w0 * a0 + b.w1 * a1 + b.w2 * a2;
        worst_affine = std::max(worst_affine, std::fabs(naive - truth));
        ++samples;
    }

    std::printf("   %d well-conditioned samples\n", samples);
    std::printf("   worst |perspective-correct - truth| = %.3e   <- double-precision noise\n",
                worst_correct);
    std::printf("   worst |affine              - truth| = %.4f\n", worst_affine);
    check(worst_correct < 1e-9, "a/w interpolation recovers the attribute EXACTLY");
    check(worst_affine > 0.1, "affine interpolation does not");
}

// ---------------------------------------------------------------------------
// B. The worked example, by hand.
// ---------------------------------------------------------------------------

void test_worked_example()
{
    std::printf("\nB. Worked example: u = 0 at z_v = -1, u = 1 at z_v = -100\n");

    // Same edge as Lesson 3.1's worked example: x_view = 1 throughout, f/aspect
    // = 1, so x_ndc = 1/w exactly.
    const double w0 = 1.0, w1 = 100.0;
    const double x0 = 1.0 / w0, x1 = 1.0 / w1;
    const double xm = 0.5 * (x0 + x1);
    const double wm = 1.0 / xm;
    std::printf("   screen midpoint x_ndc = %.4f  ->  w = %.6f, z_v = %.6f\n", xm, wm, -wm);
    check(std::fabs(wm - 1.9801980198) < 1e-9, "the midpoint pixel is at w = 1.980198");

    // The attribute is linear along the edge in VIEW space, so u is the fraction
    // of the way from z_v = -1 to z_v = -100.
    const double truth = (wm - 1.0) / 99.0;
    std::printf("   true u there                     = %.7f\n", truth);

    const double affine = 0.5 * 0.0 + 0.5 * 1.0;
    std::printf("   affine  0.5*0 + 0.5*1            = %.7f   <- WRONG by %.1fx\n",
                affine, affine / truth);

    // Perspective-correct, longhand.
    const double iw0 = 1.0 / w0, iw1 = 1.0 / w1;
    const double num = 0.5 * (0.0 * iw0) + 0.5 * (1.0 * iw1);
    const double den = 0.5 * iw0 + 0.5 * iw1;
    std::printf("   u/w at the ends: %.4f and %.4f ; 1/w: %.4f and %.4f\n",
                0.0 * iw0, 1.0 * iw1, iw0, iw1);
    std::printf("   correct (%.4f) / (%.4f)      = %.7f   <- EXACT\n", num, den, num / den);

    check(std::fabs(truth - 0.0099009901) < 1e-9, "true u = 0.00990099");
    check(std::fabs(num - 0.005) < 1e-12, "numerator = 0.005");
    check(std::fabs(den - 0.505) < 1e-12, "denominator = 0.505");
    check(std::fabs(num / den - truth) < 1e-12, "0.005 / 0.505 is exactly the truth");
    check(std::fabs(affine / truth - 50.5) < 1e-6, "affine is 50.5x too far along the edge");
}

// ---------------------------------------------------------------------------
// C/D. The two regression controls, run through the REAL rasterizer.
// ---------------------------------------------------------------------------

[[nodiscard]] engine::vertex vtx(int x, int y, float z, float inv_w, float u, float v, Uint32 c)
{
    return engine::vertex{x, y, z, inv_w, u, v, c};
}

void test_depth_unchanged()
{
    std::printf("\nC. Depth is the control: it must NOT move when the correction lands\n");

    // A triangle with a strong w gradient — the case where the correction changes
    // colour the most, and must change depth not at all.
    const engine::vertex a = vtx(20, 20, 0.10f, 1.0f, 0.0f, 0.0f, engine::pack_argb(255, 0, 0));
    const engine::vertex b = vtx(300, 40, 0.90f, 0.01f, 1.0f, 0.0f, engine::pack_argb(0, 255, 0));
    const engine::vertex c = vtx(60, 170, 0.50f, 0.2f, 0.0f, 1.0f, engine::pack_argb(0, 0, 255));

    engine::framebuffer fb_a(k_w, k_h), fb_p(k_w, k_h);
    engine::depth_buffer db_a(k_w, k_h), db_p(k_w, k_h);
    fb_a.clear(k_bg); fb_p.clear(k_bg);
    db_a.clear(); db_p.clear();

    engine::fill_triangle(fb_a, &db_a, a, b, c,
                          engine::fill_style{.interp = engine::interpolation::affine});
    engine::fill_triangle(fb_p, &db_p, a, b, c,
                          engine::fill_style{.interp = engine::interpolation::perspective});

    int depth_differ = 0, colour_differ = 0;
    for (int y = 0; y < k_h; ++y)
    {
        for (int x = 0; x < k_w; ++x)
        {
            if (db_a.depth_at(x, y) != db_p.depth_at(x, y)) { ++depth_differ; }
            if (fb_a.pixel_at(x, y) != fb_p.pixel_at(x, y)) { ++colour_differ; }
        }
    }
    std::printf("   depth differs on %d px, colour differs on %d px\n", depth_differ, colour_differ);
    check(depth_differ == 0, "depth is BIT-IDENTICAL under both interpolation modes");
    check(colour_differ > 1000, "colour is not (so the correction is actually doing something)");
}

void test_2d_unchanged()
{
    std::printf("\nD. The 2-D path: inv_w = 1 everywhere, so both modes must agree\n");

    const engine::vertex a = vtx(30, 25, 0.0f, 1.0f, 0.0f, 0.0f, engine::pack_argb(255, 0, 0));
    const engine::vertex b = vtx(290, 60, 0.0f, 1.0f, 1.0f, 0.0f, engine::pack_argb(0, 255, 0));
    const engine::vertex c = vtx(80, 165, 0.0f, 1.0f, 0.0f, 1.0f, engine::pack_argb(0, 0, 255));

    engine::framebuffer fb_a(k_w, k_h), fb_p(k_w, k_h);
    fb_a.clear(k_bg); fb_p.clear(k_bg);
    engine::fill_triangle(fb_a, a, b, c,
                          engine::fill_style{.interp = engine::interpolation::affine});
    engine::fill_triangle(fb_p, a, b, c,
                          engine::fill_style{.interp = engine::interpolation::perspective});

    int differ = 0;
    int covered = 0;
    for (int y = 0; y < k_h; ++y)
    {
        for (int x = 0; x < k_w; ++x)
        {
            if (fb_p.pixel_at(x, y) != k_bg) { ++covered; }
            if (fb_a.pixel_at(x, y) != fb_p.pixel_at(x, y)) { ++differ; }
        }
    }
    std::printf("   %d px covered, %d differ\n", covered, differ);
    check(covered > 5000, "the triangle actually drew");
    check(differ == 0, "every 2-D pixel is unchanged by Lesson 3.2");
}

// ---------------------------------------------------------------------------
// E. The floor, and what tessellation buys.
// ---------------------------------------------------------------------------

constexpr float k_floor_x = 9.0f;
constexpr float k_floor_near = 6.0f;
constexpr float k_floor_far = -30.0f;
constexpr float k_floor_cell = 3.0f;

struct floor_geometry
{
    std::vector<engine::vec3> vertices;
    std::vector<engine::vec2> uvs;
    std::vector<std::uint16_t> indices;
    [[nodiscard]] engine::mesh view() const { return {vertices, indices, uvs}; }
};

[[nodiscard]] floor_geometry build_floor(int cells)
{
    floor_geometry g;
    const int n = cells + 1;
    for (int j = 0; j < n; ++j)
    {
        const float tz = static_cast<float>(j) / static_cast<float>(cells);
        const float z = k_floor_near + tz * (k_floor_far - k_floor_near);
        for (int i = 0; i < n; ++i)
        {
            const float tx = static_cast<float>(i) / static_cast<float>(cells);
            const float x = -k_floor_x + tx * (2.0f * k_floor_x);
            g.vertices.push_back({x, 0.0f, z});
            g.uvs.push_back({x / k_floor_cell, z / k_floor_cell});
        }
    }
    for (int j = 0; j < cells; ++j)
    {
        for (int i = 0; i < cells; ++i)
        {
            const auto v = [&](int ii, int jj) { return static_cast<std::uint16_t>(jj * n + ii); };
            g.indices.push_back(v(i, j));     g.indices.push_back(v(i, j + 1));
            g.indices.push_back(v(i + 1, j + 1));
            g.indices.push_back(v(i, j));     g.indices.push_back(v(i + 1, j + 1));
            g.indices.push_back(v(i + 1, j));
        }
    }
    return g;
}

[[nodiscard]] engine::mat4 floor_view()
{
    const engine::vec3 target{0.0f, 0.6f, 0.0f};
    const float el = 0.10f, r = 7.0f;
    const engine::vec3 eye = target + engine::vec3{0.0f, r * std::sin(el), r * std::cos(el)};
    return engine::look_at(eye, target, {0.0f, 1.0f, 0.0f});
}

/// Render the floor once, at the given tessellation and interpolation mode.
void render_floor(engine::framebuffer& fb, const floor_geometry& g, engine::interpolation interp)
{
    const engine::mat4 view = floor_view();
    const engine::mat4 proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);
    const engine::mesh m = g.view();

    std::vector<engine::vertex> sv(m.vertices.size());
    std::vector<bool> ok(m.vertices.size());
    for (std::size_t i = 0; i < m.vertices.size(); ++i)
    {
        const engine::vec3 vp = engine::xyz(view * engine::point(m.vertices[i]));
        const engine::vec4 clip = proj * engine::point(vp);
        ok[i] = clip.w > 0.05f;
        if (!ok[i]) { continue; }
        const engine::vec3 sp = k_floor_vp.to_screen(engine::perspective_divide(clip));
        const engine::vec2 uv = m.uv_at(i);
        sv[i] = engine::vertex{static_cast<int>(std::lround(sp.x)),
                               static_cast<int>(std::lround(sp.y)),
                               sp.z, 1.0f / clip.w, uv.x, uv.y, 0xFFFFFFFFu};
    }

    engine::depth_buffer db(k_w, k_h);
    db.clear();
    const engine::fill_style style{.interp = interp, .shade = engine::shading::uv_checker,
                                   .space = engine::blend_space::linear};
    for (std::size_t f = 0; f * 3 + 2 < m.indices.size(); ++f)
    {
        const std::size_t a = m.indices[f * 3], b = m.indices[f * 3 + 1], c = m.indices[f * 3 + 2];
        if (!ok[a] || !ok[b] || !ok[c]) { continue; }
        engine::fill_triangle(fb, &db, sv[a], sv[b], sv[c], style);
    }
}

/// The largest error affine interpolation makes in `u`, in CHECKER CELLS,
/// anywhere on the floor at this tessellation.
///
/// Measured instead of the pixel count because the pixel count SATURATES: once
/// the error exceeds half a cell the pattern is effectively scrambled, and two
/// scrambled two-colour images differ on about half their pixels no matter how
/// much more wrong one of them gets. You cannot be more wrong than a coin flip.
/// The uv error has no such ceiling and shows the real convergence.
[[nodiscard]] double max_uv_error(const floor_geometry& g)
{
    const engine::mat4 view = floor_view();
    const engine::mat4 proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);
    const engine::mesh m = g.view();

    std::vector<engine::vec3> ndc(m.vertices.size());
    std::vector<float> iw(m.vertices.size());
    std::vector<bool> ok(m.vertices.size());
    for (std::size_t i = 0; i < m.vertices.size(); ++i)
    {
        const engine::vec3 vp = engine::xyz(view * engine::point(m.vertices[i]));
        const engine::vec4 clip = proj * engine::point(vp);
        ok[i] = clip.w > 0.05f;
        if (!ok[i]) { continue; }
        ndc[i] = engine::perspective_divide(clip);
        iw[i] = 1.0f / clip.w;
    }

    double worst = 0.0;
    for (std::size_t f = 0; f * 3 + 2 < m.indices.size(); ++f)
    {
        const std::size_t idx[3] = {m.indices[f * 3], m.indices[f * 3 + 1], m.indices[f * 3 + 2]};
        if (!ok[idx[0]] || !ok[idx[1]] || !ok[idx[2]]) { continue; }

        // Sample the triangle's interior on a barycentric lattice. The maximum
        // deviation of a chord from a hyperbola is interior, not at a corner —
        // at the corners the two agree exactly, which is precisely why the error
        // is invisible if you only check vertices.
        constexpr int N = 12;
        for (int i = 0; i <= N; ++i)
        {
            for (int j = 0; i + j <= N; ++j)
            {
                const double b0 = static_cast<double>(N - i - j) / N;
                const double b1 = static_cast<double>(i) / N;
                const double b2 = static_cast<double>(j) / N;

                const double u0 = m.uv_at(idx[0]).x, u1 = m.uv_at(idx[1]).x, u2 = m.uv_at(idx[2]).x;
                const double affine = b0 * u0 + b1 * u1 + b2 * u2;
                const double num = b0 * u0 * iw[idx[0]] + b1 * u1 * iw[idx[1]] + b2 * u2 * iw[idx[2]];
                const double den = b0 * iw[idx[0]] + b1 * iw[idx[1]] + b2 * iw[idx[2]];
                worst = std::max(worst, std::fabs(affine - num / den));
            }
        }
    }
    return worst;
}

void test_tessellation()
{
    std::printf("\nE. What tessellation buys affine interpolation\n");
    std::printf("   cells   tris   covered px   affine-vs-correct px   %% wrong   max u error (cells)\n");

    int first = 0, last = 0;
    for (int cells : {1, 2, 4, 8, 16, 32})
    {
        const floor_geometry g = build_floor(cells);
        engine::framebuffer fb_a(k_w, k_h), fb_p(k_w, k_h);
        fb_a.clear(k_bg);
        fb_p.clear(k_bg);
        render_floor(fb_a, g, engine::interpolation::affine);
        render_floor(fb_p, g, engine::interpolation::perspective);

        int differ = 0, covered = 0;
        for (int y = 0; y < k_h; ++y)
        {
            for (int x = 0; x < k_w; ++x)
            {
                if (fb_p.pixel_at(x, y) != k_bg) { ++covered; }
                if (fb_a.pixel_at(x, y) != fb_p.pixel_at(x, y)) { ++differ; }
            }
        }
        std::printf("   %5d %6zu %12d %22d %8.1f %20.4f\n", cells, g.indices.size() / 3,
                    covered, differ, covered > 0 ? 100.0 * differ / covered : 0.0,
                    max_uv_error(g));
        if (cells == 1) { first = differ; }
        last = differ;
    }
    check(first > 400, "at 1x1 the floor is wrong over a large area");
    check(last > 0, "and even at 32x32 it is STILL not exact - subdivision converges, never arrives");
    check(last < first / 4, "but the error does fall steeply with subdivision");
}

/// Dump a framebuffer as a binary PPM, so the artifact can be LOOKED AT.
///
/// check-page.js and a pile of assertions cannot tell you whether a failure is
/// big enough to see — Lesson 3.1 learnt that the hard way — so the harness
/// leaves an image behind.
void dump_ppm(const engine::framebuffer& fb, const char* path)
{
    std::FILE* f = std::fopen(path, "wb");
    if (f == nullptr) { return; }
    std::fprintf(f, "P6\n%d %d\n255\n", k_w, k_h);
    for (int y = 0; y < k_h; ++y)
    {
        for (int x = 0; x < k_w; ++x)
        {
            const Uint32 c = fb.pixel_at(x, y);
            const unsigned char rgb[3] = {engine::red_of(c), engine::green_of(c), engine::blue_of(c)};
            std::fwrite(rgb, 1, 3, f);
        }
    }
    std::fclose(f);
}

void dump_images()
{
    const floor_geometry g = build_floor(1);
    engine::framebuffer fb_a(k_w, k_h), fb_p(k_w, k_h);
    fb_a.clear(k_bg);
    fb_p.clear(k_bg);
    render_floor(fb_a, g, engine::interpolation::affine);
    render_floor(fb_p, g, engine::interpolation::perspective);
    dump_ppm(fb_a, "scratch/floor_affine.ppm");
    dump_ppm(fb_p, "scratch/floor_perspective.ppm");

    const floor_geometry g8 = build_floor(8);
    engine::framebuffer fb_a8(k_w, k_h);
    fb_a8.clear(k_bg);
    render_floor(fb_a8, g8, engine::interpolation::affine);
    dump_ppm(fb_a8, "scratch/floor_affine_8.ppm");
    std::printf("\n   wrote scratch/floor_{affine,perspective,affine_8}.ppm\n");
}

} // namespace

int main()
{
    std::printf("=== Lesson 3.2 verification harness ===\n");
    test_affinity();
    test_worked_example();
    test_depth_unchanged();
    test_2d_unchanged();
    test_tessellation();
    dump_images();
    std::printf("\n%s  (%d failure%s)\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
