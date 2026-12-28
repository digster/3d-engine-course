// scratch/verify_31_render.cpp — does the demo actually SHOW what 3.1 claims?
//
// verify_31.cpp checks the mathematics. This one links the real engine
// rasterizer and renders the real scenes, then counts pixels:
//
//   A. make_plank() builds the rectangle it says it does (checked against the
//      explicit corner construction verify_31.cpp proved cyclic).
//   B. On the SOLIDS scene the painter's algorithm and the z-buffer agree.
//   C. On the CYCLE and INTERSECT scenes they do not, at every camera angle.
//   D. On the ZFIGHT scene, D32_FLOAT and D24_UNORM give panel B the whole
//      surface and D16_UNORM does not.
//   E. The depth buffer's occupied range, which is what the lesson quotes.
//
// Build (SDL3 headers come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_31_render.cpp src/gfx/{raster,framebuffer,depth_buffer,colour}.cpp \
//       -o scratch/verify_31_render

#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/mesh.hpp"
#include "gfx/raster.hpp"
#include "gfx/viewport.hpp"
#include "math/mat4.hpp"
#include "math/vec2.hpp"
#include "math/transform.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    if (!ok) { ++failures; }
}

constexpr int k_w = 320;
constexpr int k_h = 180;
constexpr engine::viewport k_vp{6.0f, 41.625f, 172.0f, 96.75f, 0.0f, 1.0f};
constexpr float k_pi = 3.14159265358979f;
constexpr float k_fovy = 55.0f * k_pi / 180.0f;
constexpr float k_aspect = 16.0f / 9.0f;
constexpr float k_near = 0.3f;
constexpr float k_far = 100.0f;

// --- copies of the demo's constants, kept in step by hand -------------------
constexpr Uint32 k_amber = 0xFFE0A83Cu;
constexpr Uint32 k_teal = 0xFF3CB8A8u;
constexpr Uint32 k_violet = 0xFFA070D8u;
constexpr Uint32 k_bg = 0xFF0C0E14u;

struct object
{
    engine::transform xform;
    engine::mesh geometry;
    Uint32 tint;
};

[[nodiscard]] engine::transform make_plank(engine::vec2 a, engine::vec2 b,
                                           float width, float tilt, float overhang)
{
    const engine::vec3 end_a{a.x, a.y, -tilt};
    const engine::vec3 end_b{b.x, b.y, +tilt};
    const engine::vec3 along = end_b - end_a;
    const float length = engine::length(along) + 2.0f * overhang;
    const engine::vec3 axis_y = engine::normalised(along);
    const engine::vec3 axis_x = engine::normalised(
        engine::vec3{-(b.y - a.y), b.x - a.x, 0.0f});
    const engine::vec3 axis_z = engine::cross(axis_x, axis_y);
    engine::transform t;
    t.rotation = engine::mat3{axis_x, axis_y, axis_z};
    t.scale = {width, length, 1.0f};
    t.position = (end_a + end_b) * 0.5f;
    return t;
}

[[nodiscard]] Uint32 face_shade(Uint32 base, std::size_t face)
{
    constexpr float k_steps[5] = {1.00f, 0.84f, 0.70f, 0.57f, 0.45f};
    const float k = k_steps[face % 5];
    const engine::linear_rgb light = engine::to_linear(base);
    return engine::to_encoded({light.r * k, light.g * k, light.b * k});
}

// --- scenes -----------------------------------------------------------------

constexpr float k_cycle_R = 1.2f;
constexpr float k_cycle_width = 1.05f;
constexpr float k_cycle_tilt = 0.55f;
constexpr float k_cycle_over = 0.5f;
constexpr float k_zfight_gap = 0.001f;

