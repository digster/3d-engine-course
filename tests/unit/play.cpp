// tests/unit/play.cpp — Lesson 9.14.
//
// The two pieces that a game stands on: a level with physics in it, and a figure. Both are only as good
// as what one sees, so these tests ask what a player would ask. Does it lie on the floor? Can I push it?
#include "check.hpp"

#include <engine/asset/asset_store.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/scene/figure.hpp>
#include <engine/scene/physics_scene.hpp>
#include <engine/scene/scene_file.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace engine;

namespace {

constexpr float k_h = 1.0f / 60.0f;

/// A level from a text, with physics in it.
struct yard
{
    ecs::registry world;
    asset_store assets{search_path{}};
    ecs::hierarchy tree;
    component_types types;
    physics_scene physics{world, assets};

    explicit yard(const std::string& text)
    {
        assets.paths().add_root("assets");
        (void)assets.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        mesh_data beside = with_normals(cube_mesh(), normal_style::flat);
        for (vec3& v : beside.vertices) { v = v + vec3{3.0f, 0.0f, 0.0f}; }   // its middle is not its origin
        (void)assets.insert_mesh("beside", std::move(beside));
        add_engine_components(types);
        add_physics_components(types);
        const scene_report r = read_scene("scene 1\nentity floor { transform { position 0 -1 0; scale 20 2 20 }; renderable { mesh cube }; solid }\n" + text, world, assets, types);
        for (const scene_problem& p : r.problems) { CHECK_EQ(p.what, std::string{}); }
        resolve();
        physics.begin();
    }
    void resolve() { (void)tree.rebuild_and_resolve(world); }
    void run(float seconds)
    {
        for (float t = 0.0f; t < seconds; t += k_h) { physics.step(k_h); }
        physics.place(1.0f);
        resolve();
    }
    [[nodiscard]] ecs::entity named(const char* name) { return ecs::find_named(world, name); }
    [[nodiscard]] vec3 at(const char* name) { return xyz(world.get<ecs::world_transform>(named(name))->matrix.c3); }
};

} // namespace

TEST(play, what_falls_comes_to_rest_on_what_is_solid)
{
    yard y(
        "entity crate { transform { position 0 2 0; rotation 0 20 0 }; renderable { mesh cube }; falling }\n"
        "entity ball { transform { position 4 2 0 }; renderable { mesh cube }; falling { form ball; mass 2 } }\n"
        "entity odd { transform { position -6 2 0; scale 1 2 1 }; renderable { mesh beside }; falling }\n");
    CHECK_EQ(y.physics.triangles(), std::size_t{12});
    CHECK_EQ(y.physics.bodies(), std::size_t{4});
    y.run(3.0f);
    CHECK_NEAR(y.at("crate").y, 0.5f, 0.02f);
    CHECK_NEAR(y.at("ball").y, 0.5f, 0.02f);
    CHECK_NEAR(y.at("odd"), (vec3{-6.0f, 1.0f, 0.0f}), 0.05);   // though its middle is three metres beside it
    CHECK_EQ(y.world.get<transform>(y.named("odd"))->scale.y, 2.0f);
    // And there it stays.
    const vec3 before = y.at("crate");
    y.run(2.0f);
    CHECK_NEAR(length(y.at("crate") - before), 0.0f, 1.0e-3f);
}

TEST(play, a_house_from_a_file_is_solid_all_through)
{
    yard y(
        "entity place { transform { position 0 0.5 0 }; model { file courtyard.glb }; solid }\n"
        "entity crate { transform { position 2 6 -3 }; renderable { mesh cube }; falling }\n");
    CHECK(y.physics.triangles() > 12000);
    y.run(4.0f);
    CHECK_NEAR(y.at("crate").y, 0.6f + 0.5f, 0.05f);   // the yard is 10 cm high
    // Who is it that one has hit? Not a triangle: the thing in the level.
    const phys::query_hit h = phys::raycast(y.physics.view(), {{-4.0f, 9.0f, -4.0f}, {0.0f, -10.0f, 0.0f}});
    CHECK(h.hit() && y.physics.entity_of(h.body, h.triangle) == y.named("place"));
    const phys::query_hit c = phys::raycast(y.physics.view(), {{2.0f, 9.0f, -3.0f}, {0.0f, -10.0f, 0.0f}});
    CHECK(c.hit() && y.physics.entity_of(c.body, c.triangle) == y.named("crate"));
}

