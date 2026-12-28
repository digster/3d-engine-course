// scratch/verify_37.cpp — the numeric harness behind Lesson 3.7.
//
//   A. THE MIRROR. mirror_direction is 1.8's reflect with the arrow turned round.
//      The sign identity, unit length, and the equal-angles property.
//   B. THE HALFWAY VECTOR IS A NORMAL — the one that would bounce l straight at v.
//      Checked by feeding h back into mirror_direction.
//   C. beta = alpha/2, EXACTLY, and therefore Blinn's exponent is ~4x Phong's.
//      Derived, then fitted numerically over a sweep.
//   D. PHONG'S CUT-OFF. NOT the mirror ray dipping below the surface — it never
//      does — but the eye falling outside the hemisphere the lobe covers at all.
//      The exact boundary, and how much of it is visible.
//   E. THE INCOMING COSINE. What classic Phong's missing n·l factor does.
//   F. VIEW DEPENDENCE, PREDICTED. On a plane the highlight sits where the mirror
//      ray from the eye meets it — a closed form, checked against a dense argmax.
//   G. PER-VERTEX SPECULAR LOSES THE HIGHLIGHT. Vertices vs the real surface.
//   H. ENERGY. Hemisphere integrals, and why a tighter highlight is a dimmer one.
//   I. BOUNDS. Nothing negative, nothing brighter than what lit it.
//
// Build (SDL3 headers and library come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_37.cpp src/gfx/{mesh,obj,clip,raster,framebuffer,depth_buffer,colour}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_37

#include "gfx/colour.hpp"
#include "gfx/light.hpp"
#include "gfx/mesh.hpp"
#include "math/mat4.hpp"
#include "math/vec3.hpp"

#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

namespace {

int failures = 0;
constexpr float PI = 3.14159265358979f;

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

void check_near(float got, float want, float tol, const char* what)
{
    const bool ok = std::fabs(got - want) <= tol;
    std::printf("  %s %-58s got %+.6f  want %+.6f\n", ok ? "ok  " : "FAIL", what,
                static_cast<double>(got), static_cast<double>(want));
    if (!ok) { ++failures; }
}

float deg(float radians) { return radians * 180.0f / PI; }

/// A unit vector in the x/y plane at `a` radians from +y (which plays the normal).
engine::vec3 in_plane(float a) { return {std::sin(a), std::cos(a), 0.0f}; }

/// The angle between two directions, in degrees.
float angle_deg(engine::vec3 a, engine::vec3 b)
{
    const float c = std::fmin(1.0f, std::fmax(-1.0f,
        engine::dot(engine::normalised(a), engine::normalised(b))));
    return deg(std::acos(c));
}

// ---------------------------------------------------------------------------

void section_a_mirror()
{
    std::printf("\nA. THE MIRROR: mirror_direction(n,l) == -reflect(l,n)\n");

    std::mt19937 rng(1337);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);

    float worst_sign = 0.0f;
    float worst_len = 0.0f;
    float worst_angle = 0.0f;
    for (int i = 0; i < 20000; ++i)
    {
        const engine::vec3 n = engine::normalised({u(rng), u(rng), u(rng)});
        const engine::vec3 l = engine::normalised({u(rng), u(rng), u(rng)});
        if (engine::length_squared(n) == 0.0f || engine::length_squared(l) == 0.0f) { continue; }

        const engine::vec3 r = engine::mirror_direction(n, l);
        const engine::vec3 minus_reflect = -engine::reflect(l, n);

        worst_sign = std::fmax(worst_sign, engine::length(r - minus_reflect));
        worst_len = std::fmax(worst_len, std::fabs(engine::length(r) - 1.0f));

        // A mirror preserves the angle to the normal: angle(n,R) == angle(n,l).
        worst_angle = std::fmax(worst_angle, std::fabs(angle_deg(n, r) - angle_deg(n, l)));
    }
    std::printf("     over 20000 random (n,l) pairs\n");
    check_near(worst_sign, 0.0f, 2e-6f, "worst |mirror_direction(n,l) + reflect(l,n)|");
    check_near(worst_len, 0.0f, 2e-6f, "worst | |R| - 1 |");
    check_near(worst_angle, 0.0f, 5e-3f, "worst |angle(n,R) - angle(n,l)| (degrees)");