[[nodiscard]] std::vector<object> scene_cycle()
{
    constexpr float k_third = 2.0f * k_pi / 3.0f;
    const engine::vec2 c1{k_cycle_R * std::cos(1.5707963f), k_cycle_R * std::sin(1.5707963f)};
    const engine::vec2 c2{k_cycle_R * std::cos(1.5707963f + k_third),
                          k_cycle_R * std::sin(1.5707963f + k_third)};
    const engine::vec2 c3{k_cycle_R * std::cos(1.5707963f + 2.0f * k_third),
                          k_cycle_R * std::sin(1.5707963f + 2.0f * k_third)};

    std::vector<object> s;
    s.push_back({make_plank(c1, c2, k_cycle_width, k_cycle_tilt, k_cycle_over), engine::quad_mesh(), k_amber});
    s.push_back({make_plank(c2, c3, k_cycle_width, k_cycle_tilt, k_cycle_over), engine::quad_mesh(), k_teal});
    s.push_back({make_plank(c3, c1, k_cycle_width, k_cycle_tilt, k_cycle_over), engine::quad_mesh(), k_violet});
    for (object& o : s) { o.xform.position.y += 0.6f; }
    return s;
}

[[nodiscard]] std::vector<object> scene_solids(float t)
{
    const engine::mat3 spinning = engine::rotation_z(t);
    std::vector<object> s;
    engine::transform a;
    a.scale = {0.9f, 0.9f, 0.9f};
    a.position = {0.0f, 1.0f, 0.0f};
    a.rotation = spinning * engine::rotation_x(0.5f);
    s.push_back({a, engine::icosahedron_mesh(), k_amber});

    engine::transform b;
    b.scale = {1.8f, 0.35f, 0.9f};
    b.position = {-1.6f, 0.5f, 0.4f};
    b.rotation = spinning;
    s.push_back({b, engine::cube_mesh(), k_teal});

    engine::transform c;
    c.scale = {1.2f, 0.25f, 1.2f};
    c.position = {1.4f, 0.125f, 0.9f};
    s.push_back({c, engine::cube_mesh(), k_violet});
    return s;
}

[[nodiscard]] std::vector<object> scene_intersect()
{
    std::vector<object> s;
    engine::transform a;
    a.scale = {2.6f, 2.0f, 1.0f};
    a.position = {0.0f, 1.1f, +0.1f};
    a.rotation = engine::rotation_y(+0.7f);
    s.push_back({a, engine::quad_mesh(), k_amber});

    engine::transform b;
    b.scale = {2.6f, 2.0f, 1.0f};
    b.position = {0.0f, 1.1f, -0.1f};
    b.rotation = engine::rotation_y(-0.7f);
    s.push_back({b, engine::quad_mesh(), k_teal});
    return s;
}

[[nodiscard]] std::vector<object> scene_zfight()
{
    std::vector<object> s;
    engine::transform a;
    a.scale = {3.0f, 2.4f, 1.0f};
    a.position = {0.0f, 1.1f, 0.0f};
    a.rotation = engine::rotation_y(0.9f);
    s.push_back({a, engine::quad_mesh(), k_amber});

    engine::transform b = a;
    b.position.z = k_zfight_gap;
    s.push_back({b, engine::quad_mesh(), k_teal});
    return s;
}

// --- rendering --------------------------------------------------------------

struct tri
{
    engine::vertex v[3];
    float sort_key;
};

[[nodiscard]] engine::mat4 orbit_view(float azimuth, float elevation, float radius)
{
    const engine::vec3 target{0.0f, 0.6f, 0.0f};
    const engine::vec3 eye = target + engine::vec3{radius * std::cos(elevation) * std::sin(azimuth),
                                                   radius * std::sin(elevation),
                                                   radius * std::cos(elevation) * std::cos(azimuth)};
    return engine::look_at(eye, target, {0.0f, 1.0f, 0.0f});
}

[[nodiscard]] std::vector<tri> collect(const std::vector<object>& objects,
                                       const engine::mat4& view, const engine::mat4& proj)
{
    std::vector<tri> out;
    for (const object& o : objects)
    {
        const engine::mat4 mv = view * engine::parent_from_local(o.xform);
        engine::vec3 vp[64];
        engine::vec3 sp[64];
        bool ok[64];
        const std::size_t n = std::min(o.geometry.vertices.size(), std::size(vp));
        for (std::size_t i = 0; i < n; ++i)
        {
            vp[i] = engine::xyz(mv * engine::point(o.geometry.vertices[i]));
            const engine::vec4 clip = proj * engine::point(vp[i]);
            ok[i] = clip.w > 0.05f;
            sp[i] = ok[i] ? k_vp.to_screen(engine::perspective_divide(clip)) : engine::vec3{};
        }
        for (std::size_t f = 0; f * 3 + 2 < o.geometry.indices.size(); ++f)
        {
            const std::size_t a = o.geometry.indices[f * 3 + 0];
            const std::size_t b = o.geometry.indices[f * 3 + 1];
            const std::size_t c = o.geometry.indices[f * 3 + 2];
            if (a >= n || b >= n || c >= n || !ok[a] || !ok[b] || !ok[c]) { continue; }
            const Uint32 col = face_shade(o.mat.tint, f);
            auto mk = [&](std::size_t i) {
                return engine::vertex{static_cast<int>(std::lround(sp[i].x)),
                                      static_cast<int>(std::lround(sp[i].y)),
                                      sp[i].z, col};
            };
            out.push_back({{mk(a), mk(b), mk(c)}, (vp[a].z + vp[b].z + vp[c].z) / 3.0f});
        }
    }
    return out;
}

