// tests/unit/phys.cpp — Lesson 9.2.
//
// Three kinds of oracle for the same code: a formula (two spheres), a slower algorithm
// that is too simple to be wrong (every pair), and a law of physics (momentum).
#include "check.hpp"

#include <engine/math/bounds.hpp>
#include <engine/phys/broadphase.hpp>
#include <engine/phys/character.hpp>
#include <engine/phys/collide.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/epa.hpp>
#include <engine/phys/gjk.hpp>
#include <engine/phys/constraint.hpp>
#include <engine/phys/manifold.hpp>
#include <engine/phys/mesh_collider.hpp>
#include <engine/phys/raycast.hpp>
#include <engine/phys/rigid_body.hpp>
#include <engine/phys/shape.hpp>
#include <engine/phys/solver.hpp>
#include <engine/phys/triangle.hpp>

#include <algorithm>
#include <tuple>

using namespace engine;
using namespace engine::phys;
using test::for_random;
using test::rng;

namespace {

obb random_box(rng& r, float spread)
{
    return world_obb(box_shape({r.range(0.2f, 2.0f), r.range(0.2f, 2.0f), r.range(0.2f, 2.0f)}), r.vector(spread), r.rotation());
}

/// A small world stepped the way every demo steps one (8.10, 8.11).
struct little_world
{
    body_world world;
    std::vector<shape> shapes;
    manifold_cache cache;
    constraint_solver solver;
    solver_config cfg;
    contact_material material;
    std::vector<std::tuple<std::uint32_t, std::uint32_t, joint>> joints;

    std::uint32_t add(const rigid_body& b, const shape& s)
    {
        world.add(b);
        shapes.push_back(s);
        return static_cast<std::uint32_t>(shapes.size() - 1);
    }

    void step(float h)
    {
        cfg.restitution_bias = world.gravity() * h;
        world.integrate_velocities(h);
        const auto bodies = world.bodies();
        std::vector<proxy> proxies;
        for (std::size_t i = 0; i < bodies.size(); ++i)
        {
            proxies.push_back({bounds_of(shapes[i], bodies[i].state.position, bodies[i].orientation), static_cast<std::uint32_t>(i)});
        }
        uniform_grid grid;
        grid.build(proxies);
        std::vector<contact_manifold> manifolds;
        std::vector<broadphase_pair> who;
        manifolds.reserve(grid.pairs().size());
        cache.begin_frame();
        for (const broadphase_pair& p : grid.pairs())
        {
            const obb a = world_obb(shapes[p.a], bodies[p.a].state.position, bodies[p.a].orientation);
            const obb b = world_obb(shapes[p.b], bodies[p.b].state.position, bodies[p.b].orientation);
            contact_manifold m = collide_manifold(as_convex(a), as_convex(b));
            if (m.count == 0) { continue; }
            if (const contact_manifold* old = cache.find(pair_key(p.a, p.b))) { carry_impulses(m, *old); }
            manifolds.push_back(m);
            who.push_back(p);
        }
        solver.begin(world.bodies());
        for (std::size_t i = 0; i < manifolds.size(); ++i) { solver.add(who[i].a, who[i].b, manifolds[i], material); }
        for (auto& [a, b, j] : joints) { solver.add(a, b, j); }
        solver.solve(h, cfg);
        for (std::size_t i = 0; i < manifolds.size(); ++i) { cache.store(pair_key(who[i].a, who[i].b), manifolds[i]); }
        cache.end_frame();
        world.integrate_positions(h);
    }
};

} // namespace

TEST(phys, gjk_knows_how_far_apart_two_balls_are)
{
    for_random(1000, [](rng& r) {
        const sphere a{r.vector(5.0f), r.range(0.1f, 2.0f)};
        const sphere b{r.vector(5.0f), r.range(0.1f, 2.0f)};
        const float gap = length(b.centre - a.centre) - a.radius - b.radius;
        const gjk_result g = gjk_distance(as_convex(a), as_convex(b));
        if (gap > 0.01f) { CHECK_NEAR(g.distance, gap, 2e-3f); }
        if (gap < -0.01f) { CHECK(gjk_intersects(as_convex(a), as_convex(b))); }
    });
}

