// engine/src/ui/gizmo.cpp — see gizmo.hpp. Lesson 9.11.
#include <engine/ui/gizmo.hpp>

#include <engine/math/euler.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace engine {
namespace {

constexpr float k_pi = std::numbers::pi_v<float>;
constexpr float k_arrow_pixels = 95.0f;
constexpr float k_reach_pixels = 9.0f;                     // how near is near enough for a hand
constexpr float k_plane_from = 0.28f;                      // of an arrow: where the small squares lie
constexpr float k_plane_to = 0.52f;
constexpr int k_ring_pieces = 48;
constexpr Uint32 k_hot = pack_argb(255, 214, 72);
constexpr Uint32 k_middle = pack_argb(225, 225, 230);
constexpr Uint32 k_axis_colour[3] = {k_axis_x_colour, k_axis_y_colour, k_axis_z_colour};


/// The axis of an arrow or a ring, or the one that a plane does not have.
[[nodiscard]] int axis_of(gizmo_part p)
{
    switch (p)
    {
    case gizmo_part::y:
    case gizmo_part::zx: return 1;
    case gizmo_part::z:
    case gizmo_part::xy: return 2;
    default:             return 0;
    }
}
[[nodiscard]] bool is_plane(gizmo_part p) { return p == gizmo_part::yz || p == gizmo_part::zx || p == gizmo_part::xy; }
[[nodiscard]] gizmo_part arrow(int i) { return i == 0 ? gizmo_part::x : i == 1 ? gizmo_part::y
                                                                               : gizmo_part::z; }
[[nodiscard]] gizmo_part plane(int i) { return i == 0 ? gizmo_part::yz : i == 1 ? gizmo_part::zx
                                                                                : gizmo_part::xy; }

/// How far a point on the screen is from a piece of a line on the screen.
[[nodiscard]] float distance_to_segment(vec2 p, vec2 a, vec2 b)
{
    const vec2 d = b - a;
    const float l = dot(d, d);
    const float t = l > 0.0f ? std::clamp(dot(p - a, d) / l, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + d * t));
}

/// Two directions at right angles to `n` and to each other. For a ring it does not matter which.
void across(vec3 n, vec3& u, vec3& v)
{
    u = normalised(cross(n, std::fabs(n.y) < 0.9f ? vec3{0.0f, 1.0f, 0.0f} : vec3{1.0f, 0.0f, 0.0f}));
    v = cross(n, u);
}

[[nodiscard]] float to_steps(float x, float step) { return std::round(x / step) * step; }

/// The float nearest to `x` with so many decimals: 1.913, and not 1.9130001. By dividing, and in
/// double: a power of ten is exact, and a thousandth is not, so `1913 * 0.001f` is another number.
[[nodiscard]] float to_decimals(float x, double tens) { return static_cast<float>(std::round(static_cast<double>(x) * tens) / tens); }

/// No number needs more digits than the hand has given it. One pixel is so many metres, so round to
/// the power of ten below that.
[[nodiscard]] float tidy(float x, float pixel) { return to_decimals(x, std::pow(10.0, -std::floor(std::log10(static_cast<double>(pixel))))); }

[[nodiscard]] bool same(const transform& a, const transform& b)
{
    const auto eq = [](vec3 p, vec3 q) { return p.x == q.x && p.y == q.y && p.z == q.z; };
    return eq(a.position, b.position) && eq(a.scale, b.scale) && a.rotation.w == b.rotation.w && eq(a.rotation.v, b.rotation.v);
}

} // namespace

nearest_on_line nearest(const ray& r, vec3 origin, vec3 direction)
{
    // Both points are nearest when the piece between them is at right angles to both lines. That
    // is two equations with two unknowns.
    const vec3 w = r.origin - origin;
    const float a = dot(r.displacement, r.displacement);
    const float b = dot(r.displacement, direction);
    const float c = dot(direction, direction);
    const float det = a * c - b * b;   // the square of the area between them: zero if they are parallel
    if (det <= 1.0e-6f * a * c) { return {}; }
    const float d = dot(r.displacement, w);
    const float e = dot(direction, w);
    return {(b * e - c * d) / det, (a * e - b * d) / det, true};
}