TEST(play, a_mirror_image_is_as_solid_as_what_it_shows)
{
    yard y(
        "entity slab { transform { position 0 1 0; scale -4 1 4 }; renderable { mesh cube }; solid }\n"
        "entity crate { transform { position 0 3 0 }; renderable { mesh cube }; falling }\n");
    y.run(2.0f);
    CHECK_NEAR(y.at("crate").y, 2.0f, 0.03f);
    const std::size_t me = y.physics.add_walker({1.5f, 1.5f, 1.5f});
    for (int i = 0; i < 60; ++i)
    {
        y.physics.walk(me, {}, 0.0f, k_h);
        y.physics.step(k_h);
    }
    CHECK_NEAR(y.physics.feet(me).y, 1.5f, 0.03f);
}

TEST(play, somebody_walks_climbs_pushes_and_is_stopped)
{
    yard y(
        "entity step { transform { position 0 0.1 -3; scale 4 0.2 1 }; renderable { mesh cube }; solid }\n"
        "entity wall { transform { position 0 1 -6; scale 8 2 0.5 }; renderable { mesh cube }; solid }\n"
        "entity crate { transform { position 6 0.4 0; scale 0.8 0.8 0.8 }; renderable { mesh cube }; falling { mass 10 } }\n");
    const auto go = [&](std::size_t who, vec3 wish, float seconds, float jump = 0.0f) {
        float highest = -1.0f;
        for (float t = 0.0f; t < seconds; t += k_h)
        {
            y.physics.walk(who, wish, jump, k_h);
            y.physics.step(k_h);
            highest = std::fmax(highest, y.physics.feet(who).y);
        }
        return highest;
    };
    const std::size_t me = y.physics.add_walker({0.0f, 0.0f, 0.0f});
    CHECK_NEAR(go(me, {0.0f, 0.0f, -3.0f}, 1.0f), 0.2f, 0.03f);       // over the step, without a jump
    (void)go(me, {0.0f, 0.0f, -3.0f}, 2.0f);
    CHECK_NEAR(y.physics.feet(me).z, -6.0f + 0.25f + 0.3f, 0.05f);     // and then a wall
    CHECK(y.physics.on_the_ground(me));
    CHECK_NEAR(go(me, {}, 1.5f, 1.0f), 1.0f, 0.12f);                   // one metre, if one asks for one
    y.physics.put_walker(me, {3.0f, 0.0f, 0.0f});
    (void)go(me, {2.0f, 0.0f, 0.0f}, 2.0f);
    y.physics.place(1.0f);
    y.resolve();
    CHECK(y.at("crate").x > 6.4f);                                      // it gives way
    CHECK(y.physics.feet(me).x < y.at("crate").x - 0.5f);               // and one is not in it
    // Halfway between two steps is halfway.
    y.physics.walk(me, {-2.0f, 0.0f, 0.0f}, 0.0f, k_h);
    CHECK_NEAR(y.physics.feet(me, 0.5f), (y.physics.feet(me, 0.0f) + y.physics.feet(me, 1.0f)) * 0.5f, 1.0e-6);
    // A ray may look past whoever asks.
    const ray down{y.physics.feet(me) + vec3{0.0f, 2.5f, 0.0f}, {0.0f, -1.0f, 0.0f}};
    CHECK(phys::raycast(y.physics.view(), down).hit());
    CHECK(!phys::raycast(y.physics.view(), down, {.ignore = y.physics.body_of_walker(me)}).hit());
}

TEST(play, a_picture_is_between_two_steps)
{
    yard y(
        "entity crate { transform { position 0 9 0 }; renderable { mesh cube }; falling }\n"
        "entity shelf { transform { position 5 1 0; rotation 0 90 0; scale 2 2 2 }\n"
        "  entity cup { transform { position 0 3 0 }; renderable { mesh cube }; falling } }\n");
    for (int i = 0; i < 30; ++i) { y.physics.step(k_h); }
    float last = 0.0f;
    float seen[3]{};
    for (int i = 0; i < 3; ++i)
    {
        y.physics.place(0.5f * static_cast<float>(i));
        seen[i] = y.world.get<transform>(y.named("crate"))->position.y;
        CHECK(i == 0 || seen[i] < last);
        last = seen[i];
    }
    CHECK_NEAR(seen[1], 0.5f * (seen[0] + seen[2]), 1.0e-5f);
    // What hangs on something is written as seen from there.
    y.run(3.0f);
    CHECK_NEAR(y.at("cup"), (vec3{5.0f, 1.0f, 0.0f}), 0.05);
}