TEST(phys, gjk_and_the_fifteen_axes_agree)
{
    // Two algorithms with nothing in common (8.4, 8.5). Where they differ, one is wrong.
    int touching = 0;
    for_random(1500, [&](rng& r) {
        const obb a = random_box(r, 2.0f);
        const obb b = random_box(r, 2.0f);
        const separation s = collide(a, b);
        if (std::fabs(s.depth) < 1e-3f) { return; }   // a graze may go either way
        const bool hit = gjk_intersects(as_convex(a), as_convex(b));
        CHECK_EQ(hit, overlaps(a, b));
        touching += hit ? 1 : 0;
    });
    CHECK(touching > 200);   // or this compared nothing but misses
}

TEST(phys, epa_finds_the_shortest_way_out)
{
    for_random(400, [](rng& r) {
        const obb a = random_box(r, 0.8f);
        const obb b = random_box(r, 0.8f);
        const separation s = collide(a, b);
        if (s.depth < 0.02f) { return; }
        const gjk_result g = gjk_distance(as_convex(a), as_convex(b));
        CHECK(g.status == gjk_status::intersecting);
        const epa_result e = epa_penetration(as_convex(a), as_convex(b), g.terminal);
        CHECK(e.status == epa_status::proven);
        CHECK_NEAR(e.depth, s.depth, 2e-3f);
        // And it is a way out: push b that far along the normal and they part.
        const obb moved = [&] { obb m = b; m.centre = m.centre + e.normal * (e.depth + 0.01f); return m; }();
        CHECK(!overlaps(a, moved));
    });
}

TEST(phys, the_grid_reports_every_pair_and_no_others)
{
    for_random(150, [](rng& r) {
        std::vector<proxy> all;
        const int n = r.whole(2, 60);
        for (int i = 0; i < n; ++i)
        {
            const vec3 c = r.vector(r.chance(0.1f) ? 60.0f : 6.0f);
            const float s = r.chance(0.1f) ? 8.0f : 0.8f;
            proxy p;
            p.box.expand(c - vec3{r.range(0.01f, s), r.range(0.01f, s), r.range(0.01f, s)});
            p.box.expand(c + vec3{r.range(0.01f, s), r.range(0.01f, s), r.range(0.01f, s)});
            p.index = static_cast<std::uint32_t>(i);
            all.push_back(p);
        }
        std::vector<broadphase_pair> slow;
        brute_force_pairs(all, slow);
        uniform_grid grid;
        grid.build(all);
        std::vector<broadphase_pair> fast(grid.pairs().begin(), grid.pairs().end());
        const auto order = [](const broadphase_pair& x, const broadphase_pair& y) { return std::tie(x.a, x.b) < std::tie(y.a, y.b); };
        std::sort(slow.begin(), slow.end(), order);
        std::sort(fast.begin(), fast.end(), order);
        CHECK_EQ(fast.size(), slow.size());
        CHECK(fast == slow);
    });
}

TEST(phys, no_ray_slips_between_two_triangles)
{
    // 8.14: aim at the shared edge itself, where a rounding error would show. Two mistakes are
    // possible, and the second is easy to forget: a ray that hits neither, and one that hits
    // both, which is a thing counted twice.
    int both = 0;
    for_random(3000, [&](rng& r) {
        const vec3 p = r.vector(3.0f);
        const vec3 q = r.vector(3.0f);
        const vec3 left = r.vector(3.0f);
        const vec3 right = p + q - left;   // on the other side of the edge
        const vec3 across = cross(q - p, left - p);
        if (length(across) < 0.5f) { return; }
        const vec3 aim = p + (q - p) * r.range(0.05f, 0.95f);
        const vec3 from = aim + normalised(across + r.vector(0.3f)) * 5.0f;
        const triangle_ray shot(ray_between(from, aim + (aim - from)));
        const triangle one{p, q, left};
        const triangle two{q, p, right};
        const bool a = raycast(shot, one).hit;
        const bool b = raycast(shot, two).hit;
        CHECK(a || b);
        both += a && b ? 1 : 0;
    });
    CHECK(both <= 3);   // through the edge exactly, to the last bit of a double
}