bool meets_plane(const ray& r, vec3 on_it, vec3 normal, vec3& where)
{
    const float along = dot(r.displacement, normal);
    if (std::fabs(along) < 1.0e-3f * length(r.displacement)) { return false; }
    const float t = dot(on_it - r.origin, normal) / along;
    if (t <= 0.0f) { return false; }
    where = r.at(t);
    return true;
}

gizmo::frame gizmo::frame_of(const lens& view, const mat4& world_from_parent, const transform& t) const
{
    frame f{};
    f.centre = xyz(world_from_parent * point(t.position));
    f.axis[0] = {1.0f, 0.0f, 0.0f};
    f.axis[1] = {0.0f, 1.0f, 0.0f};
    f.axis[2] = {0.0f, 0.0f, 1.0f};
    if (own_axes || mode == gizmo_mode::scale)
    {
        const mat3 turned = linear_of(world_from_parent) * mat3_from_quat(t.rotation);
        f.axis[0] = normalised_or(turned.c0, f.axis[0]);
        f.axis[1] = normalised_or(turned.c1, f.axis[1]);
        f.axis[2] = normalised_or(turned.c2, f.axis[2]);
    }
    f.size = k_arrow_pixels * view.pixel_at(f.centre);
    return f;
}

gizmo_part gizmo::part_at(const lens& view, const frame& f, vec2 mouse) const
{
    vec2 middle;
    if (!view.project(f.centre, middle)) { return gizmo_part::none; }
    if (mode != gizmo_mode::turn && length(mouse - middle) < k_reach_pixels) { return gizmo_part::all; }

    const vec3 sight = normalised(f.centre - view.eye);
    gizmo_part best = gizmo_part::none;
    float nearest_yet = k_reach_pixels;
    const auto offer = [&](gizmo_part p, float pixels) {
        if (pixels < nearest_yet)
        {
            nearest_yet = pixels;
            best = p;
        }
    };
    for (int i = 0; i < 3; ++i)
    {
        if (mode == gizmo_mode::turn)
        {
            vec3 u;
            vec3 v;
            across(f.axis[i], u, v);
            for (int k = 0; k < k_ring_pieces; ++k)
            {
                const auto on_ring = [&](int j) {
                    const float a = 2.0f * k_pi * static_cast<float>(j) / k_ring_pieces;
                    return (u * std::cos(a) + v * std::sin(a)) * f.size;
                };
                vec2 a;
                vec2 b;
                if (dot(on_ring(k), sight) > 0.05f * f.size) { continue; }   // the half behind is there to be seen, not to be caught
                if (view.project(f.centre + on_ring(k), a) && view.project(f.centre + on_ring(k + 1), b)) { offer(arrow(i), distance_to_segment(mouse, a, b)); }
            }
            continue;
        }
        vec2 tip;
        if (std::fabs(dot(f.axis[i], sight)) < 0.985f && view.project(f.centre + f.axis[i] * f.size, tip)) { offer(arrow(i), distance_to_segment(mouse, middle, tip)); }
    }
    if (best != gizmo_part::none || mode != gizmo_mode::move) { return best; }

    const ray r = view.through(mouse);
    for (int i = 0; i < 3; ++i)
    {
        vec3 p;
        if (std::fabs(dot(f.axis[i], sight)) < 0.15f || !meets_plane(r, f.centre, f.axis[i], p)) { continue; }   // seen from the side
        const float a = dot(p - f.centre, f.axis[(i + 1) % 3]) / f.size;
        const float b = dot(p - f.centre, f.axis[(i + 2) % 3]) / f.size;
        if (a > k_plane_from && a < k_plane_to && b > k_plane_from && b < k_plane_to) { return plane(i); }
    }
    return gizmo_part::none;
}