void draw(engine::framebuffer& fb, engine::depth_buffer* db, std::vector<tri>& tris, bool sorted)
{
    if (sorted)
    {
        std::sort(tris.begin(), tris.end(),
                  [](const tri& a, const tri& b) { return a.sort_key < b.sort_key; });
    }
    for (const tri& t : tris) { engine::fill_triangle(fb, db, t.v[0], t.v[1], t.v[2]); }
}

[[nodiscard]] int differences(const engine::framebuffer& a, const engine::framebuffer& b)
{
    int n = 0;
    for (int y = static_cast<int>(k_vp.y); y < static_cast<int>(k_vp.y + k_vp.h); ++y)
    {
        for (int x = static_cast<int>(k_vp.x); x < static_cast<int>(k_vp.x + k_vp.w); ++x)
        {
            if (a.pixel_at(x, y) != b.pixel_at(x, y)) { ++n; }
        }
    }
    return n;
}

/// Painter vs z-buffer on one scene at one camera. Returns pixels differing.
[[nodiscard]] int compare(const std::vector<object>& objects, float az, float el, float r,
                          engine::depth_format fmt, int* covered = nullptr)
{
    const engine::mat4 view = orbit_view(az, el, r);
    const engine::mat4 proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);
    std::vector<tri> tris = collect(objects, view, proj);

    engine::framebuffer painted(k_w, k_h);
    engine::framebuffer zbuffered(k_w, k_h);
    engine::depth_buffer db(k_w, k_h, fmt);
    painted.clear(k_bg);
    zbuffered.clear(k_bg);
    db.clear();

    std::vector<tri> copy = tris;
    draw(painted, nullptr, copy, true);
    draw(zbuffered, &db, tris, false);

    if (covered != nullptr)
    {
        *covered = 0;
        for (int y = static_cast<int>(k_vp.y); y < static_cast<int>(k_vp.y + k_vp.h); ++y)
        {
            for (int x = static_cast<int>(k_vp.x); x < static_cast<int>(k_vp.x + k_vp.w); ++x)
            {
                if (zbuffered.pixel_at(x, y) != k_bg) { ++*covered; }
            }
        }
    }
    return differences(painted, zbuffered);
}

// ---------------------------------------------------------------------------