TEST(phys, a_bounce_conserves_momentum)
{
    for_random(200, [](rng& r) {
        little_world w;
        w.world.set_gravity({0.0f, 0.0f, 0.0f});
        w.material.restitution = r.unit();
        const vec3 half{0.5f, 0.5f, 0.5f};
        const std::uint32_t a = w.add(make_box({-1.5f, r.range(-0.4f, 0.4f), 0.0f}, r.range(0.5f, 20.0f), half), box_shape(half));
        const std::uint32_t b = w.add(make_box({1.5f, 0.0f, r.range(-0.4f, 0.4f)}, r.range(0.5f, 20.0f), half), box_shape(half));
        w.world.bodies()[a].state.velocity = {r.range(2.0f, 6.0f), 0.0f, 0.0f};
        w.world.bodies()[b].state.velocity = {-r.range(2.0f, 6.0f), 0.0f, 0.0f};
        const auto momentum = [&] {
            vec3 p{};
            for (const rigid_body& x : w.world.bodies()) { p = p + x.state.velocity * mass_of(x); }
            return p;
        };
        const auto energy = [&] {
            float e = 0.0f;
            for (const rigid_body& x : w.world.bodies()) { e += kinetic_energy(x); }
            return e;
        };
        const vec3 launched = w.world.bodies()[a].state.velocity;
        const vec3 before = momentum();
        const float start = energy();
        for (int i = 0; i < 90; ++i) { w.step(1.0f / 60.0f); }
        CHECK_NEAR(momentum(), before, 1e-3f * (1.0f + length(before)) + 2e-3f);
        CHECK(energy() <= start * 1.001f);
        CHECK(length(w.world.bodies()[a].state.velocity - launched) > 0.05f);   // or they never met
    });
}

TEST(phys, five_crates_stand)
{
    // FIVE, because that is what 8.10 measured and promised for eight sweeps. Six fall over
    // within eight seconds, and the lesson says so: a test pins the promise, not the hope.
    // More sweeps raise the number. Cutting the step into smaller ones does not (9.6 §8).
    little_world w;
    w.add(make_fixed({0.0f, -0.5f, 0.0f}), box_shape({20.0f, 0.5f, 20.0f}));
    const vec3 half{0.25f, 0.25f, 0.25f};
    for (int i = 0; i < 5; ++i) { w.add(make_box({0.0f, 0.25f + 0.501f * static_cast<float>(i), 0.0f}, 10.0f, half), box_shape(half)); }
    for (int i = 0; i < 600; ++i) { w.step(1.0f / 60.0f); }
    for (int i = 0; i < 5; ++i)
    {
        const rigid_body& b = w.world.bodies()[static_cast<std::size_t>(i + 1)];
        // Each contact may sink by the solver's 5 mm of slop, and the crate above by its own.
        CHECK_NEAR(b.state.position.y, 0.25f + 0.5f * static_cast<float>(i), 0.006f * static_cast<float>(i + 1));
        CHECK(std::fabs(b.state.position.x) < 0.06f && std::fabs(b.state.position.z) < 0.06f);
        CHECK(b.sleeping);
    }
}

TEST(phys, a_thrown_ball_follows_the_parabola)
{
    body_world world;
    world.set_gravity({0.0f, -10.0f, 0.0f});
    rigid_body ball = make_sphere({0.0f, 0.0f, 0.0f}, 1.0f, 0.1f);
    ball.state.velocity = {3.0f, 10.0f, 0.0f};
    world.add(ball);
    for (int i = 0; i < 120; ++i) { world.step(1.0f / 120.0f); }
    const vec3 p = world.bodies()[0].state.position;
    CHECK_NEAR(p.x, 3.0f, 1e-4f);
    // Semi-implicit Euler is out by exactly g·h·t/2 (8.1), and not by anything else.
    CHECK_NEAR(p.y, 10.0f - 5.0f - 10.0f * (1.0f / 120.0f) * 0.5f, 1e-3f);
}

