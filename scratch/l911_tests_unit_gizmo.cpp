// tests/unit/gizmo.cpp — Lesson 9.11.
//
// A hand on the mouse, played by a computer. Whatever stands wherever, seen from wherever: if you take
// hold of an arrow and pull, the thing must follow the mouse, and only along that arrow.
#include "check.hpp"

#include <engine/asset/asset_store.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/lens.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/phys/raycast.hpp>
#include <engine/phys/triangle.hpp>
#include <engine/scene/scene_file.hpp>
#include <engine/ui/gizmo.hpp>
#include <engine/ui/pick.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace engine;
using test::for_random;
using test::rng;

namespace {

/// Someone who stands somewhere and looks at `at`.
lens looking_at(vec3 eye, vec3 at)
{
    ecs::world_transform w{parent_from_local(ecs::look_along(eye, at, {0.0f, 1.0f, 0.0f}))};
    return lens_of(w, ecs::camera{.fovy = 0.7f}, 1280.0f, 720.0f);
}
lens anywhere(rng& r, vec3 at)
{
    vec3 from = r.direction();
    from.y = 0.8f * from.y;   // not from straight above, where nobody knows which way is up
    return looking_at(at + from * r.range(2.0f, 30.0f), at);
}

vec2 pixel_of(const lens& view, vec3 p)
{
    vec2 out{-1.0f, -1.0f};
    CHECK(view.project(p, out));
    return out;
}

/// Take hold at one place, go to another in a few steps, and let go.
void drag(gizmo& g, const lens& view, vec2 from, vec2 to, const mat4& parent, transform& t, bool snap = false)
{
    (void)g.update(view, {.at = from}, parent, t);
    (void)g.update(view, {.at = from, .pressed = true, .held = true}, parent, t);
    for (int i = 1; i <= 8; ++i) { (void)g.update(view, {.at = from + (to - from) * (static_cast<float>(i) / 8.0f), .held = true, .snap = snap}, parent, t); }
    (void)g.update(view, {.at = to}, parent, t);
}

} // namespace

TEST(gizmo, a_pixel_and_back)
{
    for_random(300, [](rng& r) {
        const vec3 at = r.vector(20.0f);
        const lens view = anywhere(r, at);
        const vec3 p = at + r.vector(1.0f);
        const float depth = view.depth_of(p);
        if (depth < 0.5f) { return; }
        const vec2 pixel = pixel_of(view, p);
        const ray back = view.through(pixel);
        const nearest_on_line n = nearest(back, p, {0.0f, 1.0f, 0.0f});
        CHECK_NEAR(length(back.at(n.along_ray) - p), 0.0f, 2.0e-4f * depth);
        // One pixel to the side is one pixel long.
        const vec2 beside = pixel_of(view, p + view.right * view.pixel_at(p));
        CHECK_NEAR(length(beside - pixel), 1.0f, 0.02f);
        // And the same as the renderer does with matrices.
        const mat4 clip = perspective(view.fovy, view.aspect(), 0.1f, 100.0f) * look_at(view.eye, view.eye + view.forward, {0.0f, 1.0f, 0.0f});
        const vec4 c = clip * point(p);
        CHECK_NEAR((c.x / c.w * 0.5f + 0.5f) * 1280.0f, pixel.x, 0.05f);
        CHECK_NEAR((0.5f - c.y / c.w * 0.5f) * 720.0f, pixel.y, 0.05f);
    });
    const lens view = looking_at({0.0f, 0.0f, 5.0f}, {});
    vec2 untouched{7.0f, 7.0f};
    CHECK(!view.project({0.0f, 0.0f, 9.0f}, untouched) && untouched.x == 7.0f);
}

