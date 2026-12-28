// scratch/verify_33.cpp — the numeric harness behind Lesson 3.3.
//
//   A. The near plane IS z_clip = 0. Solve A*z_v + B = 0 against the real
//      projection matrix and confirm it lands at z_v = -near, exactly.
//   B. w >= 0 is a DIFFERENT plane — the one through the eye. Measure how big a
//      screen coordinate survives that test but not this one.
//   C. The crossing parameter. t = da/(da-db) must equal the view-space answer
//      (z_a + near)/(z_a - z_b), because far/(near-far) cancels — and the
//      clipped vertex must land exactly on z_clip = 0.
//   D. Attributes at a new vertex match the RAY-PLANE truth, computed
//      independently in view space and pushed through the projection.
//   E. The worked example the lesson quotes, to the last digit — including where
//      the behind-the-eye vertex lands if you let the divide run.
//   F. Sutherland-Hodgman's four cases: 3 in -> 3 out, 2 in -> 4 out,
//      1 in -> 3 out, 0 in -> 0 out. Winding preserved in all of them.
//   G. THE REGRESSION THAT MATTERS: when nothing straddles the plane, clipping
//      must produce BIT-IDENTICAL pixels to not clipping. A fix that changes the
//      picture where there was no bug is not a fix.
//   H. The floor scene, swept: at what distance the first triangle straddles,
//      how many pixels `drop` loses, and that `clip` never loses a triangle.
//
// Build (SDL3 headers come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_33.cpp src/gfx/{clip,raster,framebuffer,depth_buffer,colour}.cpp \
//       -o scratch/verify_33

#include "gfx/clip.hpp"
#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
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

// The demo's numbers, copied from main.cpp. The floor scene draws through the
// WHOLE framebuffer (main.cpp's k_full_viewport).
constexpr float k_fovy = 55.0f * k_pi / 180.0f;
constexpr float k_aspect = 16.0f / 9.0f;
constexpr float k_near = 0.3f;
constexpr float k_far = 100.0f;
constexpr engine::viewport k_vp{0.0f, 0.0f, static_cast<float>(k_w),
                                static_cast<float>(k_h), 0.0f, 1.0f};

// main.cpp's floor, verbatim.
constexpr float k_floor_x = 9.0f;
constexpr float k_floor_near = 6.0f;
constexpr float k_floor_far = -30.0f;
constexpr float k_floor_cell = 3.0f;

const engine::mat4 k_proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);

// ---- main.cpp's pipeline, mirrored -----------------------------------------

struct screen_point { engine::vec2 xy; float depth; float inv_w; };

[[nodiscard]] engine::vec4 to_clip(engine::vec3 v_view)
{
    return k_proj * engine::point(v_view);
}

[[nodiscard]] screen_point screen_from_clip(const engine::vec4& clip)
{
    const float w = (clip.w == 0.0f) ? 1.0e-6f : clip.w;
    const engine::vec3 ndc = engine::perspective_divide({clip.x, clip.y, clip.z, w});
    const engine::vec3 s = k_vp.to_screen(ndc);
    return {{s.x, s.y}, s.z, 1.0f / w};
}

[[nodiscard]] int to_pixel(float f)
{
    constexpr float k_wild = 8000.0f;
    if (std::isnan(f)) { return 0; }
    return static_cast<int>(std::lround(std::clamp(f, -k_wild, k_wild)));
}

[[nodiscard]] engine::vertex to_vertex(const engine::clip_vertex& cv)
{
    const screen_point s = screen_from_clip(cv.position);
    return engine::vertex{to_pixel(s.xy.x), to_pixel(s.xy.y),
                          s.depth, s.inv_w, cv.uv.x, cv.uv.y, cv.colour};
}

// The demo's orbit camera (main.cpp's orbit_camera), for the floor sweep.
[[nodiscard]] engine::mat4 floor_view(float radius, float azimuth, float elevation)
{
    const engine::vec3 target{0.0f, 0.6f, 0.0f};
    const engine::vec3 eye = target + engine::vec3{radius * std::cos(elevation) * std::sin(azimuth),
                                                   radius * std::sin(elevation),
                                                   radius * std::cos(elevation) * std::cos(azimuth)};
    return engine::look_at(eye, target, {0.0f, 1.0f, 0.0f});
}

struct floor_mesh
{
    std::vector<engine::vec3> vertices;
    std::vector<engine::vec2> uvs;
    std::vector<std::uint16_t> indices;
};