    // The worked example the lesson carries by hand.
    const engine::vec3 n{0.0f, 1.0f, 0.0f};
    const engine::vec3 l = engine::normalised({0.6f, 0.8f, 0.0f});
    const engine::vec3 r = engine::mirror_direction(n, l);
    std::printf("     worked: n=(0,1,0)  l=(0.6,0.8,0)  ->  R=(%+.4f,%+.4f,%+.4f)\n",
                static_cast<double>(r.x), static_cast<double>(r.y), static_cast<double>(r.z));
    check_near(r.x, -0.6f, 1e-6f, "worked R.x");
    check_near(r.y, 0.8f, 1e-6f, "worked R.y");
    check_near(angle_deg(n, l), angle_deg(n, r), 1e-3f, "worked: equal angles to the normal");
}

void section_b_halfway()
{
    std::printf("\nB. THE HALFWAY VECTOR IS THE NORMAL THAT WOULD DO THE JOB\n");

    std::mt19937 rng(90210);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);

    float worst = 0.0f;
    int tested = 0;
    for (int i = 0; i < 20000; ++i)
    {
        const engine::vec3 l = engine::normalised({u(rng), u(rng), u(rng)});
        const engine::vec3 v = engine::normalised({u(rng), u(rng), u(rng)});
        if (engine::length_squared(l + v) < 1e-4f) { continue; }   // v == -l: undefined

        const engine::vec3 h = engine::halfway(l, v);
        // Mirror l about h and you must land exactly on v. That is what h IS.
        worst = std::fmax(worst, engine::length(engine::mirror_direction(h, l) - v));
        ++tested;
    }
    std::printf("     over %d random (l,v) pairs\n", tested);
    check_near(worst, 0.0f, 2e-5f, "worst |mirror_direction(h,l) - v|");

    // ...and the degenerate case returns zero rather than a maximal highlight.
    const engine::vec3 l{0.0f, 1.0f, 0.0f};
    const engine::vec3 h0 = engine::halfway(l, -l);
    check(h0 == engine::vec3{}, "halfway(l, -l) is the zero vector, not a normal");
    check_near(engine::blinn_term({0.0f, 1.0f, 0.0f}, l, -l, 32.0f), 0.0f, 0.0f,
               "...so the Blinn term there is exactly 0");
}

void section_c_exponents()
{
    std::printf("\nC. beta = alpha/2, AND THEREFORE q ~ 4p\n");

    // Coplanar geometry: the normal at angle 0, the light at `a`, the eye at `b`,
    // both measured in the same plane. alpha = angle(R, v), beta = angle(n, h).
    const engine::vec3 n{0.0f, 1.0f, 0.0f};
    float worst = 0.0f;
    for (int ia = -80; ia <= 80; ia += 5)
    {
        for (int ib = -80; ib <= 80; ib += 5)
        {
            const engine::vec3 l = in_plane(static_cast<float>(ia) * PI / 180.0f);
            const engine::vec3 v = in_plane(static_cast<float>(ib) * PI / 180.0f);
            const float alpha = angle_deg(engine::mirror_direction(n, l), v);
            const float beta = angle_deg(n, engine::halfway(l, v));
            worst = std::fmax(worst, std::fabs(beta - alpha * 0.5f));
        }
    }
    check_near(worst, 0.0f, 2e-3f, "worst |beta - alpha/2| over a 33x33 coplanar sweep (deg)");

    // So cos^p(alpha) vs cos^q(alpha/2): matching the two near the peak needs q = 4p,
    // because cos(x)^k ~ exp(-k x^2 / 2) and (alpha/2)^2 is a quarter of alpha^2.
    // Fitted rather than asserted: for each p, find the q minimising the worst
    // absolute difference over the lobe.
    std::printf("     fitting Blinn's exponent to Phong's, over alpha in [0, 90] deg\n");
    std::printf("       phong p   best blinn q   ratio   worst |difference|\n");
    for (const float p : {4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 128.0f})
    {
        float best_q = 0.0f;
        float best_err = 1e9f;
        for (float q = 0.5f * p; q <= 8.0f * p; q += 0.25f)
        {
            float err = 0.0f;
            for (int i = 0; i <= 900; ++i)
            {
                const float alpha = static_cast<float>(i) * 0.1f * PI / 180.0f;
                const float ph = std::pow(std::fmax(0.0f, std::cos(alpha)), p);
                const float bl = std::pow(std::fmax(0.0f, std::cos(alpha * 0.5f)), q);
                err = std::fmax(err, std::fabs(ph - bl));
            }
            if (err < best_err) { best_err = err; best_q = q; }
        }
        std::printf("       %8.0f   %12.2f   %5.2f   %.4f\n",
                    static_cast<double>(p), static_cast<double>(best_q),
                    static_cast<double>(best_q / p), static_cast<double>(best_err));
        check(best_q / p > 3.0f && best_q / p < 5.0f, "  ratio lands between 3x and 5x");
    }
}

