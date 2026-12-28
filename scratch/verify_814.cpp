// scratch/verify_814.cpp — every number Lesson 8.14 prints, measured rather than
// asserted.
//
// Build and run from the repository root:  sh scratch/build_verify_814.sh
//
// Nine sections, in the lesson's order:
//
//   A  a ray against a solid                     §3
//   B  a ray against a triangle                  §4
//   C  a ray through the grid                    §5
//   D  a shape through the grid, and a stale one §6
//   E  the tree                                  §7
//   F  a shape against a mesh                    §8
//   G  the edge that is not there                §9
//   H  what a sheet cannot do                    §10
//   I  the level, and the bill                   §11
//
// EVERY SECTION CARRIES A CONTROL, as in 8.10 through 8.13: the version of the code
// the section argues against, run on the same input, so that a check which passes
// could have failed. The controls live in this file and not in the engine.
//
// THE LEVEL IS NOT OURS. Sections E, F and I load assets/courtyard.glb, which
// Blender triangulated, split and exported (scratch/make_level.py). Sections that
// need a shape whose answer is known by hand build their own.
//
// TIMINGS ARE MINIMA over repetitions, and this lesson's were taken on a different
// machine from the rest of the module's: an x86-64 virtual machine, where 8.13's
// 10,000-box corridor costs 1,373 µs and not the 847 its page prints. Compare
// numbers within this log, not across lessons.

#include <engine/gfx/gltf.hpp>
#include <engine/math/quat.hpp>
#include <engine/math/ray.hpp>
#include <engine/math/vec3.hpp>
#include <engine/phys/broadphase.hpp>
#include <engine/phys/cast.hpp>
#include <engine/phys/character.hpp>
#include <engine/phys/collide.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/epa.hpp>
#include <engine/phys/gjk.hpp>
#include <engine/phys/manifold.hpp>
#include <engine/phys/mesh_collider.hpp>
#include <engine/phys/query.hpp>
#include <engine/phys/raycast.hpp>
#include <engine/phys/rigid_body.hpp>
#include <engine/phys/shape.hpp>
#include <engine/phys/solver.hpp>
#include <engine/phys/triangle.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

using engine::aabb;
using engine::cross;
using engine::dot;
using engine::length;
using engine::length_squared;
using engine::normalised;
using engine::quat;
using engine::quat_from_axis_angle;
using engine::ray;
using engine::ray_between;
using engine::rotate;
using engine::slab_ray;
using engine::vec3;

using namespace engine::phys;

namespace
{

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok)
    {
        ++g_failures;
        std::printf("  FAIL  %s\n", what);
    }
}

void rule(const char* title)
{
    std::printf("\n%s\n", title);
    for (int i = 0; i < 78; ++i) { std::putchar('-'); }
    std::putchar('\n');
}

/// The same deterministic generator 8.1–8.13 used, for the same reason.
class rng
{
public:
    explicit rng(std::uint32_t seed) : state_(seed | 1u) {}

    std::uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
    vec3 in_box(float r) { return {range(-r, r), range(-r, r), range(-r, r)}; }
    vec3 direction()
    {
        while (true)
        {
            const vec3 v = in_box(1.0f);
            const float l2 = length_squared(v);
            if (l2 > 1e-3f && l2 <= 1.0f) { return v / std::sqrt(l2); }
        }
    }
    quat rotation() { return quat_from_axis_angle(direction(), range(0.0f, 6.2831853f)); }

private:
    std::uint32_t state_;
};

/// The least time `f` took over `reps` runs, in nanoseconds.
template <class F>
double best_ns(int reps, F&& f)
{
    double best = 1e300;
    for (int i = 0; i < reps; ++i)
    {
        const auto t0 = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count());
    }
    return best;
}

volatile float g_sink = 0.0f;   // so that a timed loop is not optimised away

// ---------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------

struct soup
{
    std::vector<vec3> v;
    std::vector<std::uint32_t> i;

    [[nodiscard]] triangle tri(std::size_t k) const { return {v[i[3 * k]], v[i[3 * k + 1]], v[i[3 * k + 2]]}; }
    [[nodiscard]] std::size_t size() const { return i.size() / 3; }
};

/// A closed ball of triangles: an icosahedron, split `levels` times. Every vertex is
/// shared, so a ray from inside MUST leave through something.
soup icosphere(int levels, float radius)
{
    const float p = 1.618033988749895f;
    soup s;
    s.v = {{-1, p, 0}, {1, p, 0}, {-1, -p, 0}, {1, -p, 0}, {0, -1, p}, {0, 1, p},
           {0, -1, -p}, {0, 1, -p}, {p, 0, -1}, {p, 0, 1}, {-p, 0, -1}, {-p, 0, 1}};
    s.i = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
           3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (int l = 0; l < levels; ++l)
    {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> mid;
        const auto middle = [&](std::uint32_t a, std::uint32_t b) {
            const auto key = std::minmax(a, b);
            const auto it = mid.find(key);
            if (it != mid.end()) { return it->second; }
            const auto id = static_cast<std::uint32_t>(s.v.size());
            s.v.push_back((s.v[a] + s.v[b]) * 0.5f);
            mid.emplace(key, id);
            return id;
        };
        std::vector<std::uint32_t> next;
        for (std::size_t k = 0; k < s.size(); ++k)
        {
            const std::uint32_t a = s.i[3 * k];
            const std::uint32_t b = s.i[3 * k + 1];
            const std::uint32_t c = s.i[3 * k + 2];
            const std::uint32_t ab = middle(a, b);
            const std::uint32_t bc = middle(b, c);
            const std::uint32_t ca = middle(c, a);
            for (std::uint32_t x : {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca}) { next.push_back(x); }
        }
        s.i = std::move(next);
    }
    for (vec3& v : s.v) { v = normalised(v) * radius; }
    return s;
}

/// A sheet of nx × nz squares, two triangles each, `height(x, z)` metres up. Wound
/// so that the front is +y.
template <class Height>
soup sheet(float x0, float x1, float z0, float z1, int nx, int nz, Height&& height)
{
    soup s;
    for (int j = 0; j <= nz; ++j)
    {
        for (int k = 0; k <= nx; ++k)
        {
            const float x = x0 + (x1 - x0) * static_cast<float>(k) / static_cast<float>(nx);
            const float z = z0 + (z1 - z0) * static_cast<float>(j) / static_cast<float>(nz);
            s.v.push_back({x, height(x, z), z});
        }
    }
    const auto id = [&](int k, int j) { return static_cast<std::uint32_t>(j * (nx + 1) + k); };
    for (int j = 0; j < nz; ++j)
    {
        for (int k = 0; k < nx; ++k)
        {
            for (std::uint32_t x : {id(k, j), id(k, j + 1), id(k + 1, j + 1), id(k, j), id(k + 1, j + 1), id(k + 1, j)})
            {
                s.i.push_back(x);
            }
        }
    }
    return s;
}

/// The level, as the demo loads it: every primitive of the glTF, carried into world
/// space by its node, in one list. The vertices stay SPLIT, as Blender wrote them.
soup load_courtyard()
{
    soup s;
    engine::gltf_scene_data scene;
    const engine::gltf_report r = engine::load_gltf("assets/courtyard.glb", scene);
    if (!r.ok()) { std::printf("  cannot load assets/courtyard.glb: run from the repository root\n"); return s; }
    for (const engine::gltf_primitive& p : scene.primitives)
    {
        const auto base = static_cast<std::uint32_t>(s.v.size());
        for (const vec3& v : p.geometry.vertices)
        {
            const engine::vec4 w = p.world_from_local * engine::point(v);
            s.v.push_back({w.x, w.y, w.z});
        }
        for (const std::uint16_t i : p.geometry.indices) { s.i.push_back(base + i); }
    }
    return s;
}

mesh_collider build(const soup& s, const mesh_build_config& cfg = {}, mesh_report* report = nullptr)
{
    mesh_collider m;
    const mesh_report r = m.build(s.v, std::span<const std::uint32_t>{s.i}, cfg);
    if (report != nullptr) { *report = r; }
    return m;
}

// ---------------------------------------------------------------------------
// A — a ray against a solid
// ---------------------------------------------------------------------------

/// The sphere test as every textbook prints it: `b² − ac`, in floats.
bool textbook_sphere(const ray& r, const engine::sphere& s, float& t)
{
    const vec3 m = r.origin - s.centre;
    const float a = dot(r.displacement, r.displacement);
    const float b = 2.0f * dot(m, r.displacement);
    const float c = dot(m, m) - s.radius * s.radius;
    const float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f) { return false; }
    t = (-b - std::sqrt(disc)) / (2.0f * a);
    return t >= 0.0f && t <= 1.0f;
}

/// The same question in double, for a referee.
bool exact_sphere(const ray& r, const engine::sphere& s, double& t)
{
    const double m[3] = {double(r.origin.x) - s.centre.x, double(r.origin.y) - s.centre.y,
                         double(r.origin.z) - s.centre.z};
    const double d[3] = {r.displacement.x, r.displacement.y, r.displacement.z};
    const double a = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    const double b = m[0] * d[0] + m[1] * d[1] + m[2] * d[2];
    const double tc = -b / a;
    double h2 = double(s.radius) * s.radius;
    for (int i = 0; i < 3; ++i) { const double p = m[i] + d[i] * tc; h2 -= p * p; }
    if (h2 < 0.0) { return false; }
    t = tc - std::sqrt(h2 / a);
    return t >= 0.0 && t <= 1.0;
}

/// The popular slab test: `min` and `max` of the two products, `std::min` semantics.
bool popular_slab(const slab_ray& r, const aabb& box, float t_max)
{
    float enter = 0.0f;
    float exit = t_max;
    const auto slab = [&](float o, float inv, float lo, float hi) {
        const float t0 = (lo - o) * inv;
        const float t1 = (hi - o) * inv;
        enter = std::max(enter, std::min(t0, t1));
        exit = std::min(exit, std::max(t0, t1));
    };
    slab(r.origin.x, r.inverse.x, box.min.x, box.max.x);
    slab(r.origin.y, r.inverse.y, box.min.y, box.max.y);
    slab(r.origin.z, r.inverse.z, box.min.z, box.max.z);
    return enter <= exit;
}