TEST(play, one_hears_a_thing_land_and_not_lie)
{
    yard y("entity crate { transform { position 0 3 0 }; renderable { mesh cube }; falling { bounce 0 } }\n");
    int landed = 0;
    float speed = 0.0f;
    int later = 0;
    for (int i = 0; i < 300; ++i)
    {
        y.physics.step(k_h);
        for (const knock& k : y.physics.knocks())
        {
            CHECK(k.a == y.named("crate") && !k.b.valid());
            if (i < 120)
            {
                ++landed;
                speed = std::fmax(speed, k.speed);
            }
            else { ++later; }
        }
    }
    CHECK(landed >= 1 && landed <= 4);
    CHECK_NEAR(speed, std::sqrt(2.0f * 9.81f * 2.5f), 0.5f);   // two and a half metres down
    CHECK_EQ(later, 0);
}

TEST(play, a_level_keeps_what_is_solid_and_what_falls)
{
    yard y("entity crate { transform { position 0 9 0 }; renderable { mesh cube }; falling { form ball; mass 7; bounce 0.25 } }\n");
    scene_report r;
    const std::string text = write_scene(y.world, y.assets, y.types, r);
    CHECK(r.ok());
    CHECK(text.find("solid") != std::string::npos && text.find("form ball") != std::string::npos && text.find("bounce 0.25") != std::string::npos);
    CHECK(y.physics.body_of(y.named("crate")) != nullptr && y.physics.body_of(y.named("floor")) == nullptr && y.physics.body_of({}) == nullptr);
}

TEST(play, a_figure_moves_and_has_its_own_skin)
{
    yard y("entity a { transform }\nentity b { transform { position 3 0 0 } }\n");
    figure a;
    figure b;
    CHECK(a.dress(y.world, y.assets, y.named("a"), "mannequin.glb") && b.dress(y.world, y.assets, y.named("b"), "mannequin.glb"));
    const int walk = a.clip("walk");
    const int wave = a.clip("wave");
    CHECK(walk >= 0 && wave >= 0 && walk != wave && a.clip("fly") == -1);
    CHECK(a.seconds(walk) > 0.3f && a.seconds(-1) == 0.0f);
    std::vector<mesh_handle> skins;
    y.world.view<renderable, generated>().each([&](const renderable& what, const generated&) { skins.push_back(what.mesh); });
    CHECK_EQ(skins.size(), 2 * a.rig().meshes.size());
    const auto shape_of = [&](std::size_t i) { return y.assets.mesh_at(skins[i])->vertices; };
    a.pose(-1, 0.0f);
    a.show(y.assets, nullptr);
    b.show(y.assets, nullptr);
    const auto same = [](const std::vector<vec3>& p, const std::vector<vec3>& q) {
        float worst = 0.0f;
        for (std::size_t i = 0; i < p.size(); ++i) { worst = std::fmax(worst, length(p[i] - q[i])); }
        return worst;
    };
    // The parts come in the order in which they were made: first all of a's.
    const std::size_t of_b = a.rig().meshes.size();
    const std::vector<vec3> at_rest = shape_of(0);
    CHECK_NEAR(same(at_rest, shape_of(of_b)), 0.0f, 1.0e-6f);
    a.pose(walk, 0.25f * a.seconds(walk));
    a.show(y.assets, nullptr);
    CHECK(same(at_rest, shape_of(0)) > 0.05f);
    CHECK_NEAR(same(at_rest, shape_of(of_b)), 0.0f, 1.0e-6f);          // b has not moved
    // A blend begins at one pose and ends at the other.
    const std::vector<transform> from = a.bones();
    a.blend(wave, 0.3f, 0.0f);
    CHECK(a.bones()[3].rotation == from[3].rotation);
    a.blend(wave, 0.3f, 1.0f);
    const std::vector<transform> to = a.bones();
    a.pose(wave, 0.3f);
    for (std::size_t i = 0; i < to.size(); ++i) { CHECK_NEAR(rotate(to[i].rotation, vec3{0.6f, 0.0f, 0.8f}), rotate(a.bones()[i].rotation, vec3{0.6f, 0.0f, 0.8f}), 1.0e-3); }
    figure nobody;
    CHECK(!nobody.dress(y.world, y.assets, y.named("a"), "cube.gltf") && !nobody.dressed());
}