void section_d_grazing()
{
    std::printf("\nD. PHONG'S GRAZING CUT-OFF\n");

    const engine::vec3 n{0.0f, 1.0f, 0.0f};

    // The boundary, derived: with signed in-plane angles a (light) and b (eye),
    // alpha = |a + b|, so Phong clamps to zero as soon as |a + b| > 90 degrees.
    // Both a and b are under 90, so this needs them on the SAME side — a grazing
    // light and a grazing view, which is a floor at sunset.
    // The claim is about the two ALIGNMENTS, before any exponent: dot(R,v) can go
    // negative while dot(n,h) cannot. Tested on the raw dot products, because a
    // powered term underflows a float to zero at extreme grazing and that would be
    // measuring the exponent rather than the geometry.
    int phong_clipped = 0;
    int halfway_negative = 0;
    int both_lit = 0;
    int first_cut = 1000;
    for (int ia = 1; ia <= 89; ++ia)
    {
        for (int ib = 1; ib <= 89; ++ib)
        {
            const engine::vec3 l = in_plane(static_cast<float>(ia) * PI / 180.0f);
            const engine::vec3 v = in_plane(static_cast<float>(ib) * PI / 180.0f);
            if (engine::dot(n, l) <= 0.0f || engine::dot(n, v) <= 0.0f) { continue; }
            ++both_lit;

            if (engine::dot(engine::mirror_direction(n, l), v) <= 0.0f)
            {
                ++phong_clipped;
                first_cut = std::min(first_cut, ia + ib);
            }
            if (engine::dot(n, engine::halfway(l, v)) <= 0.0f) { ++halfway_negative; }
        }
    }
    std::printf("     over %d (light, eye) pairs, both strictly above the surface:\n", both_lit);
    std::printf("       dot(R,v) <= 0 — Phong's highlight cut off — for %d of them (%.1f%%)\n",
                phong_clipped, 100.0 * phong_clipped / both_lit);
    std::printf("       dot(n,h) <= 0 — Blinn cut off — for %d of them (%.1f%%)\n",
                halfway_negative, 100.0 * halfway_negative / both_lit);
    check(first_cut == 90, "the cut-off begins exactly at a + b = 90 degrees");
    check(halfway_negative == 0, "dot(n,h) is NEVER negative while both l and v are above the surface");

    // WHERE IT IS ACTUALLY VISIBLE, which is the part worth being careful about.
    // At a high exponent the cut-off happens where both terms have already fallen to
    // nothing, and the difference is real but invisible. It shows on a BROAD lobe —
    // a satin floor, wet asphalt — under a low, grazing light. p = 2 and q = 8 are
    // the same tightness by §C's 4x rule.
    std::printf("     light at 80 deg from the normal (a low sun), eye sweeping.\n");
    std::printf("     Phong is cut off from eye = 10 deg onward. 8-bit is the encoded\n");
    std::printf("     value the screen would actually show (Lesson 1.6).\n");
    std::printf("       eye deg   alpha deg   phong p=2   8-bit    blinn q=8   8-bit\n");
    const engine::vec3 l = in_plane(80.0f * PI / 180.0f);
    for (const int ib : {0, 5, 9, 10, 15, 20, 30, 40, 60, 80})
    {
        const engine::vec3 v = in_plane(static_cast<float>(ib) * PI / 180.0f);
        const float alpha = angle_deg(engine::mirror_direction(n, l), v);
        const float ph = engine::phong_term(n, l, v, 2.0f);
        const float bl = engine::blinn_term(n, l, v, 8.0f);
        std::printf("       %7d   %9.2f   %9.5f   %5d    %9.5f   %5d\n", ib,
                    static_cast<double>(alpha),
                    static_cast<double>(ph), engine::linear_to_srgb_u8(ph),
                    static_cast<double>(bl), engine::linear_to_srgb_u8(bl));
    }

    // The rendered consequence, as an area rather than a sample: over a floor's worth
    // of viewing angles, how much of it does Phong paint black that Blinn does not?
    int visible = 0;
    int phong_black_blinn_not = 0;
    int worst_code = 0;
    for (int ib = 1; ib <= 89; ++ib)
    {
        const engine::vec3 v = in_plane(static_cast<float>(ib) * PI / 180.0f);
        ++visible;
        const Uint8 ph = engine::linear_to_srgb_u8(engine::phong_term(n, l, v, 2.0f));
        const Uint8 bl = engine::linear_to_srgb_u8(engine::blinn_term(n, l, v, 8.0f));
        if (ph == 0 && bl > 0)
        {
            ++phong_black_blinn_not;
            worst_code = std::max(worst_code, static_cast<int>(bl));
        }
    }
    std::printf("     of %d viewing angles above the surface, Phong is exactly black and\n", visible);
    std::printf("     Blinn is not for %d of them; the brightest such pixel is code %d/255.\n",
                phong_black_blinn_not, worst_code);
    check(worst_code > 20, "the cut-off removes a plainly visible amount of light, not a rounding error");
}

