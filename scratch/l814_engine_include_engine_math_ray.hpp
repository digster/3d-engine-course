// engine/include/engine/math/ray.hpp — a start, a direction, and an end.
//
// Lesson 8.14. Everything a game asks about the space between two points is this
// struct: does the guard see the player, what is under the cursor, where does the
// bullet land, how far can the camera back away before it is inside a wall.
//
// ---- A RAY HERE HAS AN END -------------------------------------------------
//
// The textbook ray is `o + t·d` with `d` a unit vector and `t` running to
// infinity. This one stores the whole DISPLACEMENT and `t` runs from 0 to 1, for
// the reason `cast` (8.13) does the same: the two are one operation. A ray is a
// shape cast of a point, both answer "what fraction of this motion is free", and
// a caller who has one answer can compare it with the other without remembering
// which of them was in metres.
//
// It also makes the range impossible to forget. Every question above has one — a
// guard sees thirty metres, a bullet lands within the frame's travel, a cursor
// reaches the far plane — and a query that runs to infinity walks every cell of
// the level to say "nothing". When the distance in metres is what you want, it is
// `t * r.length()`.
//
// This file knows about boxes and nothing else, because a box is what every
// accelerating structure in the engine is made of: 8.8's grid cells, 8.14's tree.
// Rays against the shapes themselves are in `phys/raycast.hpp`.

#ifndef ENGINE_MATH_RAY_HPP
#define ENGINE_MATH_RAY_HPP

#include <engine/math/bounds.hpp>
#include <engine/math/vec3.hpp>

#include <cmath>    // std::copysign, std::tan
#include <limits>

namespace engine {

/// A directed segment: `origin` to `origin + displacement`.
struct ray
{
    vec3 origin{};
    vec3 displacement{0.0f, 0.0f, -1.0f};   ///< The whole trip, in metres. NOT a unit vector.

    [[nodiscard]] constexpr vec3 at(float t) const { return origin + displacement * t; }
    [[nodiscard]] float length() const { return engine::length(displacement); }
};

/// The ray that runs from one point to another. `t = 1` is `to`.
[[nodiscard]] constexpr ray ray_between(vec3 from, vec3 to) { return {from, to - from}; }

/// **The ray through a point of the picture**: what is under this pixel?
///
/// Lesson 2.10 found where a point lands on the screen by similar triangles: `x`
/// over depth, over `tan(fov/2)`, over the aspect ratio. This is the same triangle
/// read the other way, so there is no matrix to invert: one step forward from the
/// eye, `ndc_x · tan · aspect` to the right and `ndc_y · tan` up is a point on the
/// line of sight. `forward`, `right` and `up` are the camera's unit axes; `ndc` runs
/// −1 to 1 with +y up, as in 2.11. The ray ends `range` metres IN FRONT, so every
/// ray of one picture ends on the same plane, as a far plane does.
[[nodiscard]] inline ray ray_through(vec3 eye, vec3 forward, vec3 right, vec3 up, float fovy_radians,
                                     float aspect, float ndc_x, float ndc_y, float range)
{
    const float t = std::tan(0.5f * fovy_radians);
    return {eye, (forward + right * (ndc_x * t * aspect) + up * (ndc_y * t)) * range};
}

/// A ray with its three divisions done, for testing against many boxes.
///
/// A ray parallel to a pair of faces gets an INFINITY, on purpose, and IEEE
/// arithmetic then does the right thing on its own: a ray between two parallel planes
/// reaches them at −∞ and +∞, and one outside them reaches both at the same infinity,
/// which is an empty interval. It is written as an infinity rather than as `1 / 0`
/// because the language calls the division undefined even where the hardware does not,
/// and a sanitizer is right to say so.
struct slab_ray
{
    vec3 origin{};
    vec3 inverse{};

    slab_ray() = default;
    explicit slab_ray(const ray& r)
        : origin(r.origin), inverse{inverted(r.displacement.x), inverted(r.displacement.y), inverted(r.displacement.z)}
    {
    }

private:
    [[nodiscard]] static float inverted(float d)
    {
        return d != 0.0f ? 1.0f / d : std::copysign(std::numeric_limits<float>::infinity(), d);
    }
};

/// How much later a ray is allowed to leave a box than the arithmetic says.
///
/// Each of the six `t`s below carries three roundings (a subtraction, a division
/// and a multiplication), so two of them that should be equal can come out in the
/// wrong order, and a ray through the very edge of a box is then reported as
/// missing it. The box is a FILTER: a wrong "yes" costs one wasted test, a wrong
/// "no" loses the hit. So the exit is nudged later by a few units in the last
/// place (Ize 2013), which makes every rounding error fall on the cheap side.
/// 8.14 §5 counts what happens without it.
inline constexpr float k_slab_slack = 1.0000005f;

/// **Does the ray pass through the box before `t_max`?** If so `t_enter` is where
/// it goes in, or zero if it starts inside.
///
/// The slab test: a box is the space between three pairs of parallel planes, a
/// ray is between one pair for one interval of `t`, and it is inside the box
/// while it is between all three at once — so take the LATEST entry and the
/// EARLIEST exit, and see whether they are in that order.
///
/// **The comparisons are written the way they are on purpose.** When the ray is
/// parallel to a pair of planes AND starts exactly on one of them, the product is
/// `0 · ∞`, which is not a number, and every comparison with a NaN is false. The
/// two lines per axis therefore read "replace the bound only if the new one is
/// PROVABLY tighter", so a NaN leaves the bound alone and the box is kept. The
/// popular form, `min(t0, t1)` and `max(t0, t1)` of the two products, gets one of
/// the two planes right and the other wrong, because which operand a `min`
/// returns when one is NaN depends on their order: 8.14 §3 measures a ray lying
/// in a box's far face missing it every time and in its near face never.
[[nodiscard]] inline bool ray_hits_box(const slab_ray& r, const aabb& box, float t_max, float& t_enter)
{
    float enter = 0.0f;
    float exit = t_max;

    const auto slab = [&](float o, float inv, float lo, float hi) {
        const float t_near = ((inv < 0.0f ? hi : lo) - o) * inv;
        const float t_far = ((inv < 0.0f ? lo : hi) - o) * inv * k_slab_slack;
        if (t_near > enter) { enter = t_near; }
        if (t_far < exit) { exit = t_far; }
    };
    slab(r.origin.x, r.inverse.x, box.min.x, box.max.x);
    slab(r.origin.y, r.inverse.y, box.min.y, box.max.y);
    slab(r.origin.z, r.inverse.z, box.min.z, box.max.z);

    t_enter = enter;
    return enter <= exit;
}

} // namespace engine

#endif // ENGINE_MATH_RAY_HPP