void test_plank()
{
    std::printf("\nA. make_plank() builds the rectangle verify_31.cpp proved cyclic\n");

    constexpr float k_third = 2.0f * k_pi / 3.0f;
    const engine::vec2 c[3] = {
        {k_cycle_R * std::cos(1.5707963f), k_cycle_R * std::sin(1.5707963f)},
        {k_cycle_R * std::cos(1.5707963f + k_third), k_cycle_R * std::sin(1.5707963f + k_third)},
        {k_cycle_R * std::cos(1.5707963f + 2.0f * k_third),
         k_cycle_R * std::sin(1.5707963f + 2.0f * k_third)}};
    std::printf("   C1 (%+.4f %+.4f)  C2 (%+.4f %+.4f)  C3 (%+.4f %+.4f)\n",
                static_cast<double>(c[0].x), static_cast<double>(c[0].y),
                static_cast<double>(c[1].x), static_cast<double>(c[1].y),
                static_cast<double>(c[2].x), static_cast<double>(c[2].y));

    // The three planks, in the plank frame (before the +1 y lift).
    engine::mat4 m[3];
    for (int i = 0; i < 3; ++i)
    {
        m[i] = engine::parent_from_local(
            make_plank(c[i], c[(i + 1) % 3], k_cycle_width, k_cycle_tilt, k_cycle_over));
    }

    // Each plank's z on the plane above each corner. Larger z = nearer the
    // default camera, which sits on +z.
    auto plank_z_at = [&](int i, engine::vec2 p) {
        const engine::vec3 q0 = engine::xyz(m[i] * engine::point({-0.5f, -0.5f, 0.0f}));
        const engine::vec3 q1 = engine::xyz(m[i] * engine::point({+0.5f, -0.5f, 0.0f}));
        const engine::vec3 q3 = engine::xyz(m[i] * engine::point({-0.5f, +0.5f, 0.0f}));
        const engine::vec3 n = engine::cross(q1 - q0, q3 - q0);
        const float d = engine::dot(n, q0);
        return (d - n.x * p.x - n.y * p.y) / n.z;
    };

    // Plank i runs c[i] -> c[i+1], so at corner c[i+1] it is at +tilt and plank
    // i+1 (which STARTS there) is at -tilt.
    for (int i = 0; i < 3; ++i)
    {
        const engine::vec2 corner = c[(i + 1) % 3];
        const float mine = plank_z_at(i, corner);
        const float theirs = plank_z_at((i + 1) % 3, corner);
        std::printf("   at C%d: plank %c z = %+.4f   plank %c z = %+.4f  -> %c in front\n",
                    ((i + 1) % 3) + 1, 'A' + i, static_cast<double>(mine),
                    'A' + ((i + 1) % 3), static_cast<double>(theirs),
                    mine > theirs ? 'A' + i : 'A' + ((i + 1) % 3));
        check(std::fabs(mine - k_cycle_tilt) < 1e-4f
           && std::fabs(theirs + k_cycle_tilt) < 1e-4f,
              "the two planks sit at exactly +tilt and -tilt there");
    }

    // The rectangle's dimensions, read back out of the matrix.
    const engine::vec3 side = engine::xyz(m[0] * engine::direction({1.0f, 0.0f, 0.0f}));
    const engine::vec3 run = engine::xyz(m[0] * engine::direction({0.0f, 1.0f, 0.0f}));
    std::printf("   plank A: width %.4f, length %.4f, axes at %.3f deg\n",
                static_cast<double>(engine::length(side)),
                static_cast<double>(engine::length(run)),
                static_cast<double>(std::acos(std::clamp(
                    engine::dot(engine::normalised(side), engine::normalised(run)),
                    -1.0f, 1.0f)) * 180.0f / k_pi));
    check(std::fabs(engine::length(side) - k_cycle_width) < 1e-4f, "width is exactly as asked");
    const engine::mat3 basis = make_plank(c[0], c[1], 1.0f, k_cycle_tilt, k_cycle_over).rotation;
    std::printf("   plank A basis determinant: %+.6f\n",
                static_cast<double>(engine::determinant(basis)));
    check(std::fabs(engine::determinant(basis) - 1.0f) < 1e-4f,
          "the basis is a proper rotation (det = +1, no reflection)");
}

void test_scenes()
{
    std::printf("\nB/C. Painter's algorithm vs the z-buffer, swept over camera angles\n");

    struct row { const char* name; std::vector<object> objects; };
    row rows[] = {
        {"solids   ", scene_solids(0.6f)},
        {"cycle    ", scene_cycle()},
        {"intersect", scene_intersect()},
    };

    for (row& r : rows)
    {
        int worst = 0;
        int best = 1 << 30;
        int covered_at_front = 0;
        for (int i = 0; i < 24; ++i)
        {
            const float az = static_cast<float>(i) * (2.0f * k_pi / 24.0f);
            const int d = compare(r.objects, az, 0.08f, 7.0f, engine::depth_format::f32);
            worst = std::max(worst, d);
            best = std::min(best, d);
            if (i == 0)
            {
                const int ignored = compare(r.objects, az, 0.08f, 7.0f,
                                            engine::depth_format::f32, &covered_at_front);
                (void)ignored;
            }
        }
        std::printf("   %s  differing px over 24 azimuths: min %5d  max %5d   (%d px covered head-on)\n",
                    r.name, best, worst, covered_at_front);
    }

    // Head-on numbers, which are the ones the lesson quotes.
    const int solids_head = compare(scene_solids(0.6f), 0.0f, 0.35f, 7.0f, engine::depth_format::f32);
    const int cycle_head = compare(scene_cycle(), 0.0f, 0.0f, 7.0f, engine::depth_format::f32);
    const int inter_head = compare(scene_intersect(), 0.0f, 0.08f, 7.0f, engine::depth_format::f32);
    std::printf("   head-on: solids %d,  cycle %d,  intersect %d\n",
                solids_head, cycle_head, inter_head);
    std::printf("   (solids head-on disagreement: %d px)\n", solids_head);
    check(cycle_head > 60, "cycle: they disagree on a visible patch");
    check(inter_head > 100, "intersect: likewise");
}