void section_e_incoming_cosine()
{
    std::printf("\nE. THE INCOMING COSINE (classic Phong leaves it off)\n");

    // The geometry that exposes it: light from the left, eye from the right, and a
    // surface whose normal sweeps between them — one meridian of a sphere. The
    // halfway vector is then straight up, fixed, and the terminator sits where the
    // normal is 90 degrees from the light.
    const engine::vec3 l = in_plane(-70.0f * PI / 180.0f);   // toward the light
    const engine::vec3 v = in_plane(+70.0f * PI / 180.0f);   // toward the eye
    constexpr float shininess = 8.0f;

    std::printf("     light 70 deg left of up, eye 70 deg right; the terminator is at 20 deg\n");
    std::printf("       normal deg    n.l       n.v      lit?    with n.l   classic (no n.l)\n");

    float worst_leak = 0.0f;
    float leak_at = 0.0f;
    for (int it = 0; it <= 90; it += 5)
    {
        const engine::vec3 n = in_plane(static_cast<float>(it) * PI / 180.0f);
        const float n_dot_l = engine::dot(n, l);
        const float n_dot_v = engine::dot(n, v);
        if (n_dot_v <= 0.0f) { continue; }   // not visible; nothing to argue about

        const float term = engine::blinn_term(n, l, v, shininess);
        const float correct = std::fmax(0.0f, n_dot_l) * term;
        const float classic = term;
        std::printf("       %10d  %+.4f   %+.4f   %-6s  %8.5f   %14.5f\n", it,
                    static_cast<double>(n_dot_l), static_cast<double>(n_dot_v),
                    n_dot_l > 0.0f ? "yes" : "NO",
                    static_cast<double>(correct), static_cast<double>(classic));
        if (n_dot_l <= 0.0f && classic - correct > worst_leak)
        {
            worst_leak = classic - correct;
            leak_at = static_cast<float>(it);
        }
    }
    std::printf("     worst leak onto UNLIT geometry: %.4f of full strength, at %.0f deg\n",
                static_cast<double>(worst_leak), static_cast<double>(leak_at));
    check(worst_leak > 0.5f,
          "without the factor, a >50%% highlight sits on geometry the light cannot reach");

    // How far the leak extends: every normal from the terminator to dot(n,h) = 0.
    int leaking = 0;
    int unlit_visible = 0;
    for (int it = 0; it <= 900; ++it)
    {
        const engine::vec3 n = in_plane(static_cast<float>(it) * 0.1f * PI / 180.0f);
        if (engine::dot(n, v) <= 0.0f) { continue; }
        if (engine::dot(n, l) > 0.0f) { continue; }
        ++unlit_visible;
        if (engine::blinn_term(n, l, v, shininess) > 1.0f / 255.0f) { ++leaking; }
    }
    std::printf("     of %d unlit-but-visible normals (0.1 deg steps), %d leak more than 1/255\n",
                unlit_visible, leaking);
    check(leaking > 0, "the leak covers a band of the surface, not a single direction");
}