/// The distance from a point to a placed shape, in double: the textbook formulas, and
/// nothing the engine uses.
double distance_to(const placed_shape& p, const double q[3], double n[3])
{
    const auto len = [](double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); };
    if (p.kind == shape_kind::box)
    {
        const vec3 ax[3] = {p.b.axes.c0, p.b.axes.c1, p.b.axes.c2};
        double o[3];
        double outside[3];
        double inside = -1e30;
        for (int i = 0; i < 3; ++i)
        {
            const double l = (q[0] - p.b.centre.x) * ax[i].x + (q[1] - p.b.centre.y) * ax[i].y + (q[2] - p.b.centre.z) * ax[i].z;
            o[i] = std::fabs(l) - p.b.half(i);
            outside[i] = std::max(o[i], 0.0) * (l < 0 ? -1.0 : 1.0);
            inside = std::max(inside, o[i]);
        }
        const double d = len(outside[0], outside[1], outside[2]);
        for (int k = 0; k < 3; ++k)
        {
            const float c[3] = {ax[0].x, ax[1].x, ax[2].x};
            const float cy[3] = {ax[0].y, ax[1].y, ax[2].y};
            const float cz[3] = {ax[0].z, ax[1].z, ax[2].z};
            const float* row = k == 0 ? c : k == 1 ? cy : cz;
            n[k] = d > 0.0 ? (outside[0] * row[0] + outside[1] * row[1] + outside[2] * row[2]) / d : 0.0;
        }
        return d > 0.0 ? d : inside;
    }
    const vec3 c = p.kind == shape_kind::sphere ? p.s.centre : p.c.centre;
    const vec3 a = p.kind == shape_kind::sphere ? vec3{0, 1, 0} : p.c.axis;
    const double hh = p.kind == shape_kind::sphere ? 0.0 : p.c.half_height;
    const double radius = p.kind == shape_kind::sphere ? p.s.radius : p.c.radius;
    const double m[3] = {q[0] - c.x, q[1] - c.y, q[2] - c.z};
    const double along = std::clamp(m[0] * a.x + m[1] * a.y + m[2] * a.z, -hh, hh);
    const double e[3] = {m[0] - along * a.x, m[1] - along * a.y, m[2] - along * a.z};
    const double d = len(e[0], e[1], e[2]);
    for (int k = 0; k < 3; ++k) { n[k] = e[k] / d; }
    return d - radius;
}

/// March along the ray by the distance to the shape. It cannot pass the surface, and
/// on a graze it crawls, so it is given a lot of steps.
bool marched(const ray& r, const placed_shape& p, double& t)
{
    const double d[3] = {r.displacement.x, r.displacement.y, r.displacement.z};
    const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    t = 0.0;
    for (int i = 0; i < 20000; ++i)
    {
        const double q[3] = {r.origin.x + d[0] * t, r.origin.y + d[1] * t, r.origin.z + d[2] * t};
        double n[3];
        const double gap = distance_to(p, q, n);
        if (gap < 1e-9) { return true; }
        t += gap / len;
        if (t > 1.0) { return false; }
    }
    return true;
}

vec3 true_normal(const placed_shape& p, const ray& r, double t)
{
    const double back = t - 1e-6 / r.length();   // a micron short of it, so the direction is defined
    const double q[3] = {r.origin.x + r.displacement.x * back, r.origin.y + r.displacement.y * back,
                         r.origin.z + r.displacement.z * back};
    double n[3];
    (void)distance_to(p, q, n);
    return {float(n[0]), float(n[1]), float(n[2])};
}

/// This lesson's first draft of the point cast: right up to the last line, which took
/// the remaining gap from `cast_result::distance`.
double last_step_from_bound(const ray& r, const convex& c)
{
    cast_config cfg;
    cfg.skin = 1e-3f;
    const engine::sphere point{r.origin, 0.0f};
    const cast_result h = cast(as_convex(point), r.displacement, c, cfg);
    return h.t + h.distance / -dot(r.displacement, h.surface_normal);
}

void section_a()
{
    rule("§3  A RAY AGAINST A SOLID");

    // A1: every closed form, and `cast` of a point, against a referee that shares no
    // line of code with either: sphere tracing in double, stepping by the distance to
    // the shape until it is a nanometre away.
    std::printf("  40,000 rays at each shape, against a referee marched in double\n");
    std::printf("    shape        hits   wrong yes/no        worst position        worst normal      ns\n");
    std::printf("                         form   cast       form        cast          form          form   cast\n");
    rng g(814);
    const shape shapes[3] = {sphere_shape(0.7f), box_shape(vec3{0.4f, 0.9f, 0.6f}), capsule_shape(0.35f, 0.8f)};
    for (const shape& s : shapes)
    {
        std::vector<ray> rays;
        std::vector<placed_shape> placed;
        const int n = 40000;
        for (int k = 0; k < n; ++k)
        {
            const vec3 at = g.in_box(1.0f);
            placed.push_back(place(s, at, g.rotation()));
            const vec3 from = at + g.direction() * g.range(1.5f, 5.0f);
            rays.push_back({from, (at + g.in_box(0.9f) - from) * 1.6f});
        }
        int hits = 0;
        int wrong_form = 0;
        int wrong_cast = 0;
        double worst_form = 0.0;
        double worst_cast = 0.0;
        double worst_draft = 0.0;
        double worst_n = 0.0;
        for (int k = 0; k < n; ++k)
        {
            const ray& r = rays[static_cast<std::size_t>(k)];
            const placed_shape& p = placed[static_cast<std::size_t>(k)];
            double t = 0.0;
            const bool truth = marched(r, p, t);
            const ray_hit x = raycast(r, p);
            const ray_hit y = raycast(r, p.view());
            hits += truth ? 1 : 0;
            wrong_form += x.hit() != truth ? 1 : 0;
            wrong_cast += y.hit() != truth ? 1 : 0;
            if (!truth) { continue; }
            // How far apart two answers are ALONG the ray says more about the grazing
            // angle than about the answer, so measure across the surface: the error in
            // the hit's depth, `|dt|·len·cos`.
            const double depth = r.length() * std::fabs(dot(normalised(r.displacement), x.normal));
            if (x.hit()) { worst_form = std::max(worst_form, std::fabs(x.t - t) * depth); }
            // The cast closes its last millimetre along a tangent plane, which on a graze is
            // a long way from the surface; that is its price and not the subject here.
            const bool square = depth > 0.3 * r.length();
            if (square && y.hit()) { worst_cast = std::max(worst_cast, std::fabs(y.t - t) * depth); }
            if (square && y.hit()) { worst_draft = std::max(worst_draft, std::fabs(last_step_from_bound(r, p.view()) - t) * depth); }
            if (x.hit()) { worst_n = std::max(worst_n, double(length(x.normal - true_normal(p, r, t)))); }
        }
        const double ns = best_ns(9, [&] {
            float sum = 0.0f;
            for (int k = 0; k < 4000; ++k) { sum += raycast(rays[std::size_t(k)], placed[std::size_t(k)]).t; }
            g_sink = sum;
        }) / 4000.0;
        const double ns_cast = best_ns(3, [&] {
            float sum = 0.0f;
            for (int k = 0; k < 4000; ++k) { sum += raycast(rays[std::size_t(k)], placed[std::size_t(k)].view()).t; }
            g_sink = sum;
        }) / 4000.0;
        std::printf("    %-8s %7d %8d %6d %10.2e m %10.2e m %12.2e %8.1f %6.0f\n", name_of(s.kind), hits, wrong_form,
                    wrong_cast, worst_form, worst_cast, worst_n, ns, ns_cast);
        std::printf("             (closing the last millimetre from the cast's certified bound: %.2e m)\n", worst_draft);
        if (s.kind == shape_kind::capsule) { check(worst_draft > 10.0 * worst_cast, "A1: a lower bound is not a measurement"); }
        check(wrong_form <= 2, "A1: the closed form is right about whether");
        check(worst_form < 1e-5, "A1: ...and about where, to microns");
        check(worst_cast < 5e-3, "A1: a cast of a point agrees, to its skin");
        check(ns_cast > 5.0 * ns, "A1: and the closed form is much the cheaper");
    }

    // A2: inside.
    {
        int right = 0;
        const int n = 3000;
        for (int k = 0; k < n; ++k)
        {
            const shape& s = shapes[k % 3];
            const vec3 at = g.in_box(1.0f);
            const quat q = g.rotation();
            const vec3 inside = at + rotate(q, vec3{0.2f * g.range(-1, 1), 0.3f * g.range(-1, 1), 0.2f * g.range(-1, 1)});
            const ray r{inside, g.direction() * 5.0f};
            right += raycast(r, place(s, at, q)).status == cast_status::started_inside ? 1 : 0;
        }
        std::printf("\n  %d rays that start inside a solid: %d say so, %d claim a surface\n", n, right, n - right);
        check(right == n, "A2: a ray that starts inside says so");

        // A ray with no length, a metre away from each shape and above a triangle.
        int silent = 0;
        const ray nowhere{vec3{0.0f, 2.0f, 0.0f}, vec3{}};
        for (const shape& s : shapes) { silent += raycast(nowhere, place(s, vec3{}, quat{})).status == cast_status::clear ? 1 : 0; }
        silent += raycast(triangle_ray{nowhere}, triangle{vec3{-1, 0, 1}, vec3{1, 0, 1}, vec3{0, 0, -1}}).hit ? 0 : 1;
        check(silent == 4, "A2: a ray of no length meets nothing");
    }

    // A3: the discriminant, and distance.
    std::printf("\n  a ball of radius 0.5 m, aimed at from farther and farther away; 20,000 rays per row, aimed\n"
                "  uniformly over a disc of radius 1 m (a quarter should hit)\n");
    std::printf("     distance      true hits   b²−4ac wrong   ours wrong   worst error b²−4ac      ours\n");
    int textbook_far = 0;
    int ours_far = 0;
    for (float distance : {10.0f, 100.0f, 1000.0f, 4000.0f, 10000.0f})
    {
        const engine::sphere s{vec3{0.0f, 0.0f, 0.0f}, 0.5f};
        int hits = 0;
        int wrong_t = 0;
        int wrong_o = 0;
        double err_t = 0.0;
        double err_o = 0.0;
        for (int k = 0; k < 20000; ++k)
        {
            const vec3 dir = g.direction();
            const vec3 from = dir * -distance;
            const vec3 side = normalised(cross(dir, std::fabs(dir.x) < 0.7f ? vec3{1, 0, 0} : vec3{0, 1, 0}));
            const vec3 up = cross(dir, side);
            const float a = g.range(0.0f, 6.2831853f);
            const float rad = std::sqrt(g.unit());
            const vec3 aim = (side * std::cos(a) + up * std::sin(a)) * rad;
            const ray r{from, (aim - from) * 1.5f};
            double te = 0.0;
            float tt = 0.0f;
            const bool he = exact_sphere(r, s, te);
            const bool ht = textbook_sphere(r, s, tt);
            const ray_hit h = raycast(r, s);
            hits += he ? 1 : 0;
            wrong_t += ht != he ? 1 : 0;
            wrong_o += h.hit() != he ? 1 : 0;
            if (he && ht) { err_t = std::max(err_t, std::fabs(double(tt) - te) * r.length()); }
            if (he && h.hit()) { err_o = std::max(err_o, std::fabs(double(h.t) - te) * r.length()); }
        }
        std::printf("    %7.0f m %14d %14d %12d %16.4f m %9.4f m\n", double(distance), hits, wrong_t, wrong_o, err_t, err_o);
        if (distance == 4000.0f) { textbook_far = wrong_t; ours_far = wrong_o; }
    }
    check(textbook_far > 1000, "A3: the textbook discriminant loses the ball");
    check(ours_far * 20 < textbook_far, "A3: the closest approach does not");

    // A4: parallel rays that start exactly on a face.
    {
        const aabb box{vec3{0, 0, 0}, vec3{1, 1, 1}};
        int ours[2] = {0, 0};
        int popular[2] = {0, 0};
        const int n = 10000;
        for (int k = 0; k < n; ++k)
        {
            for (int far = 0; far < 2; ++far)
            {
                // Down the y axis, lying in the plane x = 0 or x = 1.
                const ray r{vec3{float(far), 3.0f, g.range(0.1f, 0.9f)}, vec3{0.0f, -6.0f, 0.0f}};
                float t = 0.0f;
                ours[far] += ray_hits_box(slab_ray{r}, box, 1.0f, t) ? 1 : 0;
                popular[far] += popular_slab(slab_ray{r}, box, 1.0f) ? 1 : 0;
            }
        }
        std::printf("\n  %d vertical rays lying exactly in a face of a unit box\n", n);
        std::printf("    in the plane x = min:   min/max form hits %5d   ours %5d\n", popular[0], ours[0]);
        std::printf("    in the plane x = max:   min/max form hits %5d   ours %5d\n", popular[1], ours[1]);
        check(ours[0] == n && ours[1] == n, "A4: a face is part of its box, both of them");
        check(popular[0] == n && popular[1] == 0, "A4: the min/max form gets one of the two");
    }

    // A5: what is under the cursor. Project a point with 2.10's matrix, take the pixel it
    // lands on, ask for the ray through that pixel, and see how far the ray passes from
    // the point it started as.
    {
        double worst = 0.0;
        const float fovy = 1.0f;
        const float aspect = 16.0f / 9.0f;
        for (int k = 0; k < 20000; ++k)
        {
            const vec3 eye = g.in_box(20.0f);
            const vec3 forward = normalised(vec3{g.range(-1, 1), g.range(-0.8f, 0.8f), g.range(-1, 1)});
            const vec3 right = normalised(cross(forward, vec3{0, 1, 0}));
            const vec3 up = cross(right, forward);
            const vec3 p = eye + forward * g.range(1.0f, 40.0f) + right * g.range(-3, 3) + up * g.range(-2, 2);
            const engine::vec4 clip = engine::perspective(fovy, aspect, 0.1f, 100.0f) *
                                      (engine::look_at(eye, eye + forward, vec3{0, 1, 0}) * engine::point(p));
            const ray r = engine::ray_through(eye, forward, right, up, fovy, aspect, clip.x / clip.w, clip.y / clip.w, 60.0f);
            const vec3 d = normalised(r.displacement);
            const vec3 m = p - eye;
            worst = std::max(worst, double(length(m - d * dot(m, d)) / length(m)));
        }
        std::printf("\n  20,000 points projected to a pixel and asked for again: the ray passes within %.1e of\n"
                    "    the distance to them\n", worst);
        check(worst < 1e-5, "A5: the ray through a pixel is the projection read backwards");
    }
}

