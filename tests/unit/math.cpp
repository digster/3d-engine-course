// tests/unit/math.cpp — Lesson 9.2.
//
// Mathematics is the easy half of testing: every function has a law, and a law can be
// checked on inputs nobody chose. Tolerances are a few rounding errors times the size of
// the numbers involved, and where one is larger, the comment says why.
#include "check.hpp"

#include <engine/math/bounds.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/transform.hpp>

using namespace engine;
using test::for_random;
using test::rng;

TEST(math, a_rotation_keeps_length_and_angle)
{
    for_random(1000, [](rng& r) {
        const quat q = r.rotation();
        const vec3 a = r.vector(10.0f);
        const vec3 b = r.vector(10.0f);
        CHECK_NEAR(length(rotate(q, a)), length(a), 2e-5f);
        CHECK_NEAR(dot(rotate(q, a), rotate(q, b)), dot(a, b), 2e-4f);
    });
}

TEST(math, a_quaternion_and_its_matrix_agree)
{
    for_random(1000, [](rng& r) {
        const quat q = r.rotation();
        const vec3 v = r.vector(10.0f);
        CHECK_NEAR(mat3_from_quat(q) * v, rotate(q, v), 2e-5f);
        // q and -q are one rotation, so compare what they do and not what they are.
        CHECK_NEAR(rotate(quat_from_rotation(mat3_from_quat(q)), v), rotate(q, v), 5e-5f);
    });
}

TEST(math, turning_twice_is_the_product)
{
    // The order is the thing that gets broken: (a * b) turns by b first.
    for_random(1000, [](rng& r) {
        const quat a = r.rotation();
        const quat b = r.rotation();
        const vec3 v = r.vector(10.0f);
        CHECK_NEAR(rotate(a * b, v), rotate(a, rotate(b, v)), 3e-5f);
    });
}

TEST(math, slerp_turns_at_a_steady_rate)
{
    for_random(500, [](rng& r) {
        const quat a = r.rotation();
        const quat b = r.rotation();
        const float t = r.unit();
        const quat m = quat_slerp(a, b, t);
        const float whole = angle_between(a, b);
        CHECK_NEAR(length(m), 1.0f, 1e-5f);
        CHECK_NEAR(angle_between(a, m), t * whole, 2e-3f);
        CHECK_NEAR(angle_between(m, b), (1.0f - t) * whole, 2e-3f);
    });
}

TEST(math, a_transform_survives_its_matrix)
{
    for_random(500, [](rng& r) {
        transform t;
        t.position = r.vector(100.0f);
        t.rotation = r.rotation();
        t.scale = {r.range(0.1f, 4.0f), r.range(0.1f, 4.0f), r.range(0.1f, 4.0f)};
        const transform_extraction back = transform_from_affine(parent_from_local(t));
        const vec3 p = r.vector(1.0f);
        CHECK_NEAR(xyz(parent_from_local(back.value) * point(p)), xyz(parent_from_local(t) * point(p)), 1e-3f);
        CHECK(back.out_of_square < k_transform_square_tolerance);
    });
}

TEST(math, a_rigid_inverse_undoes)
{
    for_random(500, [](rng& r) {
        transform t;
        t.position = r.vector(100.0f);
        t.rotation = r.rotation();
        const mat4 m = parent_from_local(t);
        const vec3 p = r.vector(10.0f);
        // 100 m away, a float is good to 8 micrometres; a dozen operations use some up.
        CHECK_NEAR(xyz(rigid_inverse(m) * (m * point(p))), p, 1e-4f);
    });
}