void section_f_view_dependence()
{
    std::printf("\nF. VIEW DEPENDENCE, PREDICTED\n");

    // A horizontal plane at y = 0, lit by a directional light. For a viewer at `eye`,
    // the ideal (per-pixel) highlight sits at the point p where the halfway vector
    // equals the normal — i.e. where the direction to the eye IS the mirror direction.
    // That direction is FIXED by the light alone, so the peak is simply where the ray
    // from the eye along -R strikes the plane. Closed form, no search.
    const engine::vec3 n{0.0f, 1.0f, 0.0f};
    const engine::vec3 l = engine::normalised({0.4f, 0.8f, 0.45f});
    const engine::vec3 r = engine::mirror_direction(n, l);

    std::printf("     light l=(%.3f,%.3f,%.3f), mirror R=(%.3f,%.3f,%.3f)\n",
                static_cast<double>(l.x), static_cast<double>(l.y), static_cast<double>(l.z),
                static_cast<double>(r.x), static_cast<double>(r.y), static_cast<double>(r.z));
    std::printf("       eye                       predicted peak        argmax over 1601^2 grid   err\n");

    float worst = 0.0f;
    for (const engine::vec3 eye : {engine::vec3{0.0f, 3.0f, 6.0f},
                                   engine::vec3{4.0f, 3.0f, 6.0f},
                                   engine::vec3{-4.0f, 5.0f, 2.0f},
                                   engine::vec3{0.0f, 1.5f, 8.0f}})
    {
        // p = eye - t*R with p.y = 0  =>  t = eye.y / R.y.
        const float t = eye.y / r.y;
        const engine::vec3 predicted = eye - r * t;

        // Brute force: the surface point whose Blinn term is largest.
        engine::vec3 best{};
        float best_term = -1.0f;
        for (int ix = -800; ix <= 800; ++ix)
        {
            for (int iz = -800; iz <= 800; ++iz)
            {
                const engine::vec3 p{static_cast<float>(ix) * 0.02f, 0.0f,
                                     static_cast<float>(iz) * 0.02f};
                const engine::vec3 v = engine::normalised(eye - p);
                const float term = engine::blinn_term(n, l, v, 64.0f);
                if (term > best_term) { best_term = term; best = p; }
            }
        }
        const float err = engine::length(best - predicted);
        worst = std::fmax(worst, err);
        std::printf("       (%+5.1f,%+5.1f,%+5.1f)   (%+7.3f,%+7.3f)   (%+7.3f,%+7.3f)      %.4f\n",
                    static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z),
                    static_cast<double>(predicted.x), static_cast<double>(predicted.z),
                    static_cast<double>(best.x), static_cast<double>(best.z),
                    static_cast<double>(err));
    }
    // The grid step is 0.02, so the argmax cannot be closer than half a step in each
    // axis: sqrt(2)*0.01 = 0.0141. Anything under one full step is agreement.
    check(worst < 0.021f, "predicted peak matches the argmax to within one grid step");

    // And the counterpart claim: Lambert does NOT move. Same sweep, diffuse only.
    float lambert_spread = 0.0f;
    const engine::vec3 probe{1.0f, 0.0f, -0.5f};
    float first = -1.0f;
    for (const engine::vec3 eye : {engine::vec3{0.0f, 3.0f, 6.0f},
                                   engine::vec3{4.0f, 3.0f, 6.0f},
                                   engine::vec3{-4.0f, 5.0f, 2.0f}})
    {
        const engine::vec3 v = engine::normalised(eye - probe);
        const engine::linear_rgb c = engine::shade({0.8f, 0.8f, 0.8f}, n, v,
                                                   engine::lighting{{-l, {1, 1, 1}, 1.0f}, {0, 0, 0}});
        if (first < 0.0f) { first = c.r; }
        lambert_spread = std::fmax(lambert_spread, std::fabs(c.r - first));
    }
    check_near(lambert_spread, 0.0f, 0.0f,
               "with a black highlight, three eye positions give the SAME value, bit for bit");
}

/// The highest specular value anywhere on the analytic torus, for a given eye and
/// exponent. The ground truth the mesh is trying to approximate.
float torus_surface_peak(engine::vec3 eye, engine::vec3 l, float shininess,
                         float major = 1.0f, float minor = 0.4f)
{
    float peak = 0.0f;
    constexpr int NU = 1440;
    constexpr int NV = 720;
    for (int iu = 0; iu < NU; ++iu)
    {
        const float u = static_cast<float>(iu) / NU * 2.0f * PI;
        const engine::vec3 ring{std::cos(u), 0.0f, -std::sin(u)};
        for (int iv = 0; iv < NV; ++iv)
        {
            const float w = static_cast<float>(iv) / NV * 2.0f * PI;
            const engine::vec3 nrm = ring * std::cos(w) + engine::vec3{0.0f, std::sin(w), 0.0f};
            const engine::vec3 pos = ring * major + nrm * minor;
            peak = std::fmax(peak, engine::blinn_term(nrm, l, engine::normalised(eye - pos),
                                                      shininess));
        }
    }
    return peak;
}