// ---------------------------------------------------------------------------
// B — a ray against a triangle
// ---------------------------------------------------------------------------

/// Möller and Trumbore 1997, as usually typed, two-sided. `eps` widens the triangle.
bool moller_trumbore(const ray& r, const triangle& tri, float eps, float& t)
{
    const vec3 e1 = tri.b - tri.a;
    const vec3 e2 = tri.c - tri.a;
    const vec3 p = cross(r.displacement, e2);
    const float det = dot(e1, p);
    if (det == 0.0f) { return false; }
    const float inv = 1.0f / det;
    const vec3 s = r.origin - tri.a;
    const float u = dot(s, p) * inv;
    if (u < -eps || u > 1.0f + eps) { return false; }
    const vec3 q = cross(s, e1);
    const float v = dot(r.displacement, q) * inv;
    if (v < -eps || u + v > 1.0f + eps) { return false; }
    t = dot(e2, q) * inv;
    return t >= 0.0f && t <= 1.0f;
}

void section_b()
{
    rule("§4  A RAY AGAINST A TRIANGLE");

    // B1: the worked example, by the engine.
    {
        const triangle tri{vec3{0, 0, 0}, vec3{4, 0, 0}, vec3{0, 0, -4}};
        const ray r{vec3{1.0f, 2.0f, -1.0f}, vec3{0.0f, -4.0f, 0.0f}};
        const triangle_hit h = raycast(triangle_ray{r}, tri);
        std::printf("  worked example: hit %d, front %d, t = %.6f, weights (%.4f, %.4f, %.4f)\n", int(h.hit), int(h.front),
                    double(h.t), double(h.w0), double(h.w1), double(h.w2));
        check(h.hit && h.front && h.t == 0.5f, "B1: the worked example");
        check(h.w0 == 0.5f && h.w1 == 0.25f && h.w2 == 0.25f, "B1: ...and its weights");
        const ray up{vec3{1.0f, -2.0f, -1.0f}, vec3{0.0f, 4.0f, 0.0f}};
        check(raycast(triangle_ray{up}, tri).hit && !raycast(triangle_ray{up}, tri).front, "B1: from below it is the back");
    }

    // B2: a closed ball, shot at from inside, along its edges and at its corners.
    const soup ball = icosphere(3, 10.0f);
    std::printf("\n  a closed ball of %zu triangles, 10 m across the middle, shot at from inside\n", ball.size());
    std::printf("    aimed at                rays   M–T, eps 0   M–T, eps 1e-6   ours    (rays that got out)\n");
    rng g(4);
    int leaks_mt = 0;
    int leaks_ours = 0;
    int leaks_eps = 0;
    for (int what = 0; what < 3; ++what)
    {
        int out_mt = 0;
        int out_eps = 0;
        int out_ours = 0;
        const int n = 30000;
        for (int k = 0; k < n; ++k)
        {
            const triangle tri = ball.tri(g.next() % ball.size());
            vec3 at;
            if (what == 0) { const float u = g.unit(), v = g.unit() * (1.0f - u); at = tri.a + (tri.b - tri.a) * u + (tri.c - tri.a) * v; }
            if (what == 1) { at = tri.a + (tri.b - tri.a) * g.unit(); }
            if (what == 2) { at = tri.a; }
            const vec3 from = g.in_box(3.0f);
            const ray r{from, (at - from) * 2.0f};
            const triangle_ray p{r};
            bool mt = false;
            bool me = false;
            bool ow = false;
            float t = 0.0f;
            for (std::size_t i = 0; i < ball.size(); ++i)
            {
                const triangle x = ball.tri(i);
                mt = mt || moller_trumbore(r, x, 0.0f, t);
                me = me || moller_trumbore(r, x, 1e-6f, t);
                ow = ow || raycast(p, x).hit;
            }
            out_mt += mt ? 0 : 1;
            out_eps += me ? 0 : 1;
            out_ours += ow ? 0 : 1;
        }
        const char* names[3] = {"the middle of a face", "a point on an edge", "a corner"};
        std::printf("    %-22s %6d %12d %15d %6d\n", names[what], n, out_mt, out_eps, out_ours);
        leaks_mt += out_mt;
        leaks_eps += out_eps;
        leaks_ours += out_ours;
    }
    check(leaks_mt > 0, "B2: Möller–Trumbore leaks through shared edges");
    check(leaks_ours == 0, "B2: the shared-shear test never does");
    std::printf("    the epsilon that hides it here makes every triangle bigger by a millionth of itself, and\n"
                "    leaks %d; ours needs no number\n", leaks_eps);

    // B3: the cost of agreeing.
    {
        std::vector<ray> rays;
        for (int k = 0; k < 64; ++k) { const vec3 f = g.in_box(3.0f); rays.push_back({f, g.direction() * 30.0f}); }
        std::vector<triangle> tris;
        for (std::size_t i = 0; i < ball.size(); ++i) { tris.push_back(ball.tri(i)); }
        const double pairs = double(rays.size() * tris.size());
        const double mt = best_ns(7, [&] {
            int c = 0;
            float t = 0.0f;
            for (const ray& r : rays) { for (const triangle& x : tris) { c += moller_trumbore(r, x, 0.0f, t) ? 1 : 0; } }
            g_sink = float(c);
        }) / pairs;
        const double ours = best_ns(7, [&] {
            int c = 0;
            for (const ray& r : rays) { const triangle_ray p{r}; for (const triangle& x : tris) { c += raycast(p, x).hit ? 1 : 0; } }
            g_sink = float(c);
        }) / pairs;
        std::printf("\n  a triangle test: Möller–Trumbore %.1f ns, inlined here; ours %.1f ns, through a call\n", mt, ours);
    }
}

// ---------------------------------------------------------------------------
// C — a ray through the grid
// ---------------------------------------------------------------------------

struct scene
{
    std::vector<rigid_body> bodies;
    std::vector<shape> shapes;
    std::vector<proxy> proxies;
    uniform_grid grid;

    std::uint32_t add(const rigid_body& b, const shape& s)
    {
        bodies.push_back(b);
        shapes.push_back(s);
        return static_cast<std::uint32_t>(bodies.size() - 1);
    }
    void index(float cell = 0.0f, bool pairs = false)
    {
        proxies.clear();
        for (std::size_t i = 0; i < bodies.size(); ++i)
        {
            proxies.push_back({bounds_of(shapes[i], bodies[i].state.position, bodies[i].orientation),
                               static_cast<std::uint32_t>(i)});
        }
        broadphase_config cfg;
        cfg.cell_size = cell;
        cfg.make_pairs = pairs;
        grid.build(proxies, cfg);
    }
    [[nodiscard]] query_world world(bool use_grid = true) const
    {
        query_world w;
        w.bodies = bodies;
        w.shapes = shapes;
        w.grid = use_grid ? &grid : nullptr;
        return w;
    }
};

/// Boxes, balls and capsules of mixed sizes, scattered through a cube.
scene scatter(rng& g, int n, float half)
{
    scene s;
    for (int k = 0; k < n; ++k)
    {
        rigid_body b = make_fixed(g.in_box(half));
        b.orientation = g.rotation();
        const float r = g.range(0.2f, 0.9f);
        const int kind = k % 3;
        s.add(b, kind == 0 ? sphere_shape(r) : kind == 1 ? box_shape(vec3{r, 0.5f * r, 0.8f * r}) : capsule_shape(0.4f * r, r));
    }
    return s;
}

/// The walk with the mistake in it: stop as soon as a cell yields a hit. Built out of
/// the engine's own `walk`, one cell's worth of ray at a time.
bool stop_at_first(const scene& s, const ray& r, float cell, float& t_out)
{
    const float len = r.length();
    const int steps = std::max(1, int(std::ceil(len / (0.25f * cell))));
    for (int k = 0; k < steps; ++k)
    {
        // Everything whose BOX is in the cell the ray is in now, tested over the whole
        // ray, and the best of those believed at once.
        const vec3 p = r.at((float(k) + 0.5f) / float(steps));
        const vec3 lo{std::floor(p.x / cell) * cell, std::floor(p.y / cell) * cell, std::floor(p.z / cell) * cell};
        const aabb box{lo + vec3{1e-4f, 1e-4f, 1e-4f}, lo + vec3{cell - 1e-4f, cell - 1e-4f, cell - 1e-4f}};
        float best = 2.0f;
        s.grid.for_each_in(box, [&](std::uint32_t i) {
            const ray_hit h = raycast(r, place(s.shapes[i], s.bodies[i].state.position, s.bodies[i].orientation));
            if (h.hit()) { best = std::min(best, h.t); }
        });
        if (best <= 1.0f) { t_out = best; return true; }
    }
    return false;
}

