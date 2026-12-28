// engine/src/phys/raycast.cpp — a line against each of the shapes.
//
// Lesson 8.14. Read `raycast.hpp` first.

#include <engine/phys/raycast.hpp>

#include <cmath>     // std::sqrt, std::fabs
#include <limits>
#include <utility>   // std::swap

namespace engine::phys
{
namespace
{

[[nodiscard]] constexpr float component(vec3 v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

/// Where `m + t·d` first enters the ball `|p| <= radius`, in however many
/// dimensions `m` and `d` really live. The sphere uses it in three; the capsule's
/// side uses it in the two that are left when its axis is taken out.
enum class entry { misses, enters, inside };
[[nodiscard]] entry enter_ball(vec3 m, vec3 d, float radius, float& t)
{
    const float c = length_squared(m) - radius * radius;
    if (c <= 0.0f) { return entry::inside; }

    const float a = length_squared(d);
    const float b = -dot(m, d);              // positive when the ray is approaching
    if (b <= 0.0f || a <= 0.0f) { return entry::misses; }

    // The closest approach: walk `b/a` along the ray, and what is left is the
    // perpendicular from the centre to the line. Its length is compared with the
    // radius — two lengths the size of the ball — where the textbook compares two
    // products the size of the distance squared.
    const vec3 closest = m + d * (b / a);
    const float h2 = radius * radius - length_squared(closest);
    if (h2 < 0.0f) { return entry::misses; }

    // The entry is half a chord before the closest approach. Written as `c / q`
    // rather than `(b − root) / a`, because `b` and `root` are nearly equal when
    // the sphere is close and subtracting them would throw the answer away; both
    // roots multiply to `c / a`, so one of them can be had from the other.
    t = c / (b + std::sqrt(a * h2));
    return entry::enters;
}

[[nodiscard]] ray_hit report(entry e, float t, vec3 normal)
{
    ray_hit out;
    if (e == entry::inside) { out.status = cast_status::started_inside; out.t = 0.0f; }
    if (e == entry::enters && t <= 1.0f) { out = {cast_status::hit, t, normal}; }
    return out;
}

} // namespace

ray_hit raycast(const ray& r, const engine::sphere& s)
{
    const vec3 m = r.origin - s.centre;
    float t = 1.0f;
    const entry e = enter_ball(m, r.displacement, s.radius, t);
    return report(e, t, normalised(m + r.displacement * t));
}

ray_hit raycast(const ray& r, const obb& box)
{
    // Into the box's axes, where it is axis-aligned and centred on the origin.
    const vec3 o = transpose(box.axes) * (r.origin - box.centre);
    const vec3 d = transpose(box.axes) * r.displacement;

    float enter = 0.0f;
    float exit = 1.0f;
    int axis = -1;
    for (int i = 0; i < 3; ++i)
    {
        const float oi = component(o, i);
        const float di = component(d, i);
        const float h = box.half(i);
        if (di == 0.0f)
        {
            // Parallel to this pair of faces: between them forever, or never.
            if (std::fabs(oi) > h) { return {}; }
            continue;
        }
        const float t_near = (-std::copysign(h, di) - oi) / di;
        const float t_far = (std::copysign(h, di) - oi) / di;
        if (t_near > enter) { enter = t_near; axis = i; }
        if (t_far < exit) { exit = t_far; }
    }
    if (enter > exit) { return {}; }

    // Never entered through a face: it was already between all three pairs. That
    // is "inside" — unless it is on a face and leaving, which `exit` catches.
    if (axis < 0) { return {cast_status::started_inside, 0.0f, vec3{}}; }
    return {cast_status::hit, enter, box.axis(axis) * -std::copysign(1.0f, component(d, axis))};
}

ray_hit raycast(const ray& r, const capsule& c)
{
    const vec3 m = r.origin - c.centre;

    // Split everything into a part along the axis and a part across it. Across,
    // the side of the capsule is a circle; along, it is an interval.
    const float along_m = dot(m, c.axis);
    const float along_d = dot(r.displacement, c.axis);
    const vec3 across_m = m - c.axis * along_m;
    const vec3 across_d = r.displacement - c.axis * along_d;

    float t = 1.0f;
    const entry side = enter_ball(across_m, across_d, c.radius, t);
    if (side == entry::inside && std::fabs(along_m) <= c.half_height)
    {
        return {cast_status::started_inside, 0.0f, vec3{}};
    }
    if (side == entry::enters && std::fabs(along_m + along_d * t) <= c.half_height)
    {
        return report(side, t, normalised(across_m + across_d * t));
    }

    // Not through the side, so through an end or not at all.
    const ray_hit top = raycast(r, engine::sphere{c.end(1), c.radius});
    const ray_hit bottom = raycast(r, engine::sphere{c.end(-1), c.radius});
    if (top.status == cast_status::started_inside) { return top; }
    if (bottom.status == cast_status::started_inside) { return bottom; }
    if (!top.hit()) { return bottom; }
    if (!bottom.hit()) { return top; }
    return top.t <= bottom.t ? top : bottom;
}

ray_hit raycast(const ray& r, const placed_shape& s)
{
    switch (s.kind)
    {
    case shape_kind::sphere:  return raycast(r, s.s);
    case shape_kind::box:     return raycast(r, s.b);
    case shape_kind::capsule: return raycast(r, s.c);
    }
    return {};
}

ray_hit raycast(const ray& r, const convex& c)
{
    cast_config cfg;
    cfg.skin = 1e-3f;
    const engine::sphere point{r.origin, 0.0f};
    const cast_result hit = cast(as_convex(point), r.displacement, c, cfg);
    if (!hit.hit()) { return {hit.status, hit.t, vec3{}}; }

    // The last millimetre. The cast has named a point on the surface and the normal
    // there, which is a plane, and a ray meets a plane at one division. Not from
    // `hit.distance`: that is GJK's certified LOWER bound, right for stepping towards
    // a surface and millimetres loose as a measurement of how far off it is (8.13 §6).
    const vec3 at = r.at(hit.t);
    const float approach = -dot(r.displacement, hit.surface_normal);
    const float t = hit.t + dot(at - hit.point, hit.surface_normal) / approach;
    if (t > 1.0f) { return {}; }
    return {cast_status::hit, t, hit.surface_normal};
}

// ---------------------------------------------------------------------------
// The triangle
// ---------------------------------------------------------------------------

triangle_ray::triangle_ray(const ray& r) : origin(r.origin)
{
    const vec3 d = r.displacement;
    const vec3 size{std::fabs(d.x), std::fabs(d.y), std::fabs(d.z)};
    kz = size.x > size.y ? (size.x > size.z ? 0 : 2) : (size.y > size.z ? 1 : 2);
    kx = (kz + 1) % 3;
    ky = (kx + 1) % 3;
    // Looking down a negative axis mirrors the picture, and a mirror reverses
    // every winding. Swapping x and y mirrors it back.
    if (component(d, kz) < 0.0f) { std::swap(kx, ky); }

    // A ray of no length points nowhere and meets nothing. Not-a-number says so to
    // every triangle at once: the range test below fails for it.
    const float depth = component(d, kz);
    if (depth == 0.0f) { sz = std::numeric_limits<float>::quiet_NaN(); return; }

    sx = component(d, kx) / depth;
    sy = component(d, ky) / depth;
    sz = 1.0f / depth;
}

triangle_hit raycast(const triangle_ray& r, const triangle& tri, float t_max)
{
    triangle_hit out;

    const vec3 a = tri.a - r.origin;
    const vec3 b = tri.b - r.origin;
    const vec3 c = tri.c - r.origin;

    // Shear each vertex so that the ray runs down z. Every vertex gets the same
    // treatment whichever triangle it is being read from, so two neighbours see
    // their shared vertices at exactly the same place: the whole trick.
    const float az = component(a, r.kz);
    const float bz = component(b, r.kz);
    const float cz = component(c, r.kz);
    const float ax = component(a, r.kx) - r.sx * az;
    const float ay = component(a, r.ky) - r.sy * az;
    const float bx = component(b, r.kx) - r.sx * bz;
    const float by = component(b, r.ky) - r.sy * bz;
    const float cx = component(c, r.kx) - r.sx * cz;
    const float cy = component(c, r.ky) - r.sy * cz;

    // 2.2's edge functions, with the pixel at the origin. Each is twice the
    // signed area of the triangle the ray makes with one edge.
    float u = cx * by - cy * bx;
    float v = ax * cy - ay * cx;
    float w = bx * ay - by * ax;

    // An exact zero is either a ray through the edge or two products that rounded
    // to the same float. Ask again in double, where these products are exact.
    if (u == 0.0f || v == 0.0f || w == 0.0f)
    {
        const auto exactly = [](float p0, float q0, float p1, float q1) {
            return static_cast<float>(static_cast<double>(p0) * static_cast<double>(q0)
                                      - static_cast<double>(p1) * static_cast<double>(q1));
        };
        u = exactly(cx, by, cy, bx);
        v = exactly(ax, cy, ay, cx);
        w = exactly(bx, ay, by, ax);
    }

    // All the same sign, or zero: inside. Which sign says which face.
    if ((u < 0.0f || v < 0.0f || w < 0.0f) && (u > 0.0f || v > 0.0f || w > 0.0f)) { return out; }
    const float det = u + v + w;
    if (det == 0.0f) { return out; }   // edge-on: the ray lies in the triangle's plane

    // The edge functions are unnormalised barycentric coordinates (2.3), so the
    // depth of the hit is their blend of the three vertex depths.
    const float t = r.sz * (u * az + v * bz + w * cz) / det;
    if (!(t >= 0.0f && t <= t_max)) { return out; }

    out.hit = true;
    out.front = det > 0.0f;
    out.t = t;
    out.w0 = u / det;
    out.w1 = v / det;
    out.w2 = w / det;
    return out;
}

} // namespace engine::phys