/// A vertical wall running alongside the camera — the corridor case.
///
/// The ground plane turns out to be a MISLEADING subject for the "does
/// subdivision help?" question, and finding that out was the whole point of
/// measuring: the strip of floor that straddles the near plane is the strip under
/// and behind your feet, so once the tessellation is fine enough that strip falls
/// off the bottom of the frame and dropping it costs nothing. A wall you are
/// walking past has the straddling strip at the SIDE of the screen, where you are
/// looking, and that is the case the lesson's claim is really about.
[[nodiscard]] floor_mesh build_wall(int cells)
{
    constexpr float k_wall_x = -1.5f;    // 1.5 units to the left of the camera's path
    constexpr float k_wall_top = 3.5f;
    constexpr float k_wall_near = 8.0f;
    constexpr float k_wall_far = -12.0f;

    floor_mesh g;
    const int n = cells + 1;
    for (int j = 0; j < n; ++j)
    {
        const float ty = static_cast<float>(j) / static_cast<float>(cells);
        const float y = ty * k_wall_top;
        for (int i = 0; i < n; ++i)
        {
            const float tz = static_cast<float>(i) / static_cast<float>(cells);
            const float z = k_wall_near + tz * (k_wall_far - k_wall_near);
            g.vertices.push_back({k_wall_x, y, z});
            g.uvs.push_back({z / k_floor_cell, y / k_floor_cell});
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

[[nodiscard]] floor_mesh build_floor(int cells)
{
    floor_mesh g;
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

enum class mode { drop, none, clip };

struct render_result
{
    int input = 0;
    int straddling = 0;
    int behind = 0;
    int output = 0;
    int covered = 0;     ///< pixels the floor actually painted
};

/// Render the floor exactly the way main.cpp does, and report what happened.
render_result render_floor(engine::framebuffer& fb, engine::depth_buffer& db,
                           const floor_mesh& g, const engine::mat4& view, mode m)
{
    constexpr Uint32 k_bg = 0xFF0C0E14u;
    fb.clear(k_bg);
    db.clear();

    std::vector<engine::vec4> clip_pos;
    clip_pos.reserve(g.vertices.size());
    for (const engine::vec3& v : g.vertices)
    {
        clip_pos.push_back(to_clip(engine::xyz(view * engine::point(v))));
    }

    render_result r;
    const engine::fill_style style{engine::interpolation::perspective,
                                   engine::shading::uv_checker,
                                   engine::blend_space::linear};

    for (std::size_t f = 0; f * 3 + 2 < g.indices.size(); ++f)
    {
        const std::size_t a = g.indices[f * 3 + 0];
        const std::size_t b = g.indices[f * 3 + 1];
        const std::size_t c = g.indices[f * 3 + 2];
        ++r.input;

        const engine::clip_vertex src[3] = {{clip_pos[a], g.uvs[a], 0xFFFFFFFFu},
                                            {clip_pos[b], g.uvs[b], 0xFFFFFFFFu},
                                            {clip_pos[c], g.uvs[c], 0xFFFFFFFFu}};
        int outside = 0;
        for (const engine::clip_vertex& v : src)
        {
            if (engine::near_distance(v.position) < 0.0f) { ++outside; }
        }
        if (outside == 3)      { ++r.behind; }
        else if (outside > 0)  { ++r.straddling; }

        engine::clip_vertex poly[engine::k_clip_max_vertices];
        std::size_t n = 0;
        switch (m)
        {
        case mode::clip: n = engine::clip_polygon_near(src, poly); break;
        case mode::drop: if (outside == 0) { poly[0] = src[0]; poly[1] = src[1]; poly[2] = src[2]; n = 3; } break;
        case mode::none: poly[0] = src[0]; poly[1] = src[1]; poly[2] = src[2]; n = 3; break;
        }

        for (std::size_t k = 2; k < n; ++k)
        {
            engine::fill_triangle(fb, &db, to_vertex(poly[0]), to_vertex(poly[k - 1]),
                                  to_vertex(poly[k]), style);
            ++r.output;
        }
    }

    for (int y = 0; y < k_h; ++y)
    {
        const Uint32* const row = fb.row(y);
        for (int x = 0; x < k_w; ++x) { if (row[x] != k_bg) { ++r.covered; } }
    }
    return r;
}

[[nodiscard]] int differing_pixels(const engine::framebuffer& a, const engine::framebuffer& b)
{
    int n = 0;
    for (int y = 0; y < k_h; ++y)
    {
        const Uint32* const ra = a.row(y);
        const Uint32* const rb = b.row(y);
        for (int x = 0; x < k_w; ++x) { if (ra[x] != rb[x]) { ++n; } }
    }
    return n;
}

} // namespace

int main()
{
    std::printf("\n=== A. the near plane is z_clip = 0 ===\n");
    {
        // The projection's depth row, read back out of the matrix rather than
        // re-derived, so this checks the CODE and not the algebra.
        const float A = k_proj.c2.z;
        const float B = k_proj.c3.z;
        std::printf("  A = %.8f   B = %.8f   (-B/A = %.8f)\n",
                    static_cast<double>(A), static_cast<double>(B),
                    static_cast<double>(-B / A));

        const engine::vec4 at_near = to_clip({0.0f, 0.0f, -k_near});
        const engine::vec4 at_far = to_clip({0.0f, 0.0f, -k_far});
        std::printf("  z_v = -near -> z_clip = %.9f, w = %.6f, z_ndc = %.9f\n",
                    static_cast<double>(at_near.z), static_cast<double>(at_near.w),
                    static_cast<double>(at_near.z / at_near.w));
        std::printf("  z_v = -far  -> z_clip = %.6f,  w = %.6f, z_ndc = %.9f\n",
                    static_cast<double>(at_far.z), static_cast<double>(at_far.w),
                    static_cast<double>(at_far.z / at_far.w));

        check(std::fabs(at_near.z) < 1e-6f, "z_clip is 0 exactly at z_view = -near");
        check(std::fabs(at_near.z / at_near.w) < 1e-6f, "device depth is 0 there");
        check(std::fabs(at_far.z / at_far.w - 1.0f) < 1e-5f, "device depth is 1 at the far plane");
        // z_clip = A*z_v + B = 0 solves to z_v = -B/A, and that must be MINUS
        // near: the plane is `near` units in FRONT of an eye that looks down -z.
        check(std::fabs(-B / A + k_near) < 1e-5f, "-B/A = -near (in front of the eye)");

        // And behind the eye, z_clip must be negative with no separate test.
        bool all_negative = true;
        for (float zv = 0.0f; zv <= 20.0f; zv += 0.25f)
        {
            if (engine::near_distance(to_clip({1.0f, -2.0f, zv})) >= 0.0f) { all_negative = false; }
        }
        check(all_negative, "z_clip < 0 for every point at or behind the eye");
    }

    std::printf("\n=== B. w >= 0 is the EYE plane, and it is not enough ===\n");
    {
        // A point that passes `w > 0` but fails `z_clip >= 0`: between the eye
        // and the near plane. How big does its screen coordinate get?
        std::printf("   z_view      w      z_clip      x_ndc    x_px    test\n");
        float worst_px = 0.0f;
        for (float d : {0.3f, 0.1f, 0.01f, 0.001f, 0.0001f})
        {
            const engine::vec3 p{0.4f, -0.15f, -d};
            const engine::vec4 c = to_clip(p);
            const screen_point s = screen_from_clip(c);
            const bool passes_w = (c.w > 0.0f);
            const bool passes_near = (engine::near_distance(c) >= 0.0f);
            std::printf("  %8.4f  %6.4f  %+9.5f  %9.2f  %8.1f   w:%s near:%s\n",
                        static_cast<double>(-d), static_cast<double>(c.w),
                        static_cast<double>(c.z), static_cast<double>(c.x / c.w),
                        static_cast<double>(s.xy.x),
                        passes_w ? "pass" : "FAIL", passes_near ? "pass" : "drop");
            if (!passes_near && passes_w) { worst_px = std::max(worst_px, std::fabs(s.xy.x)); }
        }
        std::printf("  worst |x| that survives `w > 0`: %.0f px (framebuffer is %d wide)\n",
                    static_cast<double>(worst_px), k_w);
        check(worst_px > 1.0e5f, "the eye-plane test admits coordinates in the hundreds of thousands");
    }

    std::printf("\n=== C. the crossing parameter ===\n");
    {
        std::mt19937 rng(20260803u);
        std::uniform_real_distribution<float> pos(-6.0f, 6.0f);
        std::uniform_real_distribution<float> depth(-12.0f, 3.0f);

        float worst_t = 0.0f;
        float worst_plane = 0.0f;
        int tested = 0;
        for (int i = 0; i < 200000; ++i)
        {
            const engine::vec3 a{pos(rng), pos(rng), depth(rng)};
            const engine::vec3 b{pos(rng), pos(rng), depth(rng)};
            const engine::vec4 ca = to_clip(a);
            const engine::vec4 cb = to_clip(b);
            const float da = engine::near_distance(ca);
            const float db = engine::near_distance(cb);
            if ((da < 0.0f) == (db < 0.0f)) { continue; }
            ++tested;

            // The clip-space answer...
            const float t = engine::near_crossing(da, db);

            // ...against the view-space one. far/(near-far) is a common factor of
            // both distances, so it cancels and the parameter is pure geometry.
            const float t_view = (a.z + k_near) / (a.z - b.z);
            worst_t = std::max(worst_t, std::fabs(t - t_view));

            // And the vertex the clipper builds must land ON the plane.
            const engine::clip_vertex va{ca, {0.0f, 0.0f}, 0xFFFFFFFFu};
            const engine::clip_vertex vb{cb, {1.0f, 1.0f}, 0xFFFFFFFFu};
            const engine::clip_vertex x = engine::lerp(va, vb, t);
            // Scaled by w, because "on the plane" means z_clip = 0 and z_clip is
            // in the same units as w — an absolute epsilon would be meaningless.
            worst_plane = std::max(worst_plane,
                                   std::fabs(engine::near_distance(x.position))
                                       / std::max(1e-6f, std::fabs(x.position.w)));
        }
        std::printf("  %d crossing edges tested\n", tested);
        std::printf("  |t_clip - t_view|        worst = %.3e\n", static_cast<double>(worst_t));
        std::printf("  |z_clip / w| at crossing worst = %.3e\n", static_cast<double>(worst_plane));
        check(tested > 50000, "enough crossing edges to mean something");
        check(worst_t < 1e-4f, "clip-space t equals the view-space (z+near)/(z_a-z_b)");
        check(worst_plane < 1e-5f, "the new vertex lands on the near plane");
    }

    std::printf("\n=== D. attributes match the ray-plane truth ===\n");
    {
        std::mt19937 rng(7u);
        std::uniform_real_distribution<float> pos(-6.0f, 6.0f);
        std::uniform_real_distribution<float> depth(-12.0f, 3.0f);
        std::uniform_real_distribution<float> uvd(-4.0f, 4.0f);

        float worst_uv = 0.0f;
        float worst_w = 0.0f;
        int tested = 0;
        for (int i = 0; i < 200000; ++i)
        {
            const engine::vec3 a{pos(rng), pos(rng), depth(rng)};
            const engine::vec3 b{pos(rng), pos(rng), depth(rng)};
            const engine::vec2 ua{uvd(rng), uvd(rng)};
            const engine::vec2 ub{uvd(rng), uvd(rng)};

            const engine::vec4 ca = to_clip(a);
            const engine::vec4 cb = to_clip(b);
            const float da = engine::near_distance(ca);
            const float db = engine::near_distance(cb);
            if ((da < 0.0f) == (db < 0.0f)) { continue; }
            ++tested;

            const engine::clip_vertex x =
                engine::lerp({ca, ua, 0xFFFFFFFFu}, {cb, ub, 0xFFFFFFFFu},
                             engine::near_crossing(da, db));

            // The truth, computed with no reference to clip space at all: where
            // does the segment a->b cross the plane z = -near, and what is the uv
            // there? This is the independent oracle the clipper is tested against.
            const float s = (a.z + k_near) / (a.z - b.z);
            const engine::vec2 uv_true{ua.x + (ub.x - ua.x) * s, ua.y + (ub.y - ua.y) * s};
            const float w_true = k_near;   // w_clip = -z_view, and z_view = -near here

            worst_uv = std::max({worst_uv, std::fabs(x.uv.x - uv_true.x),
                                 std::fabs(x.uv.y - uv_true.y)});
            worst_w = std::max(worst_w, std::fabs(x.position.w - w_true));
        }
        std::printf("  %d crossings tested\n", tested);
        std::printf("  worst |uv - ray/plane truth| = %.3e\n", static_cast<double>(worst_uv));
        std::printf("  worst |w  - near|            = %.3e\n", static_cast<double>(worst_w));
        check(worst_uv < 1e-3f, "clipped uv matches the ray-plane intersection");
        check(worst_w < 1e-4f, "clipped w is exactly `near` (because z_view = -near)");
    }

    std::printf("\n=== E. the worked example ===\n");
    {
        // An edge running left-to-right and toward the eye: A is 5 units in
        // front, B is 1 unit BEHIND. u runs 0 -> 1 along it.
        const engine::vec3 a{-0.4f, -0.15f, -5.0f};
        const engine::vec3 b{+0.4f, -0.15f, +1.0f};
        const engine::clip_vertex va{to_clip(a), {0.0f, 0.0f}, 0xFFFFFFFFu};
        const engine::clip_vertex vb{to_clip(b), {1.0f, 0.0f}, 0xFFFFFFFFu};

        const float da = engine::near_distance(va.position);
        const float db = engine::near_distance(vb.position);
        const float t = engine::near_crossing(da, db);

        std::printf("  A  view (%.2f, %.2f, %.2f)  clip.z = %+.6f  w = %+.3f\n",
                    static_cast<double>(a.x), static_cast<double>(a.y), static_cast<double>(a.z),
                    static_cast<double>(da), static_cast<double>(va.position.w));
        std::printf("  B  view (%.2f, %.2f, %.2f)  clip.z = %+.6f  w = %+.3f  <- BEHIND\n",
                    static_cast<double>(b.x), static_cast<double>(b.y), static_cast<double>(b.z),
                    static_cast<double>(db), static_cast<double>(vb.position.w));
        std::printf("  t = da/(da-db) = %.7f      (47/60 = %.7f)\n",
                    static_cast<double>(t), 47.0 / 60.0);

        const engine::clip_vertex x = engine::lerp(va, vb, t);
        const screen_point sx = screen_from_clip(x.position);
        std::printf("  crossing: clip.z = %+.3e  w = %.6f  u = %.7f\n",
                    static_cast<double>(x.position.z), static_cast<double>(x.position.w),
                    static_cast<double>(x.uv.x));
        std::printf("            ndc (%.7f, %.7f, %.7f)\n",
                    static_cast<double>(x.position.x / x.position.w),
                    static_cast<double>(x.position.y / x.position.w),
                    static_cast<double>(x.position.z / x.position.w));
        std::printf("            px  (%.4f, %.4f)  depth %.6f  -> pixel (%d, %d)\n",
                    static_cast<double>(sx.xy.x), static_cast<double>(sx.xy.y),
                    static_cast<double>(sx.depth), to_pixel(sx.xy.x), to_pixel(sx.xy.y));

        const screen_point sa = screen_from_clip(va.position);
        const screen_point sb = screen_from_clip(vb.position);
        std::printf("  A projects to px (%.4f, %.4f) -> pixel (%d, %d)\n",
                    static_cast<double>(sa.xy.x), static_cast<double>(sa.xy.y),
                    to_pixel(sa.xy.x), to_pixel(sa.xy.y));
        std::printf("  B, IF THE DIVIDE IS ALLOWED TO RUN: ndc.x = %.7f (sign FLIPPED),\n",
                    static_cast<double>(vb.position.x / vb.position.w));
        std::printf("     px (%.4f, %.4f) -> pixel (%d, %d)\n",
                    static_cast<double>(sb.xy.x), static_cast<double>(sb.xy.y),
                    to_pixel(sb.xy.x), to_pixel(sb.xy.y));

        check(std::fabs(t - 47.0f / 60.0f) < 1e-6f, "t = 47/60 exactly");
        check(std::fabs(x.position.w - k_near) < 1e-6f, "crossing w = near = 0.3");
        check(std::fabs(sx.depth) < 1e-6f, "crossing device depth = 0");
        check(std::fabs(x.uv.x - 47.0f / 60.0f) < 1e-6f, "crossing u = t = 47/60");
        check(b.x > 0.0f && vb.position.x / vb.position.w < 0.0f,
              "B is right of the eye but divides to the LEFT of the screen");
        check(to_pixel(sb.xy.x) < to_pixel(sa.xy.x),
              "unclipped, the edge is drawn backwards");
    }

    std::printf("\n=== F. Sutherland-Hodgman's four cases ===\n");
    {
        const auto cv = [](float x, float y, float z, float u) {
            return engine::clip_vertex{to_clip({x, y, z}), {u, 0.0f}, 0xFFFFFFFFu};
        };
        engine::clip_vertex out[engine::k_clip_max_vertices];

        const engine::clip_vertex all_in[3] = {cv(-1, 0, -4, 0), cv(1, 0, -4, 1), cv(0, 1, -6, 0)};
        const std::size_t n_in = engine::clip_polygon_near(all_in, out);
        const bool unchanged = (n_in == 3)
                            && (out[0].position == all_in[0].position)
                            && (out[1].position == all_in[1].position)
                            && (out[2].position == all_in[2].position);
        std::printf("  3 in front -> %zu vertices%s\n", n_in, unchanged ? " (bit-identical)" : "");
        check(unchanged, "wholly-in-front triangles pass through untouched");

        const engine::clip_vertex all_out[3] = {cv(-1, 0, 1, 0), cv(1, 0, 2, 1), cv(0, 1, 0.5f, 0)};
        const std::size_t n_out = engine::clip_polygon_near(all_out, out);
        std::printf("  0 in front -> %zu vertices\n", n_out);
        check(n_out == 0, "wholly-behind triangles produce nothing");

        const engine::clip_vertex two_in[3] = {cv(-1, 0, -4, 0), cv(1, 0, -4, 1), cv(0, 1, 2, 0)};
        const std::size_t n_two = engine::clip_polygon_near(two_in, out);
        std::printf("  2 in front -> %zu vertices (a quad -> %zu triangles)\n",
                    n_two, n_two >= 2 ? n_two - 2 : 0);
        check(n_two == 4, "two corners in front give a QUAD");

        const engine::clip_vertex one_in[3] = {cv(-1, 0, -4, 0), cv(1, 0, 2, 1), cv(0, 1, 3, 0)};
        const std::size_t n_one = engine::clip_polygon_near(one_in, out);
        std::printf("  1 in front -> %zu vertices\n", n_one);
        check(n_one == 3, "one corner in front gives a triangle");

        // Winding. Lesson 3.4's back-face test reads the sign of the screen-space
        // signed area, so the clipper must not flip it.
        //
        // The obvious test — area before vs area after — is a TRAP, and it caught
        // me: "before" would be computed from a triangle with a vertex behind the
        // eye, whose projection is exactly the garbage this lesson exists to
        // prevent. Using a broken projection as the baseline for checking the fix
        // is measuring nothing. (The first draft of this check "failed" for that
        // reason and the clipper was innocent.)
        //
        // The meaningful test is CONTINUITY. Slide a triangle steadily toward the
        // eye, from wholly in front to mostly behind, clipping at every step. The
        // shape it presents to the camera never turns inside out as it moves, so
        // the sign of its clipped screen area must never change either.
        const auto signed_area = [](const engine::clip_vertex* p, std::size_t n) {
            double s = 0.0;
            for (std::size_t i = 0; i < n; ++i)
            {
                const screen_point u = screen_from_clip(p[i].position);
                const screen_point v = screen_from_clip(p[(i + 1) % n].position);
                s += static_cast<double>(u.xy.x) * static_cast<double>(v.xy.y)
                   - static_cast<double>(v.xy.x) * static_cast<double>(u.xy.y);
            }
            return s * 0.5;
        };

        int sign_flips = 0;
        int steps = 0;
        for (int winding = 0; winding < 2; ++winding)
        {
            int reference_sign = 0;
            for (float shift = 0.0f; shift <= 5.0f; shift += 0.02f)
            {
                // Wholly in front at shift = 0; the far corner crosses the plane
                // first, then the near ones.
                engine::clip_vertex t[3] = {cv(-1.0f, 0.0f, -5.0f + shift, 0.0f),
                                            cv(+1.0f, 0.0f, -5.0f + shift, 1.0f),
                                            cv(0.0f, 1.2f, -6.5f + shift, 0.5f)};
                if (winding == 1) { std::swap(t[1], t[2]); }

                engine::clip_vertex kept[engine::k_clip_max_vertices];
                const std::size_t nk = engine::clip_polygon_near(t, kept);
                if (nk < 3) { continue; }
                const double area = signed_area(kept, nk);
                if (std::fabs(area) < 1e-3) { continue; }   // degenerate at the exact grazing step
                const int sign = (area < 0.0) ? -1 : 1;
                ++steps;
                if (reference_sign == 0) { reference_sign = sign; }
                else if (sign != reference_sign) { ++sign_flips; }
            }
            std::printf("  winding %d: reference screen-area sign %+d\n", winding, reference_sign);
        }
        std::printf("  %d clipped steps, %d sign flips\n", steps, sign_flips);
        check(steps > 300, "the slide actually produced clipped polygons");
        check(sign_flips == 0, "winding survives the clip, in both directions");
    }

    std::printf("\n=== G. THE REGRESSION: no straddling, no change ===\n");
    {
        engine::framebuffer fb_clip(k_w, k_h), fb_drop(k_w, k_h);
        engine::depth_buffer db_clip(k_w, k_h), db_drop(k_w, k_h);

        int worst = 0;
        int checked = 0;
        for (int cells : {1, 2, 4, 8, 16})
        {
            const floor_mesh g = build_floor(cells);
            for (float radius = 7.0f; radius <= 14.0f; radius += 0.5f)
            {
                for (float az = -1.2f; az <= 1.2f; az += 0.3f)
                {
                    const engine::mat4 view = floor_view(radius, az, 0.10f);
                    const render_result rc = render_floor(fb_clip, db_clip, g, view, mode::clip);
                    if (rc.straddling != 0 || rc.behind != 0) { continue; }   // not this test's case
                    render_floor(fb_drop, db_drop, g, view, mode::drop);
                    worst = std::max(worst, differing_pixels(fb_clip, fb_drop));
                    ++checked;
                }
            }
        }
        std::printf("  %d camera/tessellation combinations with nothing straddling\n", checked);
        std::printf("  worst pixel difference between CLIP and DROP: %d\n", worst);
        check(checked > 100, "enough combinations to be a real regression test");
        check(worst == 0, "clipping changes NOTHING when there is nothing to clip");
    }

    std::printf("\n=== H. the floor, walked into ===\n");
    {
        engine::framebuffer fb_clip(k_w, k_h), fb_other(k_w, k_h);
        engine::depth_buffer db_clip(k_w, k_h), db_other(k_w, k_h);

        std::printf("  cells=1 (2 triangles), elevation 0.10, azimuth 0:\n");
        std::printf("   radius   strad  behind   clip:out cover   drop:out cover    lost px\n");
        float first_straddle = 0.0f;
        int worst_lost = 0;
        const floor_mesh g1 = build_floor(1);
        for (float radius = 8.0f; radius >= 1.0f; radius -= 0.5f)
        {
            const engine::mat4 view = floor_view(radius, 0.0f, 0.10f);
            const render_result rc = render_floor(fb_clip, db_clip, g1, view, mode::clip);
            const render_result rd = render_floor(fb_other, db_other, g1, view, mode::drop);
            const int lost = differing_pixels(fb_clip, fb_other);
            if (rc.straddling > 0 && first_straddle == 0.0f) { first_straddle = radius; }
            worst_lost = std::max(worst_lost, lost);
            std::printf("   %5.1f    %3d     %3d      %3d  %6d     %3d  %6d    %7d\n",
                        static_cast<double>(radius), rc.straddling, rc.behind,
                        rc.output, rc.covered, rd.output, rd.covered, lost);
        }
        std::printf("  first straddle at radius %.1f; worst DROP loss %d px of %d\n",
                    static_cast<double>(first_straddle), worst_lost, k_w * k_h);
        check(first_straddle > 0.0f, "walking forward does put the floor across the near plane");
        check(worst_lost > 10000, "DROP loses a large fraction of the frame");

        // What subdivision actually does to DROP's wound, measured across the two
        // things that control it: how finely the floor is cut, and how far down
        // the camera is looking. Subdivision shrinks the dropped strip; whether
        // that strip is still ON SCREEN is a separate question, and the answer is
        // "yes, as soon as you look at your feet".
        std::printf("\n  DROP's loss, in pixels, radius 2.0 (57600 px frame):\n");
        std::printf("   cells |");
        for (float el : {0.10f, 0.30f, 0.50f, 0.70f, 0.90f, 1.10f})
        {
            std::printf(" el %.2f", static_cast<double>(el));
        }
        std::printf("\n   ------+--------------------------------------------------\n");
        int lost_at_high_elevation_16 = 0;
        for (int cells : {1, 2, 4, 8, 16, 32})
        {
            const floor_mesh g = build_floor(cells);
            std::printf("   %5d |", cells);
            for (float el : {0.10f, 0.30f, 0.50f, 0.70f, 0.90f, 1.10f})
            {
                const engine::mat4 v = floor_view(2.0f, 0.0f, el);
                render_floor(fb_clip, db_clip, g, v, mode::clip);
                render_floor(fb_other, db_other, g, v, mode::drop);
                const int lost = differing_pixels(fb_clip, fb_other);
                std::printf(" %7d", lost);
                if (cells == 16 && el > 0.85f && el < 0.95f) { lost_at_high_elevation_16 = lost; }
            }
            std::printf("\n");
        }
        std::printf("  16x16, camera looking down (el 0.90): %d px lost\n",
                    lost_at_high_elevation_16);
        std::printf("  NOTE: the zeros are REAL, and they are the interesting part. The\n");
        std::printf("        dropped strip is one cell deep, so it shrinks like 1/N; at this\n");
        std::printf("        camera it shrinks under the bottom edge of the frame and stops\n");
        std::printf("        being visible. That is not a fix - see the sweep below.\n");
        check(lost_at_high_elevation_16 == 0,
              "at ONE camera, fine tessellation can hide DROP entirely");

        // The claim "subdivision does not fix it" cannot be settled by one camera,
        // because a hole that happens to fall off the bottom of THIS frame is
        // still a hole. What matters is the WORST case over where the camera can
        // go — and that is what a player will find.
        std::printf("\n  worst DROP loss over the whole camera range (radius 1..8, el 0..1.4):\n");
        std::printf("   surface   cells    tris   worst lost px   of frame   at (radius, el)\n");
        int worst_floor_16 = 0;
        int worst_floor_64 = 0;
        for (int surface = 0; surface < 2; ++surface)
        {
            for (int cells : {1, 4, 16, 64})
            {
                const floor_mesh g = (surface == 0) ? build_floor(cells) : build_wall(cells);
                int worst = 0;
                float worst_r = 0.0f;
                float worst_e = 0.0f;
                int tri_count = 0;
                for (float radius = 1.0f; radius <= 8.0f; radius += 0.25f)
                {
                    for (float el = 0.0f; el <= 1.4f; el += 0.1f)
                    {
                        const engine::mat4 v = floor_view(radius, 0.0f, el);
                        const render_result rc = render_floor(fb_clip, db_clip, g, v, mode::clip);
                        render_floor(fb_other, db_other, g, v, mode::drop);
                        const int lost = differing_pixels(fb_clip, fb_other);
                        tri_count = rc.input;
                        if (lost > worst) { worst = lost; worst_r = radius; worst_e = el; }
                    }
                }
                std::printf("   %-8s  %5d  %6d   %13d   %7.1f%%   (%.2f, %.2f)\n",
                            surface == 0 ? "floor" : "wall", cells, tri_count, worst,
                            100.0 * worst / (k_w * k_h),
                            static_cast<double>(worst_r), static_cast<double>(worst_e));
                if (surface == 0 && cells == 16) { worst_floor_16 = worst; }
                if (surface == 0 && cells == 64) { worst_floor_64 = worst; }
            }
        }
        std::printf("\n  So subdivision DOES eventually work - and the price is the argument.\n");
        std::printf("  The dropped strip is one cell deep, so it shrinks like 1/N. On the\n");
        std::printf("  demo's own floor, over every camera the demo allows: 2 triangles lose\n");
        std::printf("  the whole frame, 32 triangles lose the whole frame, 512 triangles still\n");
        std::printf("  lose %.0f%%, and it takes 8192 - FOUR THOUSAND TIMES the geometry - before\n",
                    100.0 * worst_floor_16 / (k_w * k_h));
        std::printf("  the hole is finally pushed off the edge of every reachable view.\n");
        std::printf("  The clipper is thirty lines and it is exact.\n");
        check(worst_floor_16 > 20000,
              "at 512 triangles the floor STILL loses half the frame somewhere");
        check(worst_floor_64 == 0,
              "...and only at 8192 triangles does subdivision finally hide it");

        std::printf("\n  and NONE is worse than DROP (radius 2.0):\n");
        const engine::mat4 view = floor_view(2.0f, 0.0f, 0.10f);
        for (int cells : {1, 4, 16})
        {
            const floor_mesh g = build_floor(cells);
            const render_result rc = render_floor(fb_clip, db_clip, g, view, mode::clip);
            const render_result rn = render_floor(fb_other, db_other, g, view, mode::none);
            std::printf("   cells=%-3d  clip covers %6d px, NONE covers %6d px, %6d differ\n",
                        cells, rc.covered, rn.covered, differing_pixels(fb_clip, fb_other));
        }

        // The clipper must never LOSE a triangle that has any part in front.
        bool never_lost = true;
        for (int cells : {1, 2, 4, 8, 16})
        {
            const floor_mesh g = build_floor(cells);
            for (float radius = 1.0f; radius <= 14.0f; radius += 0.25f)
            {
                for (float az = -1.5f; az <= 1.5f; az += 0.25f)
                {
                    const render_result rc =
                        render_floor(fb_clip, db_clip, g, floor_view(radius, az, 0.10f), mode::clip);
                    // Every triangle not wholly behind the plane must yield at
                    // least one output triangle.
                    if (rc.output < rc.input - rc.behind) { never_lost = false; }
                }
            }
        }
        check(never_lost, "clipping never drops a triangle with any part in front");
    }

    std::printf("\n=== I. pictures, so the claims can be looked at ===\n");
    {
        engine::framebuffer fb(k_w, k_h);
        engine::depth_buffer db(k_w, k_h);
        const auto dump = [&](const char* path, const floor_mesh& g,
                              const engine::mat4& view, mode m) {
            render_floor(fb, db, g, view, m);
            std::FILE* f = std::fopen(path, "wb");
            if (f == nullptr) { return; }
            std::fprintf(f, "P6\n%d %d\n255\n", k_w, k_h);
            for (int y = 0; y < k_h; ++y)
            {
                const Uint32* const row = fb.row(y);
                for (int x = 0; x < k_w; ++x)
                {
                    const unsigned char rgb[3] = {
                        static_cast<unsigned char>((row[x] >> 16) & 0xFFu),
                        static_cast<unsigned char>((row[x] >> 8) & 0xFFu),
                        static_cast<unsigned char>(row[x] & 0xFFu)};
                    std::fwrite(rgb, 1, 3, f);
                }
            }
            std::fclose(f);
            std::printf("  wrote %s\n", path);
        };

        const engine::mat4 close = floor_view(2.0f, 0.0f, 0.10f);
        const floor_mesh g1 = build_floor(1);
        const floor_mesh g4 = build_floor(4);
        dump("scratch/near_clip_1.ppm", g1, close, mode::clip);
        dump("scratch/near_drop_1.ppm", g1, close, mode::drop);
        dump("scratch/near_none_1.ppm", g1, close, mode::none);
        dump("scratch/near_clip_4.ppm", g4, close, mode::clip);
        dump("scratch/near_drop_4.ppm", g4, close, mode::drop);
        dump("scratch/near_none_4.ppm", g4, close, mode::none);
        dump("scratch/near_far_1.ppm", g1, floor_view(7.0f, 0.0f, 0.10f), mode::clip);
    }

    std::printf("\n%s  (%d failure%s)\n\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