TEST(gizmo, the_nearest_points_of_two_lines)
{
    for_random(500, [](rng& r) {
        const ray a{r.vector(5.0f), r.vector(3.0f)};
        const vec3 o = r.vector(5.0f);
        const vec3 d = r.direction();
        const nearest_on_line n = nearest(a, o, d);
        if (!n.good) { return; }
        const vec3 between = a.at(n.along_ray) - (o + d * n.along_line);
        const float l = length(a.displacement);
        if (length(cross(a.displacement, d)) < 0.1f * l) { return; }   // nearly side by side: true, and far away
        CHECK_NEAR(dot(between, d), 0.0f, 2.0e-3f);                   // at right angles to both
        CHECK_NEAR(dot(between, a.displacement) / l, 0.0f, 2.0e-3f);
    });
    CHECK(!nearest({{0.0f, 1.0f, 0.0f}, {5.0f, 0.0f, 0.0f}}, {}, {1.0f, 0.0f, 0.0f}).good);
}

TEST(gizmo, an_arrow_moves_along_itself_and_follows_the_mouse)
{
    int pulled = 0;
    for_random(400, [&](rng& r) {
        // On a parent that is turned, scaled and somewhere: the thing's numbers are the parent's, and
        // the arrows are the world's.
        const float s = r.range(0.3f, 3.0f);
        const mat4 parent = parent_from_local({r.vector(5.0f), r.rotation(), {s, s, s}});
        transform t{r.vector(3.0f), r.rotation(), {1.0f, 1.0f, 1.0f}};
        const transform before = t;
        const vec3 start = xyz(parent * point(t.position));
        const lens view = anywhere(r, start);
        const int i = r.whole(0, 2);
        const vec3 axis = i == 0 ? vec3{1.0f, 0.0f, 0.0f} : i == 1 ? vec3{0.0f, 1.0f, 0.0f}
                                                                   : vec3{0.0f, 0.0f, 1.0f};
        if (std::fabs(dot(axis, view.forward)) > 0.9f) { return; }
        const float size = 95.0f * view.pixel_at(start);
        const vec3 grip = start + axis * (0.9f * size);
        const vec3 goal = grip + axis * (r.range(-1.5f, 1.5f) * size);
        if (view.depth_of(goal) < 0.3f * view.depth_of(start)) { return; }
        gizmo g;
        const vec2 to = pixel_of(view, goal);
        drag(g, view, pixel_of(view, grip), to, parent, t);
        CHECK(!g.dragging());
        const vec3 now = xyz(parent * point(t.position));
        if (g.finished())
        {
            // It is the arrow we have taken, or one that is as near on the screen. Then nothing can be said.
            const vec3 way = now - start;
            if (length(way - axis * dot(way, axis)) > 0.1f * length(way)) { return; }
            CHECK_NEAR(length(pixel_of(view, now + (grip - start)) - to), 0.0f, 3.0f);   // under the mouse, to three pixels
            ++pulled;
        }
        CHECK(t.rotation.w == before.rotation.w && t.scale.x == before.scale.x);
    });
    CHECK(pulled > 200);
}

TEST(gizmo, what_is_under_the_mouse)
{
    // From the front and a little above: x to the right, y up, z towards us.
    const lens view = looking_at({3.0f, 2.5f, 6.0f}, {});
    const float size = 95.0f * view.pixel_at({});
    transform t;
    const auto over = [&](gizmo& g, vec3 p) {
        (void)g.update(view, {.at = pixel_of(view, p * size)}, mat4::identity(), t);
        return g.hot();
    };
    gizmo g;
    CHECK(over(g, {0.8f, 0.0f, 0.0f}) == gizmo_part::x);
    CHECK(over(g, {0.0f, 0.8f, 0.0f}) == gizmo_part::y);
    CHECK(over(g, {0.0f, 0.0f, 0.8f}) == gizmo_part::z);
    CHECK(over(g, {0.4f, 0.4f, 0.0f}) == gizmo_part::xy);
    CHECK(over(g, {0.0f, 0.4f, 0.4f}) == gizmo_part::yz);
    CHECK(over(g, {0.4f, 0.0f, 0.4f}) == gizmo_part::zx);
    CHECK(over(g, {}) == gizmo_part::all);
    CHECK(over(g, {1.3f, 0.0f, 0.0f}) == gizmo_part::none);
    CHECK(over(g, {0.7f, 0.7f, 0.0f}) == gizmo_part::none);
    g.mode = gizmo_mode::turn;
    const float h = std::sqrt(0.5f);
    CHECK(over(g, {0.0f, h, h}) == gizmo_part::x);
    CHECK(over(g, {h, h, 0.0f}) == gizmo_part::z);
    CHECK(over(g, {0.0f, -h, -h}) != gizmo_part::x);   // the half behind
    // An arrow that points at us is a dot, and nobody can say how far along it the mouse is.
    const lens along = looking_at({9.0f, 0.3f, 0.3f}, {});
    g.mode = gizmo_mode::move;
    (void)g.update(along, {.at = pixel_of(along, {0.8f * 95.0f * along.pixel_at({}), 0.0f, 0.0f})}, mat4::identity(), t);
    CHECK(g.hot() != gizmo_part::x);
}

