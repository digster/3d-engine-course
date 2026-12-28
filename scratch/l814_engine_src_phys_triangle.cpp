// engine/src/phys/triangle.cpp — a triangle, as the narrow phase sees one.
//
// Lesson 8.14. Read `triangle.hpp` first.

#include <engine/phys/triangle.hpp>

#include <cstdint>

namespace engine::phys
{

aabb bounds_of(const triangle& t)
{
    aabb box;
    box.expand(t.a);
    box.expand(t.b);
    box.expand(t.c);
    return box;
}

vec3 support_local(const triangle& t, vec3 d)
{
    const vec3 centre = t.centre();
    const float pa = dot(t.a - centre, d);
    const float pb = dot(t.b - centre, d);
    const float pc = dot(t.c - centre, d);
    if (pa >= pb && pa >= pc) { return t.a - centre; }
    return pb >= pc ? t.b - centre : t.c - centre;
}

contact_face support_face(const triangle& t, vec3 d)
{
    const vec3 centre = t.centre();
    const vec3 n = t.normal();
    const bool front = dot(n, d) >= 0.0f;

    // Seen from behind, a counter-clockwise triangle is clockwise, and 8.7's
    // clipper needs its polygon wound counter-clockwise about the normal it is
    // given. So the back face is the same three vertices in the other order — and
    // the ids follow the VERTICES, so a corner keeps its name whichever side is
    // being asked about.
    contact_face f;
    f.count = 3;
    f.normal = front ? n : -n;
    f.v[0] = t.a - centre;
    f.v[1] = (front ? t.b : t.c) - centre;
    f.v[2] = (front ? t.c : t.b) - centre;
    f.id[0] = 0;
    f.id[1] = static_cast<std::uint8_t>(front ? 1 : 2);
    f.id[2] = static_cast<std::uint8_t>(front ? 2 : 1);
    f.feature = static_cast<std::uint16_t>(front ? 1 : 2);
    return f;
}

aabb bounds_of(const convex& c)
{
    aabb box;
    box.max.x = c.support(c.data, vec3{1.0f, 0.0f, 0.0f}).x;
    box.max.y = c.support(c.data, vec3{0.0f, 1.0f, 0.0f}).y;
    box.max.z = c.support(c.data, vec3{0.0f, 0.0f, 1.0f}).z;
    box.min.x = c.support(c.data, vec3{-1.0f, 0.0f, 0.0f}).x;
    box.min.y = c.support(c.data, vec3{0.0f, -1.0f, 0.0f}).y;
    box.min.z = c.support(c.data, vec3{0.0f, 0.0f, -1.0f}).z;
    box.min += c.origin;
    box.max += c.origin;
    return box;
}

} // namespace engine::phys