void section_g_per_vertex()
{
    std::printf("\nG. PER-VERTEX SPECULAR IS THE WRONG PLACE FOR IT\n");

    const engine::vec3 eye{0.0f, 1.2f, 4.0f};
    const engine::vec3 l = engine::normalised({0.55f, 0.7f, 0.45f});

    // ---- G1. The chord error, which is the real failure ----------------------
    //
    // Evaluating at vertices and INTERPOLATING is a chord drawn under a curve — the
    // same shape as Lesson 2.4's sub-pixel bias and 3.2's affine texturing. Compare
    // it against evaluating at the interpolated normal, which is what Lesson 3.8
    // will do, sampled uniformly in barycentric coordinates over every triangle.
    const engine::mesh_data torus = engine::make_torus(48, 24, 1.0f, 0.4f);
    const engine::mesh m = torus.view();

    std::printf("     torus 48x24 (%zu vertices, %zu triangles), eye (0,1.2,4)\n",
                m.vertices.size(), m.indices.size() / 3);
    std::printf("     per-VERTEX (interpolate the answer) vs per-PIXEL (interpolate the normal):\n");
    std::printf("       shininess   worst error   mean error   samples over 1/255   of lit area\n");

    constexpr int STEPS = 16;   // barycentric sampling grid per triangle
    for (const float p : {4.0f, 8.0f, 32.0f, 64.0f, 128.0f})
    {
        double worst = 0.0;
        double total = 0.0;
        long counted = 0;
        long over = 0;
        long lit = 0;
        for (std::size_t f = 0; f * 3 + 2 < m.indices.size(); ++f)
        {
            const std::size_t ia = m.indices[f * 3 + 0];
            const std::size_t ib = m.indices[f * 3 + 1];
            const std::size_t ic = m.indices[f * 3 + 2];
            const engine::vec3 n0 = engine::normalised(m.normal_at(ia));
            const engine::vec3 n1 = engine::normalised(m.normal_at(ib));
            const engine::vec3 n2 = engine::normalised(m.normal_at(ic));
            const engine::vec3 p0 = m.vertices[ia];
            const engine::vec3 p1 = m.vertices[ib];
            const engine::vec3 p2 = m.vertices[ic];

            const float s0 = engine::blinn_term(n0, l, engine::normalised(eye - p0), p);
            const float s1 = engine::blinn_term(n1, l, engine::normalised(eye - p1), p);
            const float s2 = engine::blinn_term(n2, l, engine::normalised(eye - p2), p);

            for (int i = 0; i <= STEPS; ++i)
            {
                for (int j = 0; i + j <= STEPS; ++j)
                {
                    const float w0 = static_cast<float>(i) / STEPS;
                    const float w1 = static_cast<float>(j) / STEPS;
                    const float w2 = 1.0f - w0 - w1;

                    const float per_vertex = w0 * s0 + w1 * s1 + w2 * s2;
                    const engine::vec3 np = engine::normalised(n0 * w0 + n1 * w1 + n2 * w2);
                    const engine::vec3 pp = p0 * w0 + p1 * w1 + p2 * w2;
                    const float per_pixel =
                        engine::blinn_term(np, l, engine::normalised(eye - pp), p);

                    const double d = std::fabs(static_cast<double>(per_vertex - per_pixel));
                    worst = std::fmax(worst, d);
                    total += d;
                    ++counted;
                    if (per_vertex > 1.0f / 255.0f || per_pixel > 1.0f / 255.0f) { ++lit; }
                    if (d > 1.0 / 255.0) { ++over; }
                }
            }
        }
        std::printf("       %9.0f   %11.5f   %10.5f   %18ld   %8.1f%%\n",
                    static_cast<double>(p), worst, total / counted, over,
                    100.0 * over / (lit ? lit : 1));
        if (p >= 32.0f)
        {
            check(worst > 0.25, "  the two disagree by more than a quarter of full strength");
        }
    }

    // ---- G2. And on a coarse mesh the peak is simply MISSED -------------------
    std::printf("     the peak the mesh can find at all, by tessellation (shininess 64):\n");
    const float truth = torus_surface_peak(eye, l, 64.0f);
    std::printf("       true peak on the analytic surface: %.5f\n", static_cast<double>(truth));
    std::printf("       major x minor   vertices   best vertex value   fraction of the peak\n");
    for (const auto [mj, mn] : {std::pair{8, 6}, std::pair{12, 8}, std::pair{24, 12},
                                std::pair{48, 24}, std::pair{96, 48}})
    {
        const engine::mesh_data t = engine::make_torus(mj, mn, 1.0f, 0.4f);
        const engine::mesh tv = t.view();
        float best = 0.0f;
        for (std::size_t i = 0; i < tv.vertices.size(); ++i)
        {
            best = std::fmax(best, engine::blinn_term(engine::normalised(tv.normal_at(i)), l,
                                                      engine::normalised(eye - tv.vertices[i]),
                                                      64.0f));
        }
        std::printf("       %5d x %-5d   %8zu   %17.5f   %19.1f%%\n", mj, mn,
                    tv.vertices.size(), static_cast<double>(best),
                    100.0 * best / truth);
        if (mj == 8) { check(best < 0.5f * truth, "  at 8x6 the mesh finds under half the peak"); }
    }

    // ---- G3. …and it FLICKERS, which is what makes it unshippable ------------
    //
    // A torus is a solid of revolution about y, so spinning it about y cannot change
    // the true peak by one bit. Anything the per-vertex version does here is an
    // artifact of where the vertices happen to be.
    std::printf("     spinning a 12x8 torus about y in 0.25 deg steps, shininess 64:\n");
    const engine::mesh_data coarse = engine::make_torus(12, 8, 1.0f, 0.4f);
    const engine::mesh cv = coarse.view();
    float vmin = 1e9f;
    float vmax = -1e9f;
    for (int step = 0; step <= 120; ++step)   // 30 deg = a full period of 12-fold symmetry
    {
        const engine::mat3 rot = engine::rotation_y(static_cast<float>(step) * 0.25f * PI / 180.0f);
        float peak = 0.0f;
        for (std::size_t i = 0; i < cv.vertices.size(); ++i)
        {
            peak = std::fmax(peak, engine::blinn_term(engine::normalised(rot * cv.normal_at(i)), l,
                                                      engine::normalised(eye - rot * cv.vertices[i]),
                                                      64.0f));
        }
        vmin = std::fmin(vmin, peak);
        vmax = std::fmax(vmax, peak);
    }
    std::printf("       per-vertex peak swings %.5f .. %.5f  (ratio %.1fx)\n",
                static_cast<double>(vmin), static_cast<double>(vmax),
                static_cast<double>(vmax / (vmin > 0.0f ? vmin : 1.0f)));
    std::printf("       the true peak does not move at all: %.5f\n", static_cast<double>(truth));
    check(vmax / vmin > 2.0f, "the per-vertex peak swings by more than 2x as the object turns");

    // The demo's hero object is worse still: twelve vertices for the whole shape.
    const engine::mesh ico = engine::icosahedron_mesh();
    float ico_peak = 0.0f;
    for (std::size_t i = 0; i < ico.vertices.size(); ++i)
    {
        ico_peak = std::fmax(ico_peak,
            engine::blinn_term(engine::normalised(ico.vertices[i]), l,
                               engine::normalised(eye - ico.vertices[i]), 64.0f));
    }
    std::printf("     the icosahedron has %zu vertices; best value anywhere on it: %.5f\n",
                ico.vertices.size(), static_cast<double>(ico_peak));
}