TEST(gizmo, a_plane_moves_two_ways_and_not_the_third)
{
    const lens view = looking_at({3.0f, 4.0f, 6.0f}, {});
    const float size = 95.0f * view.pixel_at({});
    transform t{.position = {0.0f, 0.0f, 0.0f}};
    gizmo g;
    const vec3 grip = vec3{0.4f, 0.0f, 0.4f} * size;
    drag(g, view, pixel_of(view, grip), pixel_of(view, grip + vec3{1.0f, 0.0f, -2.0f}), mat4::identity(), t);
    CHECK_NEAR(t.position, (vec3{1.0f, 0.0f, -2.0f}), 0.02);
    CHECK_EQ(t.position.y, 0.0f);
    // And as somebody would have typed it: the float that is nearest to three decimals.
    const auto typed = [](float x) { return x == static_cast<float>(std::round(static_cast<double>(x) * 1000.0) / 1000.0); };
    CHECK(typed(t.position.x) && typed(t.position.z));
    // With whole steps.
    t = {};
    drag(g, view, pixel_of(view, grip), pixel_of(view, grip + vec3{1.07f, 0.0f, -2.1f}), mat4::identity(), t, true);
    CHECK_NEAR(t.position, (vec3{1.0f, 0.0f, -2.0f}), 1.0e-5);
}

TEST(gizmo, a_ring_turns_as_far_as_the_mouse_goes_round)
{
    for (const bool hung : {false, true})
    {
        // Looking down on the ring round y.
        const lens view = looking_at({0.5f, 9.0f, 2.0f}, {});
        const float size = 95.0f * view.pixel_at({});
        const mat4 parent = hung ? parent_from_local({.rotation = quat_from_axis_angle({1.0f, 0.0f, 0.0f}, 1.1f), .scale = {2.0f, 2.0f, 2.0f}}) : mat4::identity();
        transform t{.rotation = quat_from_axis_angle({0.0f, 0.0f, 1.0f}, 0.4f)};
        const auto seen = [&](vec3 v) { return normalised(linear_of(parent) * rotate(t.rotation, v)); };
        const vec3 before = seen({1.0f, 0.0f, 0.0f});
        gizmo g;
        g.mode = gizmo_mode::turn;
        // Not where two rings cross: there nobody can say which one was meant.
        const auto on_ring = [&](float a) { return pixel_of(view, vec3{std::sin(a + 0.7f), 0.0f, std::cos(a + 0.7f)} * size); };
        (void)g.update(view, {.at = on_ring(0.0f)}, parent, t);
        CHECK(g.hot() == gizmo_part::y);
        (void)g.update(view, {.at = on_ring(0.0f), .pressed = true, .held = true}, parent, t);
        // Once round and a quarter. A ring that only knows the angle between two places would make a quarter of it.
        const float all = 2.5f * 3.14159265f;
        for (int i = 1; i <= 50; ++i) { (void)g.update(view, {.at = on_ring(all * static_cast<float>(i) / 50.0f), .held = true}, parent, t); }
        (void)g.update(view, {.at = on_ring(all)}, parent, t);
        CHECK(g.finished());
        CHECK_NEAR(g.turned(), all, 0.02);   // and it says so
        const vec3 want = rotate(quat_from_axis_angle({0.0f, 1.0f, 0.0f}, 0.5f * 3.14159265f), before);
        CHECK_NEAR(seen({1.0f, 0.0f, 0.0f}), want, 0.02);
    }
}