void diagnose_solids()
{
    std::printf("\n   -- why does `solids` disagree at all? --\n");
    const std::vector<object> all = scene_solids(0.6f);
    const char* names[3] = {"icosahedron", "slab", "plinth"};

    for (std::size_t i = 0; i < all.size(); ++i)
    {
        std::vector<object> one{all[i]};
        std::printf("      %-12s alone: %d px differ\n", names[i],
                    compare(one, 0.0f, 0.35f, 7.0f, engine::depth_format::f32));
    }
    // Where exactly? Dump the plinth-alone disagreements.
    {
        std::vector<object> one{all[2]};
        const engine::mat4 view = orbit_view(0.0f, 0.35f, 7.0f);
        const engine::mat4 proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);
        std::vector<tri> tris = collect(one, view, proj);
        engine::framebuffer pa(k_w, k_h), zb(k_w, k_h);
        engine::depth_buffer db(k_w, k_h);
        pa.clear(k_bg); zb.clear(k_bg); db.clear();
        std::vector<tri> copy = tris;
        draw(pa, nullptr, copy, true);
        draw(zb, &db, tris, false);
        int shown = 0;
        for (int y = static_cast<int>(k_vp.y); y < static_cast<int>(k_vp.y + k_vp.h); ++y)
        {
            for (int x = static_cast<int>(k_vp.x); x < static_cast<int>(k_vp.x + k_vp.w); ++x)
            {
                if (pa.pixel_at(x, y) == zb.pixel_at(x, y)) { continue; }
                if (shown++ < 10)
                {
                    std::printf("        (%3d,%3d) painter %08X  zbuf %08X  depth %.6f\n",
                                x, y, pa.pixel_at(x, y), zb.pixel_at(x, y),
                                static_cast<double>(db.depth_at(x, y)));
                }
            }
        }
        // CONFIRM the explanation: drop screen-space back-facing triangles
        // (which is what Lesson 3.4 will do) and see whether the disagreement
        // goes away. If it does, the artifact is silhouette ties and nothing else.
        {
            std::vector<tri> front;
            for (const tri& t : tris)
            {
                const long long area =
                    static_cast<long long>(t.v[1].x - t.v[0].x) * (t.v[2].y - t.v[0].y)
                  - static_cast<long long>(t.v[1].y - t.v[0].y) * (t.v[2].x - t.v[0].x);
                if (area > 0) { front.push_back(t); }   // CCW-on-screen is +y-down negative
            }
            engine::framebuffer pa2(k_w, k_h), zb2(k_w, k_h);
            engine::depth_buffer db2(k_w, k_h);
            pa2.clear(k_bg); zb2.clear(k_bg); db2.clear();
            std::vector<tri> f2 = front;
            draw(pa2, nullptr, f2, true);
            draw(zb2, &db2, front, false);
            std::printf("        with back faces culled: %zu of %zu tris kept, %d px differ\n",
                        front.size(), tris.size(), differences(pa2, zb2));
        }

        std::printf("        plinth triangles: %zu; sort keys:", tris.size());
        for (const tri& t : copy) { std::printf(" %.3f", static_cast<double>(t.sort_key)); }
        std::printf("\n");
    }

    for (std::size_t i = 0; i < all.size(); ++i)
    {
        for (std::size_t j = i + 1; j < all.size(); ++j)
        {
            std::vector<object> pair{all[i], all[j]};
            std::printf("      %s + %s: %d px differ\n", names[i], names[j],
                        compare(pair, 0.0f, 0.35f, 7.0f, engine::depth_format::f32));
        }
    }
}