void section_c()
{
    rule("§5  A RAY THROUGH THE GRID");
    rng g(58);

    // C1: against every body, over cell sizes.
    const scene base = scatter(g, 2000, 20.0f);
    std::vector<ray> rays;
    for (int k = 0; k < 20000; ++k) { const vec3 f = g.in_box(30.0f); rays.push_back(ray_between(f, g.in_box(20.0f))); }
    // ...and some that run exactly along the axes, from exact grid coordinates.
    for (int k = 0; k < 4000; ++k)
    {
        const vec3 f{std::floor(g.range(-20, 20)), std::floor(g.range(-20, 20)), std::floor(g.range(-20, 20))};
        const float l = g.unit() < 0.5f ? 40.0f : -40.0f;
        rays.push_back({f, k % 3 == 0 ? vec3{l, 0, 0} : k % 3 == 1 ? vec3{0, l, 0} : vec3{0, 0, l}});
    }
    std::vector<query_hit> truth;
    for (const ray& r : rays) { truth.push_back(raycast(base.world(false), r)); }
    int hits = 0;
    for (const query_hit& h : truth) { hits += h.hit() ? 1 : 0; }

    std::printf("  2,000 bodies in a 40 m cube, %zu rays, %d of which hit something\n", rays.size(), hits);
    std::printf("     cell    wrong      cells   entries   candidates    ns/ray\n");
    scene s = base;
    double at_auto = 0.0;
    for (float cell : {0.0f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f})
    {
        s.index(cell);
        int wrong = 0;
        double cells = 0;
        double entries = 0;
        double candidates = 0;
        for (std::size_t k = 0; k < rays.size(); ++k)
        {
            query_stats st;
            const query_hit h = raycast(s.world(), rays[k], {}, &st);
            wrong += h.hit() != truth[k].hit() || h.t != truth[k].t || h.body != truth[k].body ? 1 : 0;
            cells += st.grid.cells;
            entries += st.grid.entries;
            candidates += st.grid.candidates;
        }
        const double n = double(rays.size());
        const double ns = best_ns(3, [&] {
            float sum = 0.0f;
            for (std::size_t k = 0; k < 4000; ++k) { sum += raycast(s.world(), rays[k]).t; }
            g_sink = sum;
        }) / 4000.0;
        if (cell == 0.0f) { at_auto = ns; }
        std::printf("    %5.2f%c %6d %10.1f %9.1f %12.2f %9.0f\n", double(s.grid.stats().cell_size), cell == 0.0f ? '*' : ' ',
                    wrong, cells / n, entries / n, candidates / n, ns);
        check(wrong == 0, "C1: the walk finds what testing everything finds");
    }
    const double all = best_ns(3, [&] {
        float sum = 0.0f;
        for (std::size_t k = 0; k < 400; ++k) { sum += raycast(base.world(false), rays[k]).t; }
        g_sink = sum;
    }) / 400.0;
    std::printf("    * chosen by auto_cell_size.  Testing all 2,000: %.0f ns/ray, %.0fx\n", all, all / at_auto);
    check(all > 10.0 * at_auto, "C1: and costs a fraction");

    // C2: the tempting early exit. Beams, because a long thing's box covers many cells
    // that the thing itself is not in.
    {
        scene beams;
        for (int k = 0; k < 1200; ++k)
        {
            rigid_body b = make_fixed(g.in_box(20.0f));
            b.orientation = g.rotation();
            beams.add(b, k % 2 == 0 ? box_shape(vec3{3.0f, 0.1f, 0.1f}) : sphere_shape(0.3f));
        }
        beams.index(1.0f);
        int wrong = 0;
        int counted = 0;
        double worst = 0.0;
        for (std::size_t k = 0; k < 10000; ++k)
        {
            const query_hit best = raycast(beams.world(), rays[k]);
            float t = 0.0f;
            if (!stop_at_first(beams, rays[k], 1.0f, t)) { continue; }
            ++counted;
            if (t > best.t + 1e-6f) { ++wrong; worst = std::max(worst, double(t - best.t) * rays[k].length()); }
        }
        std::printf("\n  600 six-metre beams and 600 balls: stopping at the first cell that yields a hit\n"
                    "    reports %d of %d hits that are not the nearest thing, by up to %.2f m\n", wrong, counted, worst);
        check(wrong > 0 && worst > 1.0, "C2: a hit found in this cell can be met several cells on");
    }

    // C3: how often is a body met twice?
    {
        s.index(1.0f);
        std::vector<int> times(s.bodies.size());
        long long offered = 0;
        long long distinct = 0;
        long long twice = 0;
        for (std::size_t k = 0; k < rays.size(); ++k)
        {
            std::vector<std::uint32_t> seen;
            (void)s.grid.walk(rays[k], 1.0f, [&](std::uint32_t i, float t) { seen.push_back(i); ++offered; return t; });
            std::sort(seen.begin(), seen.end());
            const auto end = std::unique(seen.begin(), seen.end());
            distinct += end - seen.begin();
            twice += seen.end() - end;
        }
        std::printf("  bodies offered over all rays, at a 1 m cell: %lld, of which repeats: %lld\n", offered, twice);
        check(twice == 0, "C3: no body is offered twice, with nothing remembered");
        (void)distinct;
        (void)times;
    }
}

// ---------------------------------------------------------------------------
// D — a shape through the grid, and a stale one
// ---------------------------------------------------------------------------

constexpr float k_h = 1.0f / 60.0f;

/// 8.13's walking loop: the game keeps a velocity, a grounded character does not fall.
struct walker
{
    character ch{};
    character_config cfg{};
    vec3 vel{};
    move_report last{};

    void frame(const character_world& w, vec3 wish)
    {
        if (ch.grounded) { vel.y = 0.0f; }
        vel.x = wish.x;
        vel.z = wish.z;
        vel.y -= 9.81f * k_h;
        last = move_character(ch, vel * k_h, k_h, w, cfg);
        if (ch.grounded && vel.y < 0.0f) { vel.y = 0.0f; }
    }
    [[nodiscard]] float foot() const { return cfg.skin + cfg.radius + cfg.half_height; }
};

void section_d()
{
    rule("§6  A SHAPE THROUGH THE GRID");
    rng g(613);

    // D1: capsule sweeps, short and long, against testing everything.
    {
        scene s = scatter(g, 2000, 20.0f);
        s.index(1.0f);
        std::printf("  a capsule swept among 2,000 bodies, 1 m cells\n");
        std::printf("    length    sweeps    wrong   cells walked   cells in the trip's box   candidates\n");
        for (float len : {0.05f, 1.0f, 10.0f, 40.0f})
        {
            const int n = len > 5.0f ? 1000 : 3000;
            int wrong = 0;
            double cells = 0.0;
            double whole = 0.0;
            double cand = 0.0;
            for (int k = 0; k < n; ++k)
            {
                capsule c;
                c.centre = g.in_box(18.0f);
                c.axis = g.direction();
                c.half_height = 0.6f;
                c.radius = 0.3f;
                const vec3 d = g.direction() * len;
                cast_config cc;
                cc.skin = 0.01f;
                query_stats st;
                const query_hit a = shapecast(s.world(), as_convex(c), d, cc, {}, &st);
                const query_hit b = shapecast(s.world(false), as_convex(c), d, cc);
                wrong += a.hit() != b.hit() || a.t != b.t || a.body != b.body ? 1 : 0;
                cells += st.grid.cells;
                cand += st.candidates;
                aabb box = bounds_of(c);
                box.grow(cc.skin);
                aabb trip = box;
                trip.expand(aabb{box.min + d, box.max + d});
                whole += double(std::floor(trip.max.x) - std::floor(trip.min.x) + 1) *
                         (std::floor(trip.max.y) - std::floor(trip.min.y) + 1) *
                         (std::floor(trip.max.z) - std::floor(trip.min.z) + 1);
            }
            std::printf("    %5.2f m %8d %8d %14.1f %23.1f %14.2f\n", double(len), n, wrong, cells / n, whole / n, cand / n);
            check(wrong * 200 <= n, "D1: the sweep finds what testing everything finds");
            if (len == 40.0f) { check(whole > 10.0 * cells, "D1: and a long one does not read the air"); }
        }
    }

    // D2: 8.13 §12's corridor, asked again.
    std::printf("\n  8.13 §12's corridor: a character walking past N boxes, microseconds a move\n");
    std::printf("       N    every body    the grid   building the grid    candidates\n");
    double grid_10 = 0.0;
    double grid_10000 = 0.0;
    double brute_10000 = 0.0;
    for (int n : {10, 100, 1000, 10000})
    {
        scene s;
        s.add(make_fixed(vec3{0.0f, -0.5f, 0.0f}), box_shape(vec3{200.0f, 0.5f, 200.0f}));
        rng r(8133u);
        for (int i = 0; i < n; ++i)
        {
            float z = r.range(-60.0f, 60.0f);
            if (std::fabs(z) < 2.0f) { z += z < 0.0f ? -2.0f : 2.0f; }
            s.add(make_fixed(vec3{r.range(-60.0f, 60.0f), 0.25f, z}), box_shape(vec3{0.25f, 0.25f, 0.25f}));
        }
        s.index();
        const double build_us = best_ns(5, [&] { s.index(); }) * 1e-3;
        double us[2] = {0, 0};
        vec3 end[2];
        double cand = 0.0;
        for (int use = 0; use < 2; ++use)
        {
            character_world w;
            w.bodies = s.bodies;
            w.shapes = s.shapes;
            w.grid = use == 1 ? &s.grid : nullptr;
            walker start;
            start.ch.position = vec3{-20.0f, start.foot(), 0.0f};
            start.ch.grounded = true;
            const int frames = 300;
            us[use] = best_ns(3, [&] {
                walker walk = start;
                double c = 0.0;
                for (int i = 0; i < frames; ++i) { walk.frame(w, vec3{3.0f, 0.0f, 0.0f}); c += walk.last.candidates; }
                end[use] = walk.ch.position;
                cand = c / frames;
            }) * 1e-3 / frames;
        }
        std::printf("    %5d %12.2f %11.2f %19.1f %13.2f\n", n, us[0], us[1], build_us, cand);
        check(end[0] == end[1], "D2: the grid changes the bill and not the walk");
        if (n == 10) { grid_10 = us[1]; }
        if (n == 10000) { grid_10000 = us[1]; brute_10000 = us[0]; }
    }
    std::printf("    10,000 boxes: %.0fx less, and %.2fx the ten-box figure\n", brute_10000 / grid_10000, grid_10000 / grid_10);
    check(grid_10000 < 2.0 * grid_10 && brute_10000 > 50.0 * grid_10000, "D2: flat in N");

    // D3: a grid is a photograph.
    std::printf("\n  400 balls flying about, a ray at each one every step for two seconds; the grid built when?\n");
    std::printf("     speed   one step    before the step   ...with the slack    after the step   (balls the ray missed)\n");
    int missed_fast = 0;
    for (float speed : {1.0f, 10.0f, 60.0f})
    {
        rng r(99);
        scene s;
        for (int k = 0; k < 400; ++k)
        {
            rigid_body b = make_sphere(r.in_box(15.0f), 1.0f, 0.15f);
            b.state.velocity = r.direction() * speed;
            s.add(b, sphere_shape(0.15f));
        }
        int missed[3] = {0, 0, 0};
        int asked = 0;
        const float cell = 1.0f;
        for (int step = 0; step < 120; ++step)
        {
            s.index(cell);   // as it was before the step
            for (rigid_body& b : s.bodies)
            {
                b.state.position += b.state.velocity * k_h;
                for (float vec3::* axis : {&vec3::x, &vec3::y, &vec3::z})
                {
                    if (std::fabs(b.state.position.*axis) > 15.0f) { b.state.velocity.*axis = -std::copysign(std::fabs(b.state.velocity.*axis), b.state.position.*axis); }
                }
            }
            const vec3 eye = r.in_box(15.0f);
            const auto look = [&](const query_world& w, int which) {
                for (std::uint32_t k = 0; k < s.bodies.size(); k += 7)
                {
                    // Only this ball counts, so that a miss is a miss and not another ball in the way.
                    query_filter f;
                    f.data = &k;
                    f.accept = +[](const void* data, std::uint32_t body) { return body == *static_cast<const std::uint32_t*>(data); };
                    const vec3 to = s.bodies[k].state.position;
                    if (length(to - eye) < 1.0f) { continue; }
                    if (!raycast(w, ray_between(eye, to), f).hit()) { ++missed[which]; }
                    if (which == 0) { ++asked; }
                }
            };
            look(s.world(), 0);
            query_world slack = s.world();
            slack.grid_slack = speed * k_h;
            look(slack, 1);
            s.index(cell);
            look(s.world(), 2);
        }
        std::printf("    %4.0f m/s %7.3f m %11d %18d %17d      of %d\n", double(speed), double(speed * k_h), missed[0], missed[1],
                    missed[2], asked);
        check(missed[1] == 0 && missed[2] == 0, "D3: rebuilt, or widened by the travel, nothing is missed");
        if (speed == 60.0f) { missed_fast = missed[0]; }
    }
    check(missed_fast > 100, "D3: a grid from before the step loses bodies, silently");
}