TEST(math, normals_stay_perpendicular_under_uneven_scale)
{
    // Lesson 3.6's trap: transform a normal like a point and it leans.
    for_random(500, [](rng& r) {
        transform t;
        t.rotation = r.rotation();
        t.scale = {r.range(0.2f, 3.0f), r.range(0.2f, 3.0f), r.range(0.2f, 3.0f)};
        const mat4 m = parent_from_local(t);
        const vec3 a = r.direction();
        const vec3 b = r.direction();
        const vec3 n = cross(a, b);
        if (length(n) < 0.1f) { return; }
        const vec3 turned = normalised(normal_matrix(m) * n);
        CHECK_NEAR(dot(turned, linear_of(m) * a), 0.0f, 1e-4f);
        CHECK_NEAR(dot(turned, linear_of(m) * b), 0.0f, 1e-4f);
    });
}

TEST(math, look_at_puts_the_target_straight_ahead)
{
    for_random(500, [](rng& r) {
        const vec3 eye = r.vector(20.0f);
        const vec3 target = eye + r.direction() * r.range(1.0f, 30.0f);
        if (std::fabs(normalised(target - eye).y) > 0.99f) { return; }   // straight up has no "up"
        const mat4 view = look_at(eye, target, {0.0f, 1.0f, 0.0f});
        CHECK_NEAR(xyz(view * point(target)), (vec3{0.0f, 0.0f, -length(target - eye)}), 1e-4f);
        CHECK_NEAR(xyz(view * point(eye)), (vec3{0.0f, 0.0f, 0.0f}), 1e-4f);
    });
}

TEST(math, perspective_maps_near_to_0_and_far_to_1)
{
    // SDL_GPU's depth range (conventions.html §4), not OpenGL's −1 to 1.
    const mat4 p = perspective(1.0f, 16.0f / 9.0f, 0.1f, 100.0f);
    const vec4 n = p * vec4{0.0f, 0.0f, -0.1f, 1.0f};
    const vec4 f = p * vec4{0.0f, 0.0f, -100.0f, 1.0f};
    CHECK_NEAR(n.z / n.w, 0.0f, 1e-6f);
    CHECK_NEAR(f.z / f.w, 1.0f, 1e-5f);
    CHECK_NEAR(f.w, 100.0f, 1e-4f);
    const vec4 top = p * vec4{0.0f, std::tan(0.5f) * 3.0f, -3.0f, 1.0f};
    CHECK_NEAR(top.y / top.w, 1.0f, 1e-6f);
}

TEST(math, a_transform_scales_then_turns_then_moves)
{
    // The one above asks whether two functions agree, and they would agree about a mistake
    // they share. This one does the three steps by hand (5.9).
    for_random(500, [](rng& r) {
        transform t;
        t.position = r.vector(10.0f);
        t.rotation = r.rotation();
        t.scale = {r.range(0.1f, 4.0f), r.range(0.1f, 4.0f), r.range(0.1f, 4.0f)};
        const vec3 p = r.vector(1.0f);
        const vec3 by_hand = rotate(t.rotation, vec3{p.x * t.scale.x, p.y * t.scale.y, p.z * t.scale.z}) + t.position;
        CHECK_NEAR(xyz(parent_from_local(t) * point(p)), by_hand, 2e-5f);
        CHECK_NEAR(xyz(local_from_parent(t) * point(by_hand)), p, 2e-4f);
    });
}

TEST(math, swapping_the_two_sides_only_changes_the_sign)
{
    // Exactly, not nearly. It is what lets two triangles agree about the edge between them, and
    // it is false wherever the compiler fuses one of the two products into the subtraction (see
    // cmake/BuildRules.cmake). On x86-64 nothing was ever fused, so this test could only fail
    // on a Mac; but it is one line to read there, and "a ray fell through a wall" is not.
    for_random(1000, [](rng& r) {
        const vec3 a = r.vector(10.0f);
        const vec3 b = r.vector(10.0f);
        const vec3 ab = cross(a, b);
        const vec3 ba = cross(b, a);
        CHECK(ab.x == -ba.x && ab.y == -ba.y && ab.z == -ba.z);
        CHECK(dot(cross(a, a), cross(a, a)) == 0.0f);
    });
}