TEST(gizmo, a_ring_from_the_side)
{
    // The ring round y is a line now. Pull along its front.
    const lens view = looking_at({0.0f, 0.4f, 8.0f}, {});
    const float size = 95.0f * view.pixel_at({});
    transform t;
    gizmo g;
    g.mode = gizmo_mode::turn;
    const vec3 front = vec3{0.5f, 0.0f, 0.866f} * size;
    drag(g, view, pixel_of(view, front), pixel_of(view, front + vec3{0.5f * size, 0.0f, 0.0f}), mat4::identity(), t);
    CHECK(g.finished());
    const vec3 z = rotate(t.rotation, vec3{0.0f, 0.0f, 1.0f});
    CHECK_NEAR(std::atan2(z.x, z.z), 0.5f, 0.05f);   // half a radius is half a radian, and to the right
}

TEST(gizmo, a_scale_grows_where_it_is_pulled)
{
    const lens view = looking_at({3.0f, 2.5f, 6.0f}, {});
    const float size = 95.0f * view.pixel_at({});
    transform t{.rotation = quat_from_axis_angle({0.0f, 0.0f, 1.0f}, 0.6f), .scale = {2.0f, 3.0f, 4.0f}};
    const vec3 axis = rotate(t.rotation, vec3{1.0f, 0.0f, 0.0f});   // always the thing's own
    gizmo g;
    g.mode = gizmo_mode::scale;
    drag(g, view, pixel_of(view, axis * (0.9f * size)), pixel_of(view, axis * (1.8f * size)), mat4::identity(), t);
    CHECK_NEAR(t.scale, (vec3{4.0f, 3.0f, 4.0f}), 0.05);
    // Through the middle and beyond: small, and not inside out.
    drag(g, view, pixel_of(view, axis * (0.9f * size)), pixel_of(view, axis * (-1.8f * size)), mat4::identity(), t);
    CHECK(t.scale.x > 0.0f && t.scale.x < 0.1f);
    t.scale = {1.0f, 2.0f, 3.0f};
    const vec2 middle = pixel_of(view, {});
    drag(g, view, middle, middle + vec2{120.0f, 0.0f}, mat4::identity(), t);
    CHECK_NEAR(t.scale, (vec3{2.0f, 4.0f, 6.0f}), 0.05);
}

TEST(gizmo, going_back_is_going_back)
{
    const lens view = looking_at({3.0f, 2.5f, 6.0f}, {});
    const vec3 grip{0.9f * 95.0f * view.pixel_at({}), 0.0f, 0.0f};
    transform t{.position = {0.123456789f, 0.0f, 0.0f}};
    const mat4 parent = parent_from_local({.position = {-0.123456789f, 0.0f, 0.0f}});
    const transform before = t;
    gizmo g;
    const vec2 at = pixel_of(view, grip);
    (void)g.update(view, {.at = at}, parent, t);
    (void)g.update(view, {.at = at, .pressed = true, .held = true}, parent, t);
    (void)g.update(view, {.at = at + vec2{80.0f, 10.0f}, .held = true}, parent, t);
    CHECK(t.position.x > 0.5f);
    // Esc, in the middle of it.
    (void)g.update(view, {.at = at + vec2{80.0f, 10.0f}, .held = true, .cancel = true}, parent, t);
    CHECK_EQ(t.position.x, before.position.x);
    CHECK(!g.dragging() && !g.finished());
    // And by hand, to where it was: to the last bit, and it is no change.
    (void)g.update(view, {.at = at}, parent, t);
    (void)g.update(view, {.at = at, .pressed = true, .held = true}, parent, t);
    (void)g.update(view, {.at = at + vec2{80.0f, 10.0f}, .held = true}, parent, t);
    (void)g.update(view, {.at = at, .held = true}, parent, t);
    (void)g.update(view, {.at = at}, parent, t);
    CHECK_EQ(t.position.x, before.position.x);
    CHECK(!g.finished());
}