// ---------------------------------------------------------------------------
// E — the tree
// ---------------------------------------------------------------------------

/// The nearest front face, by testing every triangle.
mesh_hit every_triangle(const soup& s, const ray& r)
{
    mesh_hit out;
    const triangle_ray p{r};
    float limit = 1.0f;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const triangle x = s.tri(i);
        const triangle_hit h = raycast(p, x, limit);
        if (!h.hit || !h.front || (out.hit() && h.t == limit)) { continue; }
        limit = h.t;
        out.t = h.t;
        out.triangle = std::uint32_t(i);
    }
    return out;
}

void section_e()
{
    rule("§7  THE TREE");
    const soup yard = load_courtyard();
    if (yard.v.empty()) { check(false, "E: the level loads"); return; }

    // E1: what came out of Blender.
    std::printf("  assets/courtyard.glb, as built\n");
    std::printf("                    triangles   dropped   vertices   positions   shared   ridges    open   tangled\n");
    mesh_report welded;
    mesh_report split;
    mesh_build_config no_weld;
    no_weld.weld = false;
    (void)build(yard, {}, &welded);
    (void)build(yard, no_weld, &split);
    for (const auto& [name, r] : {std::pair<const char*, const mesh_report&>{"welded", welded}, {"by index", split}})
    {
        std::printf("    %-12s %12d %9d %10d %11d %8d %8d %7d %9d\n", name, r.triangles, r.degenerate, r.vertices, r.positions,
                    r.shared_edges, r.ridges, r.open_edges, r.tangled_edges);
    }
    check(split.open_edges > 10 * welded.open_edges, "E1: by index, an exported mesh falls apart");

    // E2: does it find what testing everything finds?
    rng g(1966);
    const mesh_collider level = build(yard);
    {
        int wrong = 0;
        int hits = 0;
        const int n = 3000;
        for (int k = 0; k < n; ++k)
        {
            const vec3 from{g.range(-22, 22), g.range(0.5f, 8.0f), g.range(-22, 22)};
            const ray r{from, g.direction() * 40.0f};
            const mesh_hit a = level.raycast(r);
            const mesh_hit b = every_triangle(yard, r);
            hits += b.hit() ? 1 : 0;
            wrong += a.hit() != b.hit() || (a.hit() && (a.t != b.t || a.triangle != b.triangle)) ? 1 : 0;
        }
        std::printf("\n  %d rays into it, %d of which hit: %d answers differ from testing all %zu triangles\n", n, hits, wrong,
                    yard.size());
        check(wrong == 0, "E2: the tree finds what testing everything finds");
    }

    // E3: three structures, three meshes.
    struct subject
    {
        const char* name;
        soup s;
        float reach;
    };
    std::vector<subject> meshes;
    meshes.push_back({"even hills", sheet(-24, 24, -24, 24, 79, 79, [](float x, float z) { return std::sin(0.5f * x) + std::cos(0.4f * z); }), 24.0f});
    meshes.push_back({"the courtyard", yard, 22.0f});
    // 8.8 §9's teapot in its stadium: a 400 m floor of two triangles and a finely
    // tessellated ball on it. Then twelve of them, spread over 120 m of it.
    for (int pots : {1, 12})
    {
        soup s = sheet(-200, 200, -200, 200, 1, 1, [](float, float) { return 0.0f; });
        const soup pot = icosphere(pots == 1 ? 5 : 4, 0.5f);
        for (int p = 0; p < pots; ++p)
        {
            const vec3 at = pots == 1 ? vec3{0, 0.5f, 0} : vec3{g.range(-60, 60), 0.5f, g.range(-60, 60)};
            const auto first = std::uint32_t(s.v.size());
            for (const vec3& v : pot.v) { s.v.push_back(v + at); }
            for (const std::uint32_t i : pot.i) { s.i.push_back(first + i); }
        }
        meshes.push_back({pots == 1 ? "one teapot" : "twelve teapots", s, pots == 1 ? 3.0f : 60.0f});
    }
    std::printf("\n  rays 30 m long; ns per ray, and the tests behind them\n");
    std::printf("    mesh               triangles   structure        build ms    boxes  triangles   ns/ray   expected\n");
    double ns_of[4][3] = {};
    for (std::size_t m = 0; m < meshes.size(); ++m)
    {
        const soup& s = meshes[m].s;
        std::vector<ray> rays;
        for (int k = 0; k < 4000; ++k)
        {
            // From eye height, any which way but mostly level; for the last mesh, from
            // among the things on the tables, which is where shots are fired from.
            const bool low = m == 3;
            const vec3 at{g.range(-meshes[m].reach, meshes[m].reach), low ? g.range(0.2f, 0.9f) : g.range(1.0f, 5.0f),
                          g.range(-meshes[m].reach, meshes[m].reach)};
            vec3 d = g.direction();
            d.y *= low ? 0.02f : 0.4f;
            rays.push_back({at, normalised(d) * 30.0f});
        }
        std::vector<float> answer;
        for (int kind = 0; kind < 3; ++kind)
        {
            double build_ms = 0.0;
            double boxes = 0.0;
            double tris = 0.0;
            double ns = 0.0;
            double expected = 0.0;
            int wrong = 0;
            if (kind < 2)
            {
                mesh_build_config cfg;
                cfg.split = kind == 0 ? split_rule::surface_area : split_rule::median;
                mesh_report r;
                mesh_collider c;
                build_ms = best_ns(2, [&] { c = build(s, cfg, &r); }) * 1e-6;
                expected = r.expected_cost;
                for (std::size_t k = 0; k < rays.size(); ++k)
                {
                    mesh_query_stats st;
                    const mesh_hit h = c.raycast(rays[k], 1.0f, false, &st);
                    boxes += st.boxes;
                    tris += st.triangles;
                    if (kind == 0) { answer.push_back(h.t); }
                    else { wrong += h.t != answer[k] ? 1 : 0; }
                }
                ns = best_ns(5, [&] { float sum = 0; for (const ray& r2 : rays) { sum += c.raycast(r2).t; } g_sink = sum; }) / double(rays.size());
            }
            else
            {
                std::vector<proxy> proxies;
                std::vector<triangle> list;
                for (std::size_t i = 0; i < s.size(); ++i) { list.push_back(s.tri(i)); proxies.push_back({bounds_of(list.back()), std::uint32_t(i)}); }
                broadphase_config cfg;
                cfg.make_pairs = false;
                uniform_grid grid;
                build_ms = best_ns(3, [&] { grid.build(proxies, cfg); }) * 1e-6;
                const auto ask = [&](const ray& r2, grid_query_stats* st) {
                    const triangle_ray p{r2};
                    return grid.walk(r2, 1.0f, [&](std::uint32_t i, float limit) {
                        const triangle_hit h = raycast(p, list[i], limit);
                        return h.hit && h.front ? h.t : limit;
                    }, st);
                };
                for (std::size_t k = 0; k < rays.size(); ++k)
                {
                    grid_query_stats st;
                    wrong += ask(rays[k], &st) != answer[k] ? 1 : 0;
                    boxes += st.cells;
                    tris += st.candidates;
                }
                ns = best_ns(5, [&] { float sum = 0; for (const ray& r2 : rays) { sum += ask(r2, nullptr); } g_sink = sum; }) / double(rays.size());
            }
            const double n = double(rays.size());
            const char* names[3] = {"tree, area", "tree, median", "8.8's grid"};
            if (kind == 0) { std::printf("    %-18s %9zu", meshes[m].name, s.size()); }
            else { std::printf("    %-18s %9s", "", ""); }
            std::printf("   %-14s %10.2f %8.1f%c %9.1f %8.0f %10.1f\n", names[kind], build_ms, boxes / n, kind == 2 ? 'c' : ' ', tris / n, ns, expected);
            check(wrong == 0, "E3: all three give the same answers");
            ns_of[m][kind] = ns;
        }
    }
    std::printf("    c = cells walked, not boxes tested\n");
    check(ns_of[1][0] < ns_of[1][1], "E3: the area rule beats the median on the level");
    check(ns_of[1][2] > 1.1 * ns_of[1][0], "E3: and the tree beats the grid there, though not by much");
    check(ns_of[2][2] < 3.0 * ns_of[2][0], "E3: one teapot does not hurt the grid: the floor is oversized, the rest is small");
    check(ns_of[3][2] > 5.0 * ns_of[3][0], "E3: twelve do: one cell size cannot be right for a table and a street");

    // E4: the slack on the slab test.
    {
        const soup ball = icosphere(4, 10.0f);
        const auto strict = [](const slab_ray& r, const aabb& box, float& t) {
            float enter = 0.0f;
            float exit = 1.0f;
            const auto slab = [&](float o, float inv, float lo, float hi) {
                const float a = ((inv < 0.0f ? hi : lo) - o) * inv;
                const float b = ((inv < 0.0f ? lo : hi) - o) * inv;
                if (a > enter) { enter = a; }
                if (b < exit) { exit = b; }
            };
            slab(r.origin.x, r.inverse.x, box.min.x, box.max.x);
            slab(r.origin.y, r.inverse.y, box.min.y, box.max.y);
            slab(r.origin.z, r.inverse.z, box.min.z, box.max.z);
            t = enter;
            return enter <= exit;
        };
        int hits = 0;
        int denied = 0;
        int denied_slack = 0;
        for (int k = 0; k < 400000; ++k)
        {
            const triangle x = ball.tri(g.next() % ball.size());
            const vec3 at = k % 2 == 0 ? x.a : x.a + (x.b - x.a) * g.unit();
            const vec3 from = g.in_box(3.0f);
            const ray r{from, (at - from) * 2.0f};
            if (!raycast(triangle_ray{r}, x).hit) { continue; }
            ++hits;
            float t = 0.0f;
            const slab_ray sr{r};
            denied += strict(sr, bounds_of(x), t) ? 0 : 1;
            denied_slack += ray_hits_box(sr, bounds_of(x), 1.0f, t) ? 0 : 1;
        }
        std::printf("\n  %d rays that hit a triangle at its rim: the triangle's own box, tested to the last bit, says\n"
                    "    \"missed\" %d times; with the exit nudged by %.0e, %d\n", hits, denied, double(engine::k_slab_slack - 1.0f), denied_slack);
        check(denied > 0, "E4: a strict box test loses hits");
        check(denied_slack == 0, "E4: the slack keeps them");
    }
}

