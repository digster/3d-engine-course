// engine/include/engine/phys/triangle.hpp — the one shape a level is made of.
//
// Lesson 8.14. Four primitives (8.4, 8.5) describe the things a game MOVES. They
// do not describe the place it moves in, because a place is whatever an artist
// built, and what an artist's tool exports is triangles.
//
// A triangle is convex. That is the whole reason this lesson is one lesson and not
// five: everything Module 8 has written since 8.5 — GJK, EPA, the manifold, the
// cast — asks a shape for its SUPPORT POINT and nothing else, and a triangle's
// support point is the best of three vertices. Six lines below, and every
// algorithm in the module works on levels.
//
// It is also FLAT, which no shape before it was, and that is where the lesson's
// trouble comes from. A flat shape has two sides and no inside. "How deep is this
// crate in the floor" has an answer for a box floor and, for a triangle, has two —
// out the top or out the bottom, whichever is nearer — and only one of them is
// what the level's author meant. `mesh_collider.hpp` decides between them.

#pragma once

#include <engine/math/bounds.hpp>
#include <engine/math/vec3.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/shape.hpp>

namespace engine::phys
{

/// Three points in world space, **counter-clockwise seen from the front** — the
/// winding the rasterizer has used since 3.4 and glTF requires.
struct triangle
{
    vec3 a{};
    vec3 b{};
    vec3 c{};

    [[nodiscard]] vec3 vertex(int i) const { return i == 0 ? a : i == 1 ? b : c; }
    [[nodiscard]] vec3 centre() const { return (a + b + c) * (1.0f / 3.0f); }

    /// Twice the area, along the front normal. Not unit: the length is the area.
    [[nodiscard]] vec3 cross_product() const { return cross(b - a, c - a); }

    /// The unit front normal, or zero for a triangle with no area.
    [[nodiscard]] vec3 normal() const { return normalised(cross_product()); }
};

/// The box around it.
[[nodiscard]] aabb bounds_of(const triangle& t);

/// The vertex farthest in direction `d`, relative to the triangle's centre.
[[nodiscard]] vec3 support_local(const triangle& t, vec3 d);

/// The side of the triangle facing `d`: all three vertices, wound about whichever
/// of its two normals is on that side. The feature id says which side.
[[nodiscard]] contact_face support_face(const triangle& t, vec3 d);

/// View a triangle as a convex shape. The triangle must outlive the view, and the
/// deleted overload makes the version that would not a compile error, as for every
/// other adapter in `convex.hpp`.
[[nodiscard]] inline convex as_convex(const triangle& t)
{
    return convex{
        +[](const void* data, vec3 d) { return support_local(*static_cast<const triangle*>(data), d); },
        +[](const void* data, vec3 d) { return support_face(*static_cast<const triangle*>(data), d); },
        &t,
        t.centre(),
    };
}
convex as_convex(triangle&&) = delete;

/// The box around ANY convex shape: its support function, asked six times.
///
/// The bounds functions in `shape.hpp` are closed forms and cheaper; this one is
/// for code that was handed a `convex` and does not know what is behind it.
[[nodiscard]] aabb bounds_of(const convex& c);

} // namespace engine::phys