/// The answer to the one question that the handle asks, from the frame in which somebody took hold.
bool gizmo::measure(const lens& view, vec2 mouse, float& amount, vec3& where) const
{
    const ray r = view.through(mouse);
    const vec3 axis = start_.axis[axis_of(held_)];
    if (held_ == gizmo_part::all)
    {
        amount = mouse.x;
        return mode == gizmo_mode::scale || meets_plane(r, start_.centre, view.forward, where);
    }
    if (is_plane(held_)) { return meets_plane(r, start_.centre, axis, where); }
    if (mode != gizmo_mode::turn)
    {
        const nearest_on_line n = nearest(r, start_.centre, axis);
        amount = n.along_line;
        return n.good;
    }
    // Round a ring. Seen from the front, by the angle at which the mouse stands in its plane.
    const vec3 sight = normalised(start_.centre - view.eye);
    if (std::fabs(dot(axis, sight)) > 0.2f)
    {
        vec3 u;
        vec3 v;
        across(axis, u, v);
        if (!meets_plane(r, start_.centre, axis, where)) { return false; }
        amount = std::atan2(dot(where - start_.centre, v), dot(where - start_.centre, u));
        return true;
    }
    // From the side it is a line, and there is no angle to be seen. Then as on a wheel from the
    // side: pulled along its front by one radius, it turns by one radian.
    const nearest_on_line n = nearest(r, start_.centre - sight * start_.size, normalised(cross(axis, -sight)));
    amount = n.along_line / start_.size;
    return n.good;
}

void gizmo::pull(const lens& view, const gizmo_mouse& mouse, const mat4& world_from_parent, transform& t)
{
    float amount = amount_;
    vec3 where = point_;
    if (!measure(view, mouse.at, amount, where)) { return; }   // the mouse is somewhere that has no answer: wait
    const float pixel = view.pixel_at(start_.centre);
    const int i = axis_of(held_);

    if (mode == gizmo_mode::move)
    {
        vec3 by = where - point_;
        if (held_ != gizmo_part::all && !is_plane(held_))
        {
            const float d = amount - amount_;
            by = start_.axis[i] * (mouse.snap ? to_steps(d, step_metres) : d);
        }
        else if (mouse.snap)
        {
            vec3 steps{};
            for (const vec3 a : start_.axis) { steps = steps + a * to_steps(dot(by, a), step_metres); }
            by = steps;
        }
        const vec3 p = xyz(inverse_affine(world_from_parent) * point(start_.centre + by));
        const auto settle = [&](float now, float was) { return std::fabs(now - was) < 0.5f * pixel ? was : mouse.snap ? now
                                                                                                                      : tidy(now, pixel); };
        t.position = {settle(p.x, before_.position.x), settle(p.y, before_.position.y), settle(p.z, before_.position.z)};
    }
    else if (mode == gizmo_mode::turn)
    {
        // By the short way since the last frame, and all of those together: so it can go round twice.
        turned_ += shortest_angle_delta(last_angle_, amount);
        last_angle_ = amount;
        const float degree = k_pi / 180.0f;
        const float angle = to_steps(turned_, mouse.snap ? step_degrees * degree : 0.5f * degree);
        shown_ = angle;
        // The turn is about an axis of the world, and the rotation is seen from the parent. So:
        // out of the parent, turn, and back into it.
        const quat out = transform_from_affine(world_from_parent).value.rotation;
        t.rotation = normalised(conjugate(out) * quat_from_axis_angle(start_.axis[i], angle) * out * before_.rotation);
    }
    else
    {
        float k = held_ == gizmo_part::all ? std::exp2((amount - amount_) / 120.0f) : amount / amount_;
        k = std::max(mouse.snap ? to_steps(k, step_scale) : to_steps(k, 0.01f), 0.01f);   // never flat, and never inside out
        t.scale = before_.scale;
        if (held_ == gizmo_part::all) { t.scale = before_.scale * k; }
        else { (i == 0 ? t.scale.x : i == 1 ? t.scale.y
                                            : t.scale.z)
               *= k; }
        t.scale = {to_decimals(t.scale.x, 1000.0), to_decimals(t.scale.y, 1000.0), to_decimals(t.scale.z, 1000.0)};
    }
}

bool gizmo::update(const lens& view, const gizmo_mouse& mouse, const mat4& world_from_parent, transform& t)
{
    if (!dragging())
    {
        const frame f = frame_of(view, world_from_parent, t);
        hot_ = part_at(view, f, mouse.at);
        if (hot_ == gizmo_part::none || !mouse.pressed) { return hot_ != gizmo_part::none; }
        held_ = hot_;
        before_ = t;
        start_ = f;
        turned_ = shown_ = 0.0f;
        if (!measure(view, mouse.at, amount_, point_) || (mode == gizmo_mode::scale && held_ != gizmo_part::all && std::fabs(amount_) < 0.05f * f.size)) { held_ = gizmo_part::none; }
        last_angle_ = amount_;
        return true;
    }
    if (mouse.cancel)
    {
        t = before_;
        held_ = gizmo_part::none;
    }
    else if (!mouse.held)
    {
        finished_ = !same(t, before_);
        held_ = gizmo_part::none;
    }
    else { pull(view, mouse, world_from_parent, t); }
    return true;
}