// ---------------------------------------------------------------------------
// F — a shape against a mesh
// ---------------------------------------------------------------------------

void section_f()
{
    rule("§8  A SHAPE AGAINST A MESH");
    const soup yard = load_courtyard();
    if (yard.v.empty()) { check(false, "F: the level loads"); return; }
    const mesh_collider level = build(yard);
    rng g(88);
    bool explained = true;

    std::printf("  a character's capsule swept through the courtyard, against casting at all %zu triangles\n", yard.size());
    std::printf("    length   sweeps    hits   differ     by up to    boxes   triangles cast    gjk    us/sweep   testing all\n");
    for (float len : {0.05f, 1.0f, 10.0f})
    {
        const int n = 250;
        int wrong = 0;
        int hits = 0;
        double boxes = 0.0;
        double tris = 0.0;
        double gjk = 0.0;
        std::vector<std::pair<capsule, vec3>> sweeps;
        while (int(sweeps.size()) < n)
        {
            capsule c;
            c.centre = {g.range(-15, 15), g.range(0.5f, 4.0f), g.range(-15, 15)};
            c.half_height = 0.6f;
            c.radius = 0.3f;
            sweeps.push_back({c, normalised(vec3{g.range(-1, 1), g.range(-0.6f, 0.2f), g.range(-1, 1)}) * len});
        }
        cast_config cc;
        cc.skin = 0.01f;
        double brute_us = 0.0;
        double by = 0.0;
        for (const auto& [c, d] : sweeps)
        {
            mesh_query_stats st;
            const convex mover = as_convex(c);
            const mesh_hit a = level.cast(mover, d, cc, 1.0f, &st);
            boxes += st.boxes;
            tris += st.triangles;
            gjk += st.gjk_iterations;

            const auto t0 = std::chrono::steady_clock::now();
            float best = 1.0f;
            bool any = false;
            std::uint32_t which = 0;
            for (std::size_t i = 0; i < level.size(); ++i)
            {
                const auto slot = static_cast<std::uint32_t>(i);
                if (dot(d, level.normal(slot)) >= 0.0f) { continue; }                          // the engine's two
                if (dot(c.centre - level.face(slot).a, level.normal(slot)) <= 0.0f) { continue; }   // one-sided rules
                const cast_result h = cast(mover, d, as_convex(level.face(slot)), cc);
                if (h.hit() && h.t <= best) { best = h.t; any = true; which = slot; }
            }
            brute_us += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
            hits += any ? 1 : 0;
            if (any != a.hit() || (any && best != a.t))
            {
                // Which of the two is wrong? Put the capsule where the exhaustive search
                // stopped it and measure the gap to the triangle it blamed.
                ++wrong;
                by = std::max(by, std::fabs(double(best) - a.t) * len);
                capsule at = c;
                at.centre += d * best;
                const float gap = gjk_distance(as_convex(at), as_convex(level.face(which))).distance;
                if (!(gap > cc.skin && best <= a.t)) { explained = false; }
            }
        }
        const double us = best_ns(5, [&] {
            float sum = 0.0f;
            for (const auto& [c, d] : sweeps) { sum += level.cast(as_convex(c), d, cc).t; }
            g_sink = sum;
        }) * 1e-3 / n;
        std::printf("    %5.2f m %8d %7d %8d %9.2f mm %8.1f %16.2f %6.1f %11.2f %13.0f\n", double(len), n, hits, wrong, by * 1e3, boxes / n, tris / n,
                    gjk / n, us, brute_us / n);
        check(wrong * 10 < n && by < 1e-3, "F1: the tree finds what casting at everything finds, to a millimetre");
    }
    std::printf("    where they differ, casting at everything stopped EARLY, clear of the skin: %s\n", explained ? "every time" : "NOT EVERY TIME");
    check(explained, "F1: ...and the tree is the one that is right");

    // F2: one-sided. A slab of floor, a crate sunk most of the way through it.
    {
        const soup floor = sheet(-5, 5, -5, 5, 1, 1, [](float, float) { return 0.0f; });
        const mesh_collider f = build(floor);
        std::printf("\n  a 1 m crate over one 10 m triangle, its centre at height y: the way out, and how far\n");
        std::printf("        y     convex pair (8.6)       one-sided\n");
        bool flips = false;
        bool holds = true;
        for (float y : {0.45f, 0.10f, 0.01f, -0.01f, -0.10f})
        {
            const shape s = cube_shape(1.0f);
            const placed_shape p = place(s, vec3{-1.0f, y, 1.0f}, quat{});
            separation raw{};
            separation ours{};
            f.for_each_in(bounds_of(p.b), [&](std::uint32_t slot) {
                if (dot(f.face(slot).centre() - vec3{-1.0f, 0.0f, 1.0f}, vec3{-1, 0, 1}) < 0.0f) { return; }
                raw = collide(p.view(), as_convex(f.face(slot)));
                ours = f.contact(p.view(), slot);
            });
            std::printf("    %+5.2f     %s %.2f m           %s %.2f m\n", double(y), raw.axis.y < 0 ? "up  " : "down", double(raw.depth),
                        ours.hit() ? "up  " : "none", double(std::max(ours.depth, 0.0f)));
            if (y < 0.0f && raw.axis.y > 0.0f) { flips = true; }
            if (y > 0.0f && !(ours.hit() && ours.axis.y < 0.0f && std::fabs(ours.depth - (0.5f - y)) < 1e-4f)) { holds = false; }
        }
        check(flips, "F2: the convex answer turns over at the plane");
        check(holds, "F2: in front, the one-sided answer is the face's");
    }
}

// ---------------------------------------------------------------------------
// G — the edge that is not there
// ---------------------------------------------------------------------------

enum class seam_rule { trusting, flags, wedge };

/// One triangle's contact under each rule. `trusting` believes the narrow phase.
/// `flags` is the usual half-measure: an edge is on or off by its dihedral angle, five
/// degrees, and an edge that is on is believed.
separation contact_by(const mesh_collider& m, std::uint32_t slot, const convex& body, seam_rule how)
{
    if (how == seam_rule::wedge) { return m.contact(body, slot); }
    separation s;
    s.depth = -1.0f;
    const vec3 n = m.normal(slot);
    if (dot(body.origin - m.face(slot).a, n) <= 0.0f) { return s; }
    const convex tri = as_convex(m.face(slot));
    s = collide(body, tri);
    if (!s.hit() || how == seam_rule::trusting) { return s; }
    const vec3 clamped = m.clamp_normal(slot, -s.axis);
    if (clamped == -s.axis) { return s; }
    // It was changed, so it was on a shared edge. Flags only look at whether that edge
    // is sharp, which is whether some neighbour across a ridge is more than 5° away.
    for (int e = 0; e < 3; ++e)
    {
        const std::uint32_t o = m.neighbour(slot, e);
        if (o != k_no_triangle && dot(m.normal(o), n) < 0.99619f) { return s; }
    }
    s.axis = -n;
    s.depth = depth_along(body, tri, s.axis);
    return s;
}

struct slide_result
{
    float speed = 0.0f;       ///< Horizontal, at the end.
    float slowest = 1e9f;
    float hop = 0.0f;         ///< Highest it rose above where it started, over the ground.
    int contacts = 0;
    int sideways = 0;         ///< Contact normals more than 25° off the surface under the crate.
};

/// A frictionless crate pushed off across a mesh, on 8.10's solver.
slide_result slide(const mesh_collider& m, seam_rule how, vec3 velocity, float (*height)(float, float), int steps,
                   const shape& s, vec3 from)
{
    std::vector<rigid_body> bodies;
    bodies.push_back(make_fixed(vec3{}));
    rigid_body crate = make_dynamic(from, 20.0f);
    (void)set_inertia(crate, inertia_of(s, 20.0f));
    crate.state.velocity = velocity;
    crate.allow_sleep = false;
    bodies.push_back(crate);

    constraint_solver solver;
    manifold_cache cache;
    solver_config cfg;
    cfg.friction = friction_model::none;
    sleep_config awake;
    awake.enabled = false;
    slide_result out;
    for (int step = 0; step < steps; ++step)
    {
        rigid_body& b = bodies[1];
        b.state.velocity.y -= 9.81f * k_h;
        std::vector<mesh_contact> contacts;
        const placed_shape p = place(s, b.state.position, b.orientation);
        const convex body = p.view();
        cache.begin_frame();
        m.for_each_in(bounds_of(body), [&](std::uint32_t slot) {
            const separation c = contact_by(m, slot, body, how);
            if (!c.hit()) { return; }
            mesh_contact mc;
            mc.manifold = build_manifold(body, as_convex(m.face(slot)), c.axis, c.depth);
            mc.triangle = m.source(slot);
            if (mc.manifold.count == 0) { return; }
            ++out.contacts;
            if (-c.axis.y < 0.9f) { ++out.sideways; }
            contacts.push_back(mc);
        });
        for (mesh_contact& c : contacts)
        {
            if (const contact_manifold* old = cache.find(mesh_pair_key(1, 0, c.triangle))) { (void)carry_impulses(c.manifold, *old); }
        }
        solver.begin(bodies);
        for (mesh_contact& c : contacts) { solver.add(1, 0, c.manifold, contact_material{0.0f, 0.0f}); }
        (void)solver.solve(k_h, cfg, awake);
        for (mesh_contact& c : contacts) { cache.store(mesh_pair_key(1, 0, c.triangle), c.manifold); }
        cache.end_frame();
        b.state.position += b.state.velocity * k_h;
        b.orientation = advance_orientation(b.orientation, b.angular_velocity, k_h, spin_rule::linearised);

        const float v = length(vec3{b.state.velocity.x, 0.0f, b.state.velocity.z});
        out.slowest = std::min(out.slowest, v);
        out.speed = v;
        out.hop = std::max(out.hop, b.state.position.y - from.y - height(b.state.position.x, b.state.position.z) + height(from.x, from.z));
    }
    return out;
}

