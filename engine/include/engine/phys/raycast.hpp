// engine/include/engine/phys/raycast.hpp — where does this line meet that shape?
//
// Lesson 8.14. 8.13's `cast` already answers this for every convex shape in the
// engine: sweep a sphere of radius zero. It costs several GJK calls to do it, and
// for the shapes a game actually has, a line and a surface meet where a quadratic
// or a division says they do. These are those divisions, and `cast` is the
// independent program they are checked against (8.14 §3).
//
// ---- WHAT THEY AGREE ON ----------------------------------------------------
//
//   * `t` is a fraction of the ray's displacement, as in `cast`.
//   * `normal` is the surface's outward normal, facing the ray's origin.
//   * A ray that STARTS INSIDE a solid reports `started_inside` and is not a hit,
//     as in `cast`. There is no surface in front of it to hit; what the caller
//     wants there differs (a camera wants to know, a bullet fired from inside its
//     own gun wants to be left alone), so it is reported rather than decided.
//   * A triangle has no inside, so it never reports that.

#pragma once

#include <engine/math/quat.hpp>
#include <engine/math/ray.hpp>
#include <engine/math/vec3.hpp>
#include <engine/phys/cast.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/shape.hpp>
#include <engine/phys/triangle.hpp>

namespace engine::phys
{

/// What a ray found. The point is `r.at(t)`, and is not stored, because every
/// caller has the ray.
struct ray_hit
{
    cast_status status = cast_status::clear;
    float t = 1.0f;       ///< Fraction of the displacement, as in `cast_result`.
    vec3 normal{};        ///< Unit, outward: the surface, as the ray sees it.

    [[nodiscard]] bool hit() const { return status == cast_status::hit; }
};

// ---------------------------------------------------------------------------
// The solids
// ---------------------------------------------------------------------------

/// A ray against a sphere. The quadratic, arranged so that it survives distance.
///
/// The school form computes the discriminant `b² − ac`, and for a sphere far away
/// that is the difference of two enormous numbers whose difference is `r²`: a
/// ball one metre across, four kilometres off, has its radius entirely inside the
/// rounding of `b²`. Measuring the ray's CLOSEST APPROACH to the centre first and
/// comparing it with the radius asks the same question of two numbers the size of
/// the ball. 8.14 §3 measures both.
[[nodiscard]] ray_hit raycast(const ray& r, const engine::sphere& s);

/// A ray against an oriented box: the slab test in the box's own axes, keeping
/// track of which face was entered last, because that face is the one hit.
[[nodiscard]] ray_hit raycast(const ray& r, const obb& box);

/// A ray against a capsule: the side, as a circle seen down the axis, then the
/// two ends as spheres, and whichever comes first.
[[nodiscard]] ray_hit raycast(const ray& r, const capsule& c);

/// Whichever of the three a `placed_shape` holds.
[[nodiscard]] ray_hit raycast(const ray& r, const placed_shape& s);

/// **A ray against anything with a support function**, by sweeping a point.
///
/// For a hull, or a shape somebody adds later. It is `cast` with a one-millimetre
/// skin, then one last Newton step to close the millimetre: `cast` cannot finish
/// AT the surface (8.13 §3: a landing exactly on it reads as an overlap), but
/// from a millimetre away, along a known normal, the rest is a division.
[[nodiscard]] ray_hit raycast(const ray& r, const convex& c);

// ---------------------------------------------------------------------------
// The triangle
// ---------------------------------------------------------------------------

/// A ray, prepared for testing against many triangles.
///
/// The preparation is a change of coordinates in which the ray starts at the
/// origin and runs straight down the z axis — so that it is a single POINT in x
/// and y, and "does the ray pass through the triangle" becomes 2.2's question,
/// "is this pixel inside this triangle", with 2.2's answer: the signs of three
/// edge functions.
struct triangle_ray
{
    vec3 origin{};
    int kx = 0;              ///< Which world axis plays x, y and z. z is the axis
    int ky = 1;              ///< the ray moves along most, so nothing below divides
    int kz = 2;              ///< by a number near zero.
    float sx = 0.0f;         ///< The shear that straightens the ray onto z,
    float sy = 0.0f;
    float sz = 1.0f;         ///< and the scale that makes z read in units of `t`.

    triangle_ray() = default;
    explicit triangle_ray(const ray& r);
};

/// What a ray found out about a triangle.
struct triangle_hit
{
    bool hit = false;
    bool front = false;                 ///< Met from the side its normal points to.
    float t = 1.0f;
    float w0 = 0.0f, w1 = 0.0f, w2 = 0.0f;   ///< Barycentric: weights of a, b, c. Sum to 1.
};

/// **A ray against a triangle, with no gaps between neighbours** (Woop, Benthin
/// and Wald 2013).
///
/// The property that matters is not accuracy, it is AGREEMENT. Two triangles that
/// share an edge compute that edge's function from the same two vertices, the same
/// products in the same order with the sign flipped, so a ray cannot be a hair
/// outside both of them. The version everybody writes first (Möller and Trumbore
/// 1997) works in each triangle's own frame, two neighbours round differently, and
/// a ray aimed at their shared edge can slip between them: a bullet through a
/// closed wall. 8.14 §4 counts them.
///
/// Zero on an edge counts as inside, on BOTH triangles. 2.2 needed a tie-break
/// (the top-left rule) because a pixel must be painted once; a query wants the
/// nearest hit, and finding it twice is finding it.
///
/// Both faces are reported, and `front` says which; a one-sided mesh filters.
[[nodiscard]] triangle_hit raycast(const triangle_ray& r, const triangle& tri, float t_max = 1.0f);

} // namespace engine::phys