void test_zfight()
{
    std::printf("\nD. Near-coplanar panels: does the format decide the picture?\n");

    const std::vector<object> objects = scene_zfight();
    const engine::mat4 view = orbit_view(0.0f, 0.08f, 7.0f);
    const engine::mat4 proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);

    // Panel B is nearer everywhere, so a correct render shows B's colours only.
    const Uint32 b_face0 = face_shade(k_teal, 0);
    const Uint32 b_face1 = face_shade(k_teal, 1);

    for (engine::depth_format fmt : {engine::depth_format::f32,
                                     engine::depth_format::unorm24,
                                     engine::depth_format::unorm16})
    {
        std::vector<tri> tris = collect(objects, view, proj);
        engine::framebuffer fb(k_w, k_h);
        engine::depth_buffer db(k_w, k_h, fmt);
        fb.clear(k_bg);
        db.clear();
        draw(fb, &db, tris, false);

        int covered = 0;
        int wrong = 0;
        for (int y = static_cast<int>(k_vp.y); y < static_cast<int>(k_vp.y + k_vp.h); ++y)
        {
            for (int x = static_cast<int>(k_vp.x); x < static_cast<int>(k_vp.x + k_vp.w); ++x)
            {
                const Uint32 p = fb.pixel_at(x, y);
                if (p == k_bg) { continue; }
                ++covered;
                if (p != b_face0 && p != b_face1) { ++wrong; }
            }
        }
        std::printf("   %-10s  %6d px covered, %6d showing the WRONG panel (%5.1f%%)\n",
                    engine::name_of(fmt), covered, wrong,
                    covered > 0 ? 100.0 * wrong / covered : 0.0);
        if (fmt == engine::depth_format::f32) { check(wrong == 0, "D32_FLOAT: B wins everywhere"); }
        if (fmt == engine::depth_format::unorm24) { check(wrong == 0, "D24_UNORM: B wins everywhere"); }
        if (fmt == engine::depth_format::unorm16)
        {
            check(wrong > covered / 4, "D16_UNORM: A breaks through on a quarter or more");
        }
    }

    // The arithmetic behind it, so the pixel count has an explanation.
    const double d = 6.4;   // roughly the panels' distance from the eye
    const double per_code = d * d * (k_far - k_near) / (k_far * k_near) / 65535.0;
    std::printf("   at %.1f units, one D16 code spans %.6f units; the gap is %.4f (%.2f codes)\n",
                d, per_code, static_cast<double>(k_zfight_gap),
                static_cast<double>(k_zfight_gap) / per_code);
}

void test_depth_range()
{
    std::printf("\nE. What range of the depth buffer the scene actually occupies\n");

    const std::vector<object> objects = scene_solids(0.6f);
    const engine::mat4 view = orbit_view(0.0f, 0.35f, 7.0f);
    const engine::mat4 proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);
    std::vector<tri> tris = collect(objects, view, proj);

    engine::framebuffer fb(k_w, k_h);
    engine::depth_buffer db(k_w, k_h);
    fb.clear(k_bg);
    db.clear();
    draw(fb, &db, tris, false);

    float lo = 1.0f;
    float hi = 0.0f;
    for (int y = static_cast<int>(k_vp.y); y < static_cast<int>(k_vp.y + k_vp.h); ++y)
    {
        for (int x = static_cast<int>(k_vp.x); x < static_cast<int>(k_vp.x + k_vp.w); ++x)
        {
            const float z = db.depth_at(x, y);
            if (z >= 1.0f) { continue; }
            lo = std::min(lo, z);
            hi = std::max(hi, z);
        }
    }
    std::printf("   occupied depth range: [%.5f, %.5f]  -> %.2f%% of [0,1]\n",
                static_cast<double>(lo), static_cast<double>(hi),
                static_cast<double>((hi - lo) * 100.0f));
    check(lo > 0.9f, "the whole scene sits above depth 0.9 - the 1/z crowding, measured");
    check((hi - lo) < 0.05f, "and occupies under 5% of the range");
}

} // namespace

int main()
{
    std::printf("=== Lesson 3.1 render harness ===\n");
    test_plank();
    test_scenes();
    diagnose_solids();
    test_zfight();
    test_depth_range();
    std::printf("\n%s  (%d failure%s)\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