float flat(float, float) { return 0.0f; }
float rolling(float x, float) { return 0.25f * std::sin(0.8f * x); }

/// The same triangles with no vertex shared, as an exporter writes a faceted mesh.
soup unshared(const soup& s)
{
    soup o;
    for (const std::uint32_t i : s.i) { o.i.push_back(std::uint32_t(o.v.size())); o.v.push_back(s.v[i]); }
    return o;
}

void section_g()
{
    rule("§9  THE EDGE THAT IS NOT THERE");

    // G1: flat ground, 1 m squares, a frictionless crate at 3 m/s for four seconds.
    const soup ground = sheet(-3, 15, -4, 6, 18, 10, flat);
    const mesh_collider good = build(ground);
    const soup loose = unshared(ground);
    mesh_build_config by_index;
    by_index.weld = false;
    const mesh_collider unwelded = build(loose, by_index);
    const mesh_collider rewelded = build(loose);

    // Settled 4.5 mm into the floor, inside 8.10's slop, where the solver leaves it. Forty
    // of them, starting a little apart, because whether a seam is met early enough in a
    // step to look like a plate is a matter of phase.
    const shape crate = cube_shape(1.0f);
    const vec3 v{2.0f, 0.0f, 0.3f};
    std::printf("  forty frictionless 1 m crates pushed at %.3f m/s across flat ground made of 1 m squares, 3 s each\n", double(length(v)));
    std::printf("                                   lost speed    worst end    mean end   sideways normals     rose\n");
    struct row { const char* name; const mesh_collider* m; seam_rule how; };
    struct tally { int lost = 0; float worst = 1e9f; double mean = 0.0; int sideways = 0; int contacts = 0; float rose = 0.0f; };
    const auto forty = [&](const row& w, const shape& s, float half, vec3 speed, float (*height)(float, float), int steps) {
        tally out;
        for (int k = 0; k < 40; ++k)
        {
            const float x = -1.45f + 0.0247f * float(k);
            const vec3 from{x, height(x, 0.0f) + half - 0.0045f, 0.17f + 0.0113f * float(k)};
            const slide_result g = slide(*w.m, w.how, speed, height, steps, s, from);
            const float start = length(speed);
            out.lost += g.speed < 0.98f * start ? 1 : 0;
            out.worst = std::min(out.worst, g.speed);
            out.mean += g.speed / 40.0;
            out.sideways += g.sideways;
            out.contacts += g.contacts;
            out.rose = std::max(out.rose, g.hop);
        }
        return out;
    };
    const row rows[4] = {{"narrow phase believed", &good, seam_rule::trusting},
                         {"clamped, vertices split", &unwelded, seam_rule::wedge},
                         {"clamped, split then welded", &rewelded, seam_rule::wedge},
                         {"clamped", &good, seam_rule::wedge}};
    tally got[4];
    for (int k = 0; k < 4; ++k)
    {
        got[k] = forty(rows[k], crate, 0.5f, v, flat, 180);
        std::printf("    %-28s %7d of 40 %8.3f m/s %7.3f m/s %7d of %-7d %6.3f m\n", rows[k].name, got[k].lost, double(got[k].worst),
                    got[k].mean, got[k].sideways, got[k].contacts, double(got[k].rose));
    }
    check(got[0].lost >= 10, "G1: believed, the seams stop crates");
    check(got[0].sideways > 0 && got[3].sideways == 0, "G1: with normals no flat floor can have");
    check(got[3].lost == 0 && got[3].worst > 0.9999f * length(v), "G1: clamped, every one keeps its speed");
    check(got[1].lost >= 10, "G1: a mesh nobody welded has only edges");
    check(got[2].worst == got[3].worst, "G1: the weld puts it right");

    // G2: ground that rolls, where some of the edges are real.
    const mesh_collider hills = build(sheet(-3, 21, -4, 6, 24, 10, rolling));
    float sharpest = 0.0f;
    for (std::uint32_t slot = 0; slot < hills.size(); ++slot)
    {
        for (int e = 0; e < 3; ++e)
        {
            const std::uint32_t o = hills.neighbour(slot, e);
            if (o != k_no_triangle) { sharpest = std::max(sharpest, std::acos(std::min(1.0f, dot(hills.normal(slot), hills.normal(o))))); }
        }
    }
    std::printf("\n  the same at 4 m/s over ground that rolls 25 cm up and down, no edge sharper than %.1f degrees\n", double(sharpest * 57.29578f));
    tally roll[3];
    const char* names[3] = {"narrow phase believed", "edges on or off at 5 deg", "the wedge"};
    for (int k = 0; k < 3; ++k)
    {
        roll[k] = forty({names[k], &hills, seam_rule(k)}, crate, 0.62f, vec3{4.0f, 0.0f, 0.2f}, rolling, 240);
        std::printf("    %-28s   worst %6.3f m/s   mean %6.3f m/s   sideways normals %5d of %d\n", names[k], double(roll[k].worst),
                    roll[k].mean, roll[k].sideways, roll[k].contacts);
    }
    check(roll[2].sideways == 0 && roll[1].sideways > 0, "G2: a gentle ridge is a real edge and still a trap");
    check(roll[2].mean > roll[1].mean, "G2: and it costs speed");

    // G3: a ball, whose round side meets a seam early.
    {
        const shape ball = sphere_shape(0.5f);
        const tally x = forty(rows[0], ball, 0.5f, v, flat, 180);
        const tally y = forty(rows[3], ball, 0.5f, v, flat, 180);
        std::printf("\n  forty balls on the flat ground: believed, %d lose speed (worst %.4f m/s, up to %.4f m of hop);\n"
                    "    clamped, %d (worst %.4f, %.4f)\n", x.lost, double(x.worst), double(x.rose), y.lost, double(y.worst), double(y.rose));
        check(y.lost == 0 && y.worst > 0.9999f * length(v), "G3: a ball keeps its speed too");
    }
}

// ---------------------------------------------------------------------------
// H — what a sheet cannot do
// ---------------------------------------------------------------------------

void section_h()
{
    rule("§10  WHAT A SHEET CANNOT DO");
    const mesh_collider m = build(sheet(-5, 5, -5, 5, 4, 4, flat));
    const float r = 0.25f;
    std::printf("  a ball of radius %.2f m thrown down at a sheet, 400 phases of the step each\n", double(r));
    std::printf("       speed    travel/step    through    1 - r/(v h)    cast first\n");
    double worst = 0.0;
    int through_cast = 0;
    for (float speed : {10.0f, 15.0f, 20.0f, 30.0f, 60.0f, 120.0f})
    {
        int through = 0;
        const int n = 400;
        for (int k = 0; k < n; ++k)
        {
            const float step = speed * k_h;
            float y = 2.0f * step + r + step * (float(k) + 0.5f) / float(n);
            bool caught = false;
            for (int i = 0; i < 8 && !caught; ++i)
            {
                y -= step;
                const engine::sphere s{vec3{0.3f, y, 0.4f}, r};
                std::vector<mesh_contact> out;
                caught = collide_mesh(as_convex(s), m, out) > 0;
            }
            through += caught ? 0 : 1;

            const engine::sphere s{vec3{0.3f, 2.0f * step + r + 0.1f, 0.4f}, r};
            cast_config cc;
            cc.skin = 0.01f;
            through_cast += m.cast(as_convex(s), vec3{0.0f, -4.0f * step, 0.0f}, cc).hit() ? 0 : 1;
        }
        const double p = double(through) / n;
        const double want = std::max(0.0, 1.0 - double(r) / (speed * k_h));
        worst = std::max(worst, std::fabs(p - want));
        std::printf("    %5.0f m/s %10.3f m %10.1f %% %12.1f %% %10s\n", double(speed), double(speed * k_h), 100.0 * p, 100.0 * want,
                    through_cast == 0 ? "0 %" : "LOST");
    }
    check(worst < 0.01, "H1: the odds of missing a sheet are the closed form");
    check(through_cast == 0, "H1: a cast misses nothing");
}

// ---------------------------------------------------------------------------
// I — the level, and the bill
// ---------------------------------------------------------------------------

/// The twelve triangles of a placed box, wound outward.
void add_box(soup& s, const obb& b)
{
    vec3 c[8];
    b.corners(c);
    const auto base = std::uint32_t(s.v.size());
    for (const vec3& p : c) { s.v.push_back(p); }
    // Corner k has x from bit 0, y from bit 1, z from bit 2.
    for (std::uint32_t i : {0u, 4u, 6u, 0u, 6u, 2u, 1u, 3u, 7u, 1u, 7u, 5u, 0u, 1u, 5u, 0u, 5u, 4u,
                            2u, 6u, 7u, 2u, 7u, 3u, 0u, 2u, 3u, 0u, 3u, 1u, 4u, 5u, 7u, 4u, 7u, 6u})
    {
        s.i.push_back(base + i);
    }
}