void section_h_energy()
{
    std::printf("\nH. ENERGY: a tighter highlight is a DIMMER surface\n");

    // Integrate the lobe over the hemisphere by quadrature. Two integrals, because
    // there are two honest questions:
    //   (1) the bare directional integral,  \int cos^p(a) dw          = 2pi/(p+1)
    //   (2) with the outgoing cosine,       \int cos^p(a) cos(a) dw   = 2pi/(p+2)
    // (2) is the one a BRDF must satisfy, and it is the standard (p+2)/(2pi) factor.
    std::printf("       p     integral cos^p dw   2pi/(p+1)   with cos    2pi/(p+2)   peak\n");
    for (const float p : {1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 128.0f})
    {
        constexpr int N = 200000;
        double bare = 0.0;
        double weighted = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const double a = (i + 0.5) / N * (PI / 2.0);
            const double c = std::cos(a);
            const double dw = 2.0 * PI * std::sin(a) * (PI / 2.0) / N;
            bare += std::pow(c, p) * dw;
            weighted += std::pow(c, p) * c * dw;
        }
        std::printf("       %5.0f   %17.6f   %9.6f   %9.6f   %9.6f   %.4f\n",
                    static_cast<double>(p), bare, 2.0 * PI / (p + 1.0),
                    weighted, 2.0 * PI / (p + 2.0), 1.0);
        const bool ok = std::fabs(bare - 2.0 * PI / (p + 1.0)) < 1e-4
                     && std::fabs(weighted - 2.0 * PI / (p + 2.0)) < 1e-4;
        if (!ok) { ++failures; std::printf("       FAIL: quadrature disagrees with the closed form\n"); }
    }
    check(true, "both closed forms confirmed by quadrature at every exponent above");

    // The claim, stated as a ratio: doubling the exponent roughly halves the light
    // the surface sends out, while the PEAK stays at exactly 1.0.
    const double e32 = 2.0 * PI / (32.0 + 2.0);
    const double e64 = 2.0 * PI / (64.0 + 2.0);
    std::printf("       p=32 -> 64: total reflected light x%.3f, peak x%.3f\n",
                e64 / e32, 1.0);
    check(e64 / e32 < 0.55 && e64 / e32 > 0.5,
          "doubling the exponent roughly halves the reflected energy, peak unchanged");

    // The usual approximate normalisation for the Blinn form, for reference.
    for (const float m : {4.0f, 32.0f, 256.0f})
    {
        std::printf("       (m+8)/(8pi) at m=%-4.0f = %.4f   (Blinn's usual approximation)\n",
                    static_cast<double>(m), static_cast<double>((m + 8.0f) / (8.0f * PI)));
    }
}