TEST(phys, a_push_off_centre_turns_a_body_the_right_way)
{
    // Push the top of a box to the right (+x) and it turns over to the right: about -z.
    rigid_body b = make_box({0.0f, 0.0f, 0.0f}, 2.0f, {0.5f, 0.5f, 0.5f});
    add_impulse_at(b, {1.0f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f});
    CHECK_NEAR(b.state.velocity, (vec3{0.5f, 0.0f, 0.0f}), 1e-6f);
    // r x J = 0.5 about -z, and a 1 m cube of 2 kg has I = m s²/6 = 1/3.
    CHECK_NEAR(b.angular_velocity, (vec3{0.0f, 0.0f, -1.5f}), 1e-5f);
    // The point that was pushed moves faster than the centre.
    CHECK(point_velocity(b, {0.0f, 0.5f, 0.0f}).x > b.state.velocity.x);
}

TEST(phys, a_bouncy_crate_comes_to_rest)
{
    // 8.9: without a threshold on restitution, gravity's last push is returned for ever.
    little_world w;
    w.material.restitution = 0.5f;
    w.add(make_fixed({0.0f, -0.5f, 0.0f}), box_shape({20.0f, 0.5f, 20.0f}));
    const vec3 half{0.25f, 0.25f, 0.25f};
    w.add(make_box({0.0f, 1.25f, 0.0f}, 5.0f, half), box_shape(half));
    float highest_after = 0.0f;
    bool landed = false;
    for (int i = 0; i < 600; ++i)
    {
        w.step(1.0f / 60.0f);
        const float y = w.world.bodies()[1].state.position.y;
        landed = landed || y < 0.27f;
        if (landed) { highest_after = std::max(highest_after, y); }
    }
    // Half the speed is a quarter of the height: 1 m, then 0.25.
    CHECK_NEAR(highest_after, 0.5f, 0.05f);
    CHECK(w.world.bodies()[1].sleeping);

    // And one that arrives slower than the threshold does not bounce at all, however bouncy.
    little_world soft;
    soft.material.restitution = 1.0f;
    soft.add(make_fixed({0.0f, -0.5f, 0.0f}), box_shape({20.0f, 0.5f, 20.0f}));
    soft.add(make_box({0.0f, 0.27f, 0.0f}, 5.0f, half), box_shape(half));   // 2 cm: 0.63 m/s
    for (int i = 0; i < 20; ++i) { soft.step(1.0f / 60.0f); }
    CHECK_NEAR(soft.world.bodies()[1].state.velocity, (vec3{0.0f, 0.0f, 0.0f}), 0.02f);
}

TEST(phys, a_character_climbs_a_stair_and_is_still_on_the_ground)
{
    std::vector<rigid_body> bodies{make_fixed({0.0f, -0.5f, 0.0f}), make_fixed({3.0f, 0.1f, 0.0f})};
    const std::vector<shape> shapes{box_shape({20.0f, 0.5f, 20.0f}), box_shape({1.5f, 0.1f, 5.0f})};   // a 0.2 m step at x = 1.5
    character_world w;
    w.bodies = bodies;
    w.shapes = shapes;
    // Twice, because two things put a character back on the ground, the step and the snap, and
    // with both switched on either can be broken without anybody noticing.
    for (const float snap : {0.35f, 0.0f})
    {
        character_config cfg;
        cfg.snap_distance = snap;
        character c;
        c.position = {0.0f, 0.92f, 0.0f};
        const float h = 1.0f / 60.0f;
        int in_the_air = 0;
        for (int i = 0; i < 90; ++i)
        {
            move_character(c, {2.0f * h, -0.01f, 0.0f}, h, w, cfg);
            in_the_air += i > 2 && !c.grounded ? 1 : 0;
        }
        CHECK(c.position.x > 2.5f);
        CHECK_NEAR(c.position.y, 0.2f + 0.9f + 0.01f, 0.02f);
        CHECK_EQ(in_the_air, 0);
    }
}

