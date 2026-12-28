// tests/unit/anim.cpp — Lesson 9.2.
#include "check.hpp"

#include <engine/anim/clip.hpp>
#include <engine/anim/skeleton.hpp>
#include <engine/anim/skin.hpp>

using namespace engine;
using namespace engine::anim;
using test::for_random;
using test::rng;

namespace {

/// A chain of joints, each a random turn and step from the last.
skeleton random_arm(rng& r, int joints)
{
    skeleton sk;
    for (int j = 0; j < joints; ++j)
    {
        joint k;
        k.local_bind.position = r.vector(1.0f);
        k.local_bind.rotation = r.rotation();
        k.parent = j == 0 ? k_no_parent : static_cast<joint_index>(j - 1);
        sk.joints.push_back(k);
    }
    bake_inverse_binds(sk);
    return sk;
}

} // namespace

TEST(anim, a_hand_is_where_the_arm_puts_it)
{
    // Walk the chain by hand, one joint at a time, and compare (7.6).
    for_random(200, [](rng& r) {
        const skeleton sk = random_arm(r, 5);
        std::vector<transform> pose;
        rest_pose(sk, pose);
        for (transform& t : pose) { t.rotation = r.rotation() * t.rotation; }
        std::vector<mat4> model;
        compose_pose(sk, pose, model);
        vec3 p{0.1f, 0.2f, 0.3f};   // in the last joint's space, carried up to the root
        for (std::size_t j = pose.size(); j-- > 0;) { p = rotate(pose[j].rotation, p) + pose[j].position; }
        CHECK_NEAR(xyz(model.back() * point({0.1f, 0.2f, 0.3f})), p, 2e-5f);
    });
}

TEST(anim, a_skin_at_rest_does_not_move)
{
    for_random(200, [](rng& r) {
        const skeleton sk = random_arm(r, 4);
        std::vector<transform> pose;
        std::vector<mat4> model;
        std::vector<mat4> palette;
        rest_pose(sk, pose);
        skinning_palette(sk, pose, model, palette);
        const vec3 in[2] = {r.vector(3.0f), r.vector(3.0f)};
        const skin_influence w[2] = {{{0, 1, 2, 3}, {0.4f, 0.3f, 0.2f, 0.1f}}, {{3, 0, 0, 0}, {1.0f, 0.0f, 0.0f, 0.0f}}};
        vec3 out[2];
        skin_positions(in, w, palette, out);
        CHECK_NEAR(out[0], in[0], 5e-5f);
        CHECK_NEAR(out[1], in[1], 5e-5f);
    });
}

TEST(anim, a_vertex_follows_the_joints_it_names)
{
    // Two palettes that only move things: the answer is the weighted mean, by hand.
    const mat4 palette[4] = {translation({1.0f, 0.0f, 0.0f}), translation({0.0f, 2.0f, 0.0f}), translation({0.0f, 0.0f, 3.0f}), mat4::identity()};
    const vec3 in[1] = {{10.0f, 10.0f, 10.0f}};
    const skin_influence w[1] = {{{0, 1, 2, 3}, {0.5f, 0.25f, 0.125f, 0.125f}}};
    vec3 out[1];
    skin_positions(in, w, palette, out);
    CHECK_NEAR(out[0], (vec3{10.5f, 10.5f, 10.375f}), 1e-5f);
}

TEST(anim, a_clip_passes_through_its_own_keys)
{
    for_random(100, [](rng& r) {
        const skeleton sk = random_arm(r, 1);
        clip c;
        c.tracks.resize(1);
        float t = 0.0f;
        for (int k = 0; k < 6; ++k)
        {
            c.tracks[0].position.push_back({t, r.vector(2.0f)});
            c.tracks[0].rotation.push_back({t, r.rotation()});
            t += r.range(0.1f, 0.5f);
        }
        c.duration = c.tracks[0].position.back().time;
        c.loops = false;
        (void)canonicalise_rotations(c);
        std::vector<transform> pose;
        for (std::size_t k = 0; k + 1 < c.tracks[0].position.size(); ++k)
        {
            const vec3_key a = c.tracks[0].position[k];
            const vec3_key b = c.tracks[0].position[k + 1];
            sample_at(c, sk, a.time, pose);
            CHECK_NEAR(pose[0].position, a.value, 1e-5f);
            CHECK(angle_between(pose[0].rotation, c.tracks[0].rotation[k].value) < 2e-3f);
            sample_at(c, sk, 0.5f * (a.time + b.time), pose);
            CHECK_NEAR(pose[0].position, (a.value + b.value) * 0.5f, 1e-4f);
        }
        // Past the end a clip that does not loop holds its last pose.
        sample_at(c, sk, c.duration + 3.0f, pose);
        CHECK_NEAR(pose[0].position, c.tracks[0].position.back().value, 1e-5f);
    });
}

TEST(anim, a_loop_comes_back_to_where_it_was)
{
    clip c;
    c.duration = 1.25f;
    for (float t = -4.0f; t < 4.0f; t += 0.03f)
    {
        const float w = wrap_time(c, t);
        CHECK(w >= 0.0f && w <= c.duration);
        const float laps = (t - w) / c.duration;
        CHECK_NEAR(laps, std::round(laps), 1e-4f);
    }
}