void section_i_bounds()
{
    std::printf("\nI. BOUNDS\n");

    std::mt19937 rng(4242);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    std::uniform_real_distribution<float> pos(0.0f, 1.0f);

    const engine::lighting lights{{engine::normalised({0.2f, -0.9f, -0.3f}), {1.0f, 0.97f, 0.90f}, 1.0f},
                                  {0.06f, 0.07f, 0.10f}};
    const engine::specular surf{{0.9f, 0.9f, 0.9f}, 48.0f};

    float lowest = 1e9f;
    float highest = -1e9f;
    float worst_over = 0.0f;
    for (int i = 0; i < 200000; ++i)
    {
        const engine::vec3 n{u(rng), u(rng), u(rng)};
        const engine::vec3 v{u(rng), u(rng), u(rng)};
        const engine::linear_rgb albedo{pos(rng), pos(rng), pos(rng)};
        for (const engine::specular_model model : {engine::specular_model::none,
                                                   engine::specular_model::phong,
                                                   engine::specular_model::blinn})
        {
            const engine::linear_rgb c = engine::shade(albedo, n, v, lights, surf, model);
            lowest = std::fmin(lowest, std::fmin(c.r, std::fmin(c.g, c.b)));
            highest = std::fmax(highest, std::fmax(c.r, std::fmax(c.g, c.b)));

            // Ceiling: albedo*(key + ambient) + specular*key, per channel, with both
            // cosines at their maxima. Nothing may exceed it.
            const float key = lights.key.colour.r * lights.key.intensity;
            const float ceiling = albedo.r * (key + lights.ambient.r) + surf.colour.r * key;
            worst_over = std::fmax(worst_over, c.r - ceiling);
        }
    }
    std::printf("     over 200000 random (normal, eye, albedo) x 3 models\n");
    check(lowest >= 0.0f, "no channel is ever negative");
    check_near(worst_over, 0.0f, 1e-6f, "no channel exceeds albedo*(key+ambient) + specular*key");
    std::printf("     range seen: %.4f .. %.4f  (1.0 is white; above it is HDR, and clamps)\n",
                static_cast<double>(lowest), static_cast<double>(highest));

    // A black highlight must reproduce Lesson 3.6 EXACTLY — the same bits, not merely
    // the same picture. This is the claim that lets 3.7 ship without re-verifying 3.6.
    int differ = 0;
    std::mt19937 rng2(777);
    for (int i = 0; i < 100000; ++i)
    {
        const engine::vec3 n{u(rng2), u(rng2), u(rng2)};
        const engine::vec3 v{u(rng2), u(rng2), u(rng2)};
        const engine::linear_rgb albedo{pos(rng2), pos(rng2), pos(rng2)};
        const engine::linear_rgb lit = engine::shade(albedo, n, v, lights, {}, engine::specular_model::blinn);

        // 3.6's arithmetic, written out.
        const engine::vec3 nn = engine::normalised_or(n, {});
        const float ndl = engine::lambert(nn, lights.key.to_light());
        const float kr = lights.key.colour.r * lights.key.intensity * ndl + lights.ambient.r;
        if (lit.r != albedo.r * kr) { ++differ; }
    }
    std::printf("     black highlight vs 3.6's arithmetic: %d of 100000 differ\n", differ);
    check(differ == 0, "a default `specular` reproduces Lesson 3.6 BIT FOR BIT");
}

} // namespace

int main()
{
    std::printf("verify_37 — specular, the mirror, and the halfway vector\n");
    section_a_mirror();
    section_b_halfway();
    section_c_exponents();
    section_d_grazing();
    section_e_incoming_cosine();
    section_f_view_dependence();
    section_g_per_vertex();
    section_h_energy();
    section_i_bounds();

    std::printf("\n%s — %d failure(s)\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES", failures);
    return failures == 0 ? 0 : 1;
}