void section_i()
{
    rule("§11  THE LEVEL, AND THE BILL");

    // I1: one course, built twice: 8.13's boxes, and the triangles of the same boxes.
    {
        scene s;
        const auto block = [&](vec3 at, vec3 half, quat q = quat{}) {
            rigid_body b = make_fixed(at);
            b.orientation = q;
            s.add(b, box_shape(half));
        };
        const auto slab = [&](float x0, float x1, float top) {
            block(vec3{0.5f * (x0 + x1), 0.5f * (top - 1.0f), 0.0f}, vec3{0.5f * (x1 - x0), 0.5f * (top + 1.0f), 1.5f});
        };
        block(vec3{0, -0.5f, 0}, vec3{40, 0.5f, 10});
        slab(1.5f, 3.0f, 0.08f);
        for (int k = 1; k <= 5; ++k) { slab(4.0f + 0.3f * float(k - 1), 9.0f, 0.18f * float(k)); }
        slab(9.0f, 11.0f, 0.6f);
        const float a = 0.5235988f;
        const float run = 0.6f / std::tan(a);
        const quat q = engine::quat_z(-a);
        block(vec3{11.0f + 0.5f * run, 0.3f, 0} - rotate(q, vec3{0, 0.4f, 0}), vec3{0.5f * run / std::cos(a), 0.4f, 1.5f}, q);
        block(vec3{18.0f, 1.0f, 0}, vec3{0.1f, 1.0f, 6.0f}, engine::quat_y(0.5f));

        soup triangles;
        for (std::size_t i = 0; i < s.bodies.size(); ++i)
        {
            add_box(triangles, world_obb(s.shapes[i], s.bodies[i].state.position, s.bodies[i].orientation));
        }
        const mesh_collider mesh = build(triangles);
        const std::vector<rigid_body> stand_in{make_fixed(vec3{})};
        const std::vector<shape> none{no_shape()};
        const std::vector<static_mesh> meshes{{&mesh, 0}};

        character_world boxes;
        boxes.bodies = s.bodies;
        boxes.shapes = s.shapes;
        character_world tris;
        tris.bodies = stand_in;
        tris.shapes = none;
        tris.meshes = meshes;

        walker on_boxes;
        on_boxes.ch.position = vec3{-2.0f, on_boxes.foot(), 0.0f};
        on_boxes.ch.grounded = true;
        walker on_tris = on_boxes;
        double apart = 0.0;
        double apart_y = 0.0;
        int grounded_differs = 0;
        int steps_b = 0;
        int steps_t = 0;
        double us_b = 0.0;
        double us_t = 0.0;
        double casts_b = 0.0;
        double casts_t = 0.0;
        const int frames = 480;
        for (int i = 0; i < frames; ++i)
        {
            const vec3 wish{3.0f, 0.0f, 0.0f};
            const auto t0 = std::chrono::steady_clock::now();
            on_boxes.frame(boxes, wish);
            const auto t1 = std::chrono::steady_clock::now();
            on_tris.frame(tris, wish);
            const auto t2 = std::chrono::steady_clock::now();
            us_b += std::chrono::duration<double, std::micro>(t1 - t0).count();
            us_t += std::chrono::duration<double, std::micro>(t2 - t1).count();
            casts_b += on_boxes.last.casts;
            casts_t += on_tris.last.casts;
            const vec3 d = on_boxes.ch.position - on_tris.ch.position;
            apart = std::max(apart, double(length(d)));
            apart_y = std::max(apart_y, double(std::fabs(d.y)));
            grounded_differs += on_boxes.ch.grounded != on_tris.ch.grounded ? 1 : 0;
            steps_b += on_boxes.last.stepped ? 1 : 0;
            steps_t += on_tris.last.stepped ? 1 : 0;
        }
        std::printf("  8.13's course — curb, stairs, drop, ramp, an oblique wall — as %zu boxes and as %zu triangles, 8 s\n",
                    s.bodies.size(), triangles.size());
        std::printf("    never more than %.2f mm apart (%.2f mm in height); grounded differs on %d frames of %d;\n"
                    "    step-ups %d and %d; it ends at (%.3f, %.3f, %.3f) and (%.3f, %.3f, %.3f)\n",
                    apart * 1e3, apart_y * 1e3, grounded_differs, frames, steps_b, steps_t, double(on_boxes.ch.position.x),
                    double(on_boxes.ch.position.y), double(on_boxes.ch.position.z), double(on_tris.ch.position.x),
                    double(on_tris.ch.position.y), double(on_tris.ch.position.z));
        std::printf("    a move costs %.1f us on the boxes (%.1f casts) and %.1f us on the triangles (%.1f casts)\n", us_b / frames,
                    casts_b / frames, us_t / frames, casts_t / frames);
        check(apart < 0.02, "I1: the character cannot tell a box from its triangles");
        check(steps_b == steps_t, "I1: ...and climbs the same stairs");
    }

    // I2: let loose in the courtyard.
    const soup yard = load_courtyard();
    if (yard.v.empty()) { check(false, "I: the level loads"); return; }
    const mesh_collider level = build(yard);
    const std::vector<rigid_body> stand_in{make_fixed(vec3{})};
    const std::vector<shape> none{no_shape()};
    const std::vector<static_mesh> meshes{{&level, 0}};
    character_world w;
    w.bodies = stand_in;
    w.shapes = none;
    w.meshes = meshes;
    {
        rng g(12);
        int lost = 0;
        int steps = 0;
        int snaps = 0;
        int recovered = 0;
        int grounded = 0;
        int frames = 0;
        float highest = -1e9f;
        double us = 0.0;
        double worst_us = 0.0;
        vec3 worst_at{};
        int worst_casts = 0;
        double casts = 0.0;
        const int walkers = 48;
        for (int k = 0; k < walkers; ++k)
        {
            walker c;
            c.ch.position = vec3{g.range(-15, 15), 6.0f, g.range(-15, 15)};
            float heading = g.range(0.0f, 6.28f);
            for (int i = 0; i < 1200; ++i)
            {
                if (i % 45 == 0) { heading += g.range(-1.2f, 1.2f); }
                // Turn back before the edge of the world: it is a sheet, and it has one.
                const vec3 p = c.ch.position;
                if (std::max(std::fabs(p.x), std::fabs(p.z)) > 20.0f) { heading = std::atan2(-p.z, -p.x); }
                const auto t0 = std::chrono::steady_clock::now();
                c.frame(w, vec3{std::cos(heading), 0.0f, std::sin(heading)} * 4.0f);
                const double one = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
                us += one;
                if (one > worst_us) { worst_us = one; worst_at = c.ch.position; worst_casts = c.last.casts; }
                casts += c.last.casts;
                steps += c.last.stepped ? 1 : 0;
                snaps += c.last.snapped ? 1 : 0;
                recovered += c.last.recovered;
                grounded += c.ch.grounded ? 1 : 0;
                if (c.ch.grounded) { highest = std::max(highest, c.ch.position.y - c.foot()); }
                ++frames;
                if (c.ch.position.y < -4.0f) { ++lost; break; }
            }
        }
        std::printf("\n  %d characters wandering the courtyard at 4 m/s for 20 s each: %d fell out of the world\n", walkers, lost);
        std::printf("    on the ground %.1f %% of the time; %d step-ups, %d snaps, %d recoveries; highest foothold %.2f m\n",
                    100.0 * grounded / frames, steps, snaps, recovered, double(highest));
        std::printf("    %.1f us a move on average, %.1f casts; the worst single move %.0f us and %d casts,\n"
                    "      at (%.1f, %.1f, %.1f)\n", us / frames, casts / frames, worst_us, worst_casts, double(worst_at.x), double(worst_at.y),
                    double(worst_at.z));
        check(lost == 0, "I2: nobody falls through the floor");
        check(steps > 20 && highest > 2.0f, "I2: and they got up onto things");
    }

    // I3: the bill, with a crowd of crates in the way.
    {
        scene s;
        s.add(make_fixed(vec3{}), no_shape());
        rng g(31);
        for (int k = 0; k < 400; ++k)
        {
            rigid_body b = make_fixed(vec3{g.range(-20, 20), g.range(0.3f, 4.0f), g.range(-20, 20)});
            b.orientation = g.rotation();
            s.add(b, k % 2 == 0 ? cube_shape(0.6f) : sphere_shape(0.3f));
        }
        s.index(1.0f);
        const std::vector<static_mesh> here{{&level, 0}};
        query_world q = s.world();
        q.meshes = here;

        std::vector<ray> rays;
        for (int k = 0; k < 4000; ++k)
        {
            const vec3 from{g.range(-18, 18), g.range(1.0f, 4.0f), g.range(-18, 18)};
            vec3 d = g.direction();
            d.y *= 0.4f;
            rays.push_back({from, normalised(d) * 30.0f});
        }
        const double n = double(rays.size());
        const double both = best_ns(5, [&] { float x = 0; for (const ray& r : rays) { x += raycast(q, r).t; } g_sink = x; }) / n;
        query_filter no_mesh;
        no_mesh.meshes = false;
        const double bodies_only = best_ns(5, [&] { float x = 0; for (const ray& r : rays) { x += raycast(q, r, no_mesh).t; } g_sink = x; }) / n;
        const double mesh_only = best_ns(5, [&] { float x = 0; for (const ray& r : rays) { x += level.raycast(r).t; } g_sink = x; }) / n;
        // The other order: bodies over the whole ray, then the mesh up to their hit.
        const double bodies_first = best_ns(5, [&] {
            float x = 0;
            for (const ray& r : rays) { const query_hit h = raycast(q, r, no_mesh); x += level.raycast(r, h.t).t; }
            g_sink = x;
        }) / n;
        const double sight = best_ns(5, [&] { int c = 0; for (const ray& r : rays) { c += visible(q, r.origin, r.at(1.0f)) ? 1 : 0; } g_sink = float(c); }) / n;

        std::vector<std::uint32_t> found;
        const double blast = best_ns(5, [&] {
            int c = 0;
            for (int k = 0; k < 400; ++k) { const engine::sphere b{rays[std::size_t(k)].origin, 2.0f}; c += overlap(q, as_convex(b), found); }
            g_sink = float(c);
        }) / 400.0;
        double in_blast = 0.0;
        for (int k = 0; k < 400; ++k) { const engine::sphere b{rays[std::size_t(k)].origin, 2.0f}; in_blast += overlap(q, as_convex(b), found); }
        cast_config cc;
        cc.skin = 0.01f;
        const double boom = best_ns(5, [&] {
            float x = 0;
            for (int k = 0; k < 400; ++k)
            {
                const engine::sphere b{rays[std::size_t(k)].origin, 0.2f};
                x += shapecast(q, as_convex(b), rays[std::size_t(k)].displacement * (4.0f / 30.0f), cc).t;
            }
            g_sink = x;
        }) / 400.0;

        std::printf("\n  in the courtyard, with 400 crates and balls; microseconds\n");
        std::printf("    a ray, 30 m                          %7.2f     (the mesh alone %.2f, the bodies alone %.2f)\n", both * 1e-3, mesh_only * 1e-3, bodies_only * 1e-3);
        std::printf("    the same, bodies before the mesh     %7.2f\n", bodies_first * 1e-3);
        std::printf("    line of sight, 30 m                  %7.2f\n", sight * 1e-3);
        std::printf("    a camera boom: a 0.2 m ball, 4 m     %7.2f\n", boom * 1e-3);
        std::printf("    a blast: what is within 2 m          %7.2f     (%.1f things)\n", blast * 1e-3, in_blast / 400.0);
        std::printf("    one per cent of a 60 Hz frame is 167 us: %.0f rays\n", 166.7e3 / both);
        check(both < 5000.0, "I3: a ray through the world is microseconds");
        check(both < bodies_first, "I3: the level first");
    }
}

} // namespace

int main(int argc, char** argv)
{
    std::string only;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strncmp(argv[i], "--only=", 7) == 0) { only = argv[i] + 7; }
    }
    const auto wants = [&](char c) { return only.empty() || only.find(c) != std::string::npos; };

    const auto t0 = std::chrono::steady_clock::now();
    std::printf("verify_814 — scene queries and a static mesh collider\n");
    if (wants('a')) { section_a(); }
    if (wants('b')) { section_b(); }
    if (wants('c')) { section_c(); }
    if (wants('d')) { section_d(); }
    if (wants('e')) { section_e(); }
    if (wants('f')) { section_f(); }
    if (wants('g')) { section_g(); }
    if (wants('h')) { section_h(); }
    if (wants('i')) { section_i(); }

    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("\n%s: %d checks, %d failures  (%.2f s)\n", g_failures == 0 ? "PASS" : "FAIL", g_checks, g_failures, s);
    return g_failures == 0 ? 0 : 1;
}