TEST(gizmo, a_click_finds_what_is_drawn_there)
{
    ecs::registry world;
    asset_store store{search_path{}};
    store.paths().add_root("assets");
    component_types types;
    add_engine_components(types);
    (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
    (void)store.insert_mesh("ring", make_torus(48, 24, 1.0f, 0.2f));
    const scene_report r = read_scene(
        "scene 1\n"
        "entity ring { transform { scale 1 1 1 }; renderable { mesh ring } }\n"
        "entity behind { transform { position 0 0 -5; scale 12 12 0.1; rotation 0 0 20 }; renderable { mesh cube } }\n"
        "entity lantern { transform { position 3 0 0 }; model { file lantern.glb } }\n"
        "entity farther { transform { position 0 0 -9; scale 40 6 0.1 }; renderable { mesh cube } }\n",
        world, store, types);
    for (const scene_problem& p : r.problems) { CHECK_EQ(p.what, std::string{}); }
    ecs::hierarchy tree;
    (void)tree.rebuild_and_resolve(world);
    const lens view = looking_at({0.0f, 0.0f, 9.0f}, {});
    const auto at = [&](vec3 p) { return pick(world, store, view.through(pixel_of(view, p))); };
    // A torus lies in one plane; look along its axis, wherever `make_torus` has it.
    const mesh_data& ring = *store.mesh_at(store.find_mesh("ring"));
    const aabb box = bounds_of(ring.vertices);
    const bool lies = box.extent().y < box.extent().z;
    const lens above = lies ? looking_at({0.0f, 9.0f, 0.01f}, {}) : view;
    const pick_hit middle = pick(world, store, above.through(pixel_of(above, {})));
    CHECK(!middle.hit() || middle.owner != ecs::find_named(world, "ring"));   // through the hole
    const pick_hit rim = pick(world, store, above.through(pixel_of(above, {1.0f, 0.0f, 0.0f})));
    CHECK(rim.owner == ecs::find_named(world, "ring"));
    // What stands before the other, and the whole and not the part.
    CHECK(at({2.0f, 2.0f, -5.0f}).owner == ecs::find_named(world, "behind"));
    const pick_hit lantern = at({3.0f, 0.4f, 0.0f});
    CHECK(lantern.hit() && lantern.owner == ecs::find_named(world, "lantern") && lantern.e != lantern.owner);
    // The nearest of all, against every triangle in the world, without boxes and without a hurry.
    for_random(200, [&](rng& random) {
        const ray look = view.through({random.range(500.0f, 1000.0f), random.range(250.0f, 420.0f)});
        float first = 1.0f;
        world.view<ecs::world_transform, renderable>().each([&](const ecs::world_transform& w, const renderable& what) {
            const mesh_data& m = *store.mesh_at(what.mesh);
            for (std::size_t i = 0; i + 2 < m.indices.size(); i += 3)
            {
                const auto corner = [&](std::size_t k) { return xyz(w.matrix * point(m.vertices[m.indices[i + k]])); };
                const phys::triangle_hit h = phys::raycast(phys::triangle_ray(look), {corner(0), corner(1), corner(2)});
                if (h.hit) { first = std::min(first, h.t); }
            }
        });
        const pick_hit h = pick(world, store, look);
        CHECK_EQ(h.hit(), first < 1.0f);
        if (h.hit()) { CHECK_NEAR(h.t, first, 1.0e-5f); }
    });
    CHECK(!at({-8.0f, 6.0f, 0.0f}).hit());
    CHECK(pick(world, store, {{3.0f, 0.4f, 9.0f}, {0.0f, 0.0f, 90.0f}}).hit() == false);   // away from everything
    const aabb round = bounds_in_world(world, store, ecs::find_named(world, "lantern"));
    CHECK(round.extent().y > 0.3f && std::fabs(round.centre().x - 3.0f) < 0.1f);
}