bool gizmo::finished() { return std::exchange(finished_, false); }

void gizmo::draw(debug_lines& lines, const lens& view, const mat4& world_from_parent, const transform& t) const
{
    const frame f = frame_of(view, world_from_parent, t);
    if (view.depth_of(f.centre) <= 0.0f) { return; }
    const vec3 sight = normalised(f.centre - view.eye);
    const auto look = [&](gizmo_part p, Uint32 usual) {
        lines.pen(hot() == p ? 4.5f : 2.5f);
        return hot() == p ? k_hot : usual;
    };
    for (int i = 0; i < 3; ++i)
    {
        const vec3 a = f.axis[i];
        vec3 u;
        vec3 v;
        across(a, u, v);
        const Uint32 c = look(arrow(i), k_axis_colour[i]);
        if (mode == gizmo_mode::turn)
        {
            // The half in front, and thinner the half behind.
            const vec3 side = normalised_or(cross(a, sight), u);
            const vec3 front = cross(side, a);
            const vec3 to_us = dot(front, sight) < 0.0f ? front : -front;
            lines.ellipse(f.centre, side * f.size, to_us * f.size, c, k_pi, k_debug_this_frame, k_ring_pieces / 2);
            lines.pen(1.0f);
            lines.ellipse(f.centre, side * f.size, -to_us * f.size, (c & 0x00FFFFFFu) | 0x60000000u, k_pi, k_debug_this_frame, k_ring_pieces / 2);
            continue;
        }
        if (std::fabs(dot(a, sight)) > 0.985f) { continue; }   // it points at us, and nobody could pull at it
        const vec3 tip = f.centre + a * f.size;
        lines.line(f.centre + a * (0.12f * f.size), tip, c);
        const float w = 0.055f * f.size;
        if (mode == gizmo_mode::move)
        {
            for (const vec3 s : {u, v, -u, -v}) { lines.line(tip, tip - a * (0.16f * f.size) + s * w, c); }
        }
        else { lines.box(affine(mat3{a, u, v}, tip), {w, w, w}, c); }
        if (mode == gizmo_mode::move && std::fabs(dot(a, sight)) > 0.15f)
        {
            const vec3 p = f.axis[(i + 1) % 3] * f.size;
            const vec3 q = f.axis[(i + 2) % 3] * f.size;
            const Uint32 k = look(plane(i), k_axis_colour[i]);
            const vec3 corner[4] = {p * k_plane_from + q * k_plane_from, p * k_plane_to + q * k_plane_from, p * k_plane_to + q * k_plane_to, p * k_plane_from + q * k_plane_to};
            for (int n = 0; n < 4; ++n) { lines.line(f.centre + corner[n], f.centre + corner[(n + 1) % 4], k); }
        }
    }
    if (mode != gizmo_mode::turn) { lines.ellipse(f.centre, view.right * (0.08f * f.size), view.up * (0.08f * f.size), look(gizmo_part::all, k_middle), 2.0f * k_pi, k_debug_this_frame, 16); }
    else if (dragging())
    {
        // From where it was to where it is: one line for each, and the angle between them.
        const vec3 a = start_.axis[axis_of(held_)];
        vec3 u;
        vec3 v;
        across(a, u, v);
        const bool flat = std::fabs(dot(a, sight)) <= 0.2f;
        const float from = flat ? 0.0f : amount_;
        const vec3 p = (u * std::cos(from) + v * std::sin(from)) * (0.8f * f.size);
        lines.pen(2.0f);
        lines.line(f.centre, f.centre + p, k_hot);
        lines.ellipse(f.centre, p, cross(a, p), k_hot, turned_);
        lines.line(f.centre, f.centre + p * std::cos(turned_) + cross(a, p) * std::sin(turned_), k_hot);
    }
    lines.pen(1.5f);
}

} // namespace engine