TEST(phys, a_character_at_a_wall_is_standing_still)
{
    // 8.13: its velocity is what it achieved and never what was asked, or its animation runs
    // on the spot and its next jump leaps through the wall.
    std::vector<rigid_body> bodies{make_fixed({0.0f, -0.5f, 0.0f}), make_fixed({2.0f, 1.5f, 0.0f})};
    const std::vector<shape> shapes{box_shape({20.0f, 0.5f, 20.0f}), box_shape({0.5f, 1.5f, 5.0f})};
    character_world w;
    w.bodies = bodies;
    w.shapes = shapes;
    character c;
    c.position = {0.0f, 0.92f, 0.0f};
    const float h = 1.0f / 60.0f;
    for (int i = 0; i < 120; ++i) { move_character(c, {3.0f * h, -0.01f, 0.0f}, h, w, {}); }
    CHECK(c.position.x < 2.0f - 0.5f - 0.3f && c.position.x > 1.1f);
    CHECK_NEAR(c.velocity.x, 0.0f, 0.02f);
}

TEST(phys, the_tree_finds_what_a_search_of_every_triangle_finds)
{
    for_random(40, [](rng& r) {
        std::vector<vec3> corners;
        std::vector<std::uint32_t> index;
        for (int i = 0; i < 150; ++i)
        {
            const vec3 c = r.vector(5.0f);
            for (int k = 0; k < 3; ++k)
            {
                index.push_back(static_cast<std::uint32_t>(corners.size()));
                corners.push_back(c + r.vector(1.0f));
            }
        }
        mesh_collider tree;
        (void)tree.build(corners, std::span<const std::uint32_t>(index));
        for (int shot = 0; shot < 40; ++shot)
        {
            const ray way = ray_between(r.vector(9.0f), r.vector(9.0f));
            const triangle_ray fast(way);
            float nearest = 2.0f;
            for (std::uint32_t t = 0; t < tree.size(); ++t)
            {
                const triangle_hit h = raycast(fast, tree.face(t));
                if (h.hit && h.front) { nearest = std::min(nearest, h.t); }
            }
            const mesh_hit h = tree.raycast(way);
            CHECK_EQ(h.hit(), nearest <= 1.0f);
            if (h.hit()) { CHECK_NEAR(h.t, nearest, 1e-6f); }
        }
    });
}

TEST(phys, a_pendulum_keeps_its_length)
{
    little_world w;
    const std::uint32_t hook = w.add(make_fixed({0.0f, 5.0f, 0.0f}), box_shape({0.05f, 0.05f, 0.05f}));
    const std::uint32_t bob = w.add(make_box({1.0f, 5.0f, 0.0f}, 2.0f, {0.1f, 0.1f, 0.1f}), box_shape({0.1f, 0.1f, 0.1f}));
    w.joints.emplace_back(hook, bob, make_ball_socket(w.world.bodies()[hook], w.world.bodies()[bob], {0.0f, 5.0f, 0.0f}));
    float lowest = 5.0f;
    float across = 1.0f;
    for (int i = 0; i < 120; ++i)
    {
        w.step(1.0f / 60.0f);
        const vec3 p = w.world.bodies()[bob].state.position;
        // A joint is a spring that is very stiff: at the bottom of the swing this one is
        // stretched by a hundredth (8.11).
        CHECK_NEAR(length(p - vec3{0.0f, 5.0f, 0.0f}), 1.0f, 0.015f);
        lowest = std::min(lowest, p.y);
        across = std::min(across, p.x);
    }
    CHECK_NEAR(lowest, 4.0f, 0.02f);
    CHECK(across < -0.8f);   // and it swung over to the other side
}
