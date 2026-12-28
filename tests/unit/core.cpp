// tests/unit/core.cpp — Lesson 9.2.
//
// Handles, the clock and the ECS keep state, and a law about one call says little about a
// thousand in a row. So: do random things to ours and the same things to a simple version
// that is too slow to ship and too plain to be wrong, and compare after every one.
#include "check.hpp"

#include <engine/core/actions.hpp>
#include <engine/core/denormals.hpp>
#include <engine/core/fixed_step.hpp>
#include <engine/core/pool.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace engine;
using test::for_random;
using test::rng;

TEST(core, a_pool_behaves_like_a_map)
{
    for_random(60, [](rng& r) {
        pool<int> ours;
        std::vector<std::pair<handle<int>, std::optional<int>>> model;   // every handle ever given out
        for (int step = 0; step < 300; ++step)
        {
            if (model.empty() || r.chance(0.55f))
            {
                const int value = r.whole(0, 1000000);
                model.emplace_back(ours.insert(value), value);
            }
            else
            {
                auto& [h, value] = model[static_cast<std::size_t>(r.whole(0, static_cast<int>(model.size()) - 1))];
                CHECK_EQ(ours.remove(h), value.has_value());   // removing twice says so
                value.reset();
            }
        }
        // Every handle, live or stale, says what the model says. A stale one whose slot has
        // been used again is the case the generation number exists for (5.4).
        std::size_t live = 0;
        for (const auto& [h, value] : model)
        {
            const int* p = ours.get(h);
            CHECK_EQ(p != nullptr, value.has_value());
            if (p != nullptr && value) { CHECK_EQ(*p, *value); }
            live += value ? 1u : 0u;
        }
        CHECK_EQ(ours.size(), live);
    });
}

TEST(core, a_null_handle_names_nothing)
{
    pool<int> p;
    (void)p.insert(7);
    CHECK(p.get(handle<int>{}) == nullptr);
    CHECK(!handle<int>{}.valid());
}

TEST(core, the_fixed_step_loses_no_time)
{
    // 1.4: whatever the frames do, steps x h plus what is left over is the time that passed.
    for_random(200, [](rng& r) {
        fixed_step clock(60.0f, 8);
        double fed = 0.0;
        for (int i = 0; i < 400; ++i)
        {
            const float dt = r.range(0.001f, 0.05f);
            fed += static_cast<double>(dt);
            clock.begin_frame(dt);
            while (clock.next_step()) {}
            CHECK(clock.alpha() >= 0.0f && clock.alpha() < 1.0f);
        }
        const double spent = (static_cast<double>(clock.total_steps()) + static_cast<double>(clock.alpha())) * static_cast<double>(clock.h());
        CHECK_NEAR(spent, fed, 2e-3);
        CHECK_NEAR(clock.dropped_seconds(), 0.0f, 0.0f);
    });
}

TEST(core, a_long_stall_is_dropped_and_counted)
{
    fixed_step clock(60.0f, 8);
    clock.begin_frame(5.0f);
    int steps = 0;
    while (clock.next_step()) { ++steps; }
    CHECK_EQ(steps, 8);   // and not three hundred
    CHECK(clock.dropped_seconds() > 4.8f);
}

namespace {

struct health
{
    int points = 0;
};
struct speed
{
    float value = 0.0f;
};

/// Attach it, or change the one that is there: attaching a second is a mistake the registry
/// asserts on (5.8), and this test is about what the registry does when it is used well.
template <typename T>
void put(ecs::registry& world, ecs::entity e, T value)
{
    if (T* have = world.get<T>(e)) { *have = value; }
    else { world.add(e, value); }
}

} // namespace

TEST(core, a_registry_behaves_like_a_table)
{
    for_random(40, [](rng& r) {
        ecs::registry world;
        struct row
        {
            ecs::entity e;
            bool alive = true;
            std::optional<int> points;
            std::optional<float> speed;
        };
        std::vector<row> table;
        for (int step = 0; step < 400; ++step)
        {
            const int what = r.whole(0, 9);
            if (table.empty() || what < 3)
            {
                table.push_back({world.create(), true, {}, {}});
                continue;
            }
            row& x = table[static_cast<std::size_t>(r.whole(0, static_cast<int>(table.size()) - 1))];
            if (what == 3)
            {
                CHECK_EQ(world.destroy(x.e), x.alive);
                x = {x.e, false, {}, {}};
            }
            else if (what < 6 && x.alive)
            {
                x.points = r.whole(0, 99);
                put(world, x.e, health{*x.points});
            }
            else if (what < 8 && x.alive)
            {
                x.speed = r.unit();
                put(world, x.e, speed{*x.speed});
            }
            else if (what == 8)
            {
                CHECK_EQ(world.remove<health>(x.e), x.points.has_value());
                x.points.reset();
            }
        }
        // One at a time...
        std::size_t both = 0;
        std::size_t alive = 0;
        for (const row& x : table)
        {
            CHECK_EQ(world.alive(x.e), x.alive);
            const health* h = world.get<health>(x.e);
            CHECK_EQ(h != nullptr, x.points.has_value());
            if (h != nullptr && x.points) { CHECK_EQ(h->points, *x.points); }
            both += x.points && x.speed ? 1u : 0u;
            alive += x.alive ? 1u : 0u;
        }
        CHECK_EQ(world.size(), alive);
        // ...and all at once: a view is the same question asked the fast way (5.8).
        std::size_t seen = 0;
        world.view<health, speed>().each([&](ecs::entity e, health& h, speed& s) {
            ++seen;
            CHECK(world.get<health>(e) == &h);
            CHECK(world.get<speed>(e) == &s);
        });
        CHECK_EQ(seen, both);
    });
}

TEST(core, nobody_is_their_own_ancestor)
{
    for_random(200, [](rng& r) {
        ecs::registry world;
        ecs::entity e[12];
        int parent_of[12];
        for (int i = 0; i < 12; ++i)
        {
            e[i] = world.create();
            parent_of[i] = -1;
        }
        const auto above = [&](int maybe, int i) {
            for (int k = i; k != -1; k = parent_of[k])
            {
                if (k == maybe) { return true; }
            }
            return false;
        };
        for (int step = 0; step < 60; ++step)
        {
            const int child = r.whole(0, 11);
            const int up = r.whole(0, 11);
            const bool loop = above(child, up);
            CHECK_EQ(ecs::is_ancestor_of(world, e[child], e[up]), loop);   // at or above, so also itself
            const bool made = ecs::set_parent(world, e[child], e[up]) == ecs::parent_status::ok;
            CHECK_EQ(made, !loop);
            if (made) { parent_of[child] = up; }
        }
    });
}

namespace {

/// A keyboard with one key, for `action_map::update`, which asks only for these six things.
struct one_key
{
    bool down = false;
    [[nodiscard]] bool key_down(SDL_Scancode key) const { return down && key == SDL_SCANCODE_SPACE; }
    [[nodiscard]] bool mouse_down(int) const { return false; }
    [[nodiscard]] float mouse_x() const { return 0.0f; }
    [[nodiscard]] float mouse_y() const { return 0.0f; }
    [[nodiscard]] float wheel_x() const { return 0.0f; }
    [[nodiscard]] float wheel_y() const { return 0.0f; }
};

} // namespace

TEST(core, a_press_is_one_frame_long)
{
    for_random(100, [](rng& r) {
        action_map map;
        const action_id jump = map.declare("jump");
        CHECK(map.bind_key(jump, SDL_SCANCODE_SPACE));
        one_key key;
        bool before = false;
        int presses = 0;
        int consumed = 0;
        for (int frame = 0; frame < 200; ++frame)
        {
            key.down = r.chance(0.5f);
            map.update(key);
            CHECK_EQ(map.held(jump), key.down);
            CHECK_EQ(map.pressed(jump), key.down && !before);
            CHECK_EQ(map.released(jump), !key.down && before);
            presses += key.down && !before ? 1 : 0;
            consumed += map.consume_pressed(jump) ? 1 : 0;
            before = key.down;
        }
        CHECK_EQ(consumed, presses);   // a press is never lost and never counted twice (5.10)
    });
}

// ---- What happened when (Lesson 9.6) ------------------------------------------------------------

TEST(core, a_timeline_knows_what_is_inside_what)
{
    const auto spin = [](Uint64 ns) {
        const Uint64 until = SDL_GetTicksNS() + ns;
        while (SDL_GetTicksNS() < until) {}
    };
    timeline::start();
    {
        ENGINE_ZONE("outer");
        spin(300'000);
        for (int i = 0; i < 3; ++i)
        {
            ENGINE_ZONE("inner");
            spin(200'000);
            ENGINE_ZONE("innermost");
            spin(100'000);
        }
    }
    {
        ENGINE_ZONE("after");
        spin(100'000);
    }
    timeline::stop();
    {
        ENGINE_ZONE("too late");
    }

    const auto all = timeline::totals();
    CHECK_EQ(all.size(), std::size_t{4});
    const auto find = [&](const char* name) { return *std::find_if(all.begin(), all.end(), [&](const auto& t) { return std::string(t.name) == name; }); };
    const auto outer = find("outer");
    const auto inner = find("inner");
    CHECK_EQ(inner.count, 3);
    CHECK(outer.whole >= 1'200'000 && inner.whole >= 900'000);
    // Exactly, and not nearly: what an outer zone has for itself is what the inner ones leave.
    CHECK_EQ(outer.self, outer.whole - inner.whole);
    CHECK_EQ(inner.self, inner.whole - find("innermost").whole);
    CHECK_EQ(find("after").self, find("after").whole);
    CHECK(inner.longest >= 300'000 && inner.longest <= inner.whole);
}

TEST(core, a_timeline_that_is_full_says_so)
{
    timeline::start(10);
    for (int i = 0; i < 25; ++i) { ENGINE_ZONE("many"); }
    timeline::stop();
    const auto lanes = timeline::lanes();
    CHECK_EQ(lanes.size(), std::size_t{1});
    CHECK_EQ(lanes[0].events.size(), std::size_t{10});
    CHECK_EQ(lanes[0].lost, std::size_t{15});
    timeline::start();   // and the next recording starts empty
    timeline::stop();
    CHECK(timeline::lanes().empty());
}

TEST(core, denormals_count_as_nothing)
{
    CHECK(denormals_are_flushed());   // the runner has asked for it, as platform::start does
    std::vector<float> fading{1.0e-30f};
    for (int i = 0; i < 40; ++i) { fading.push_back(fading.back() * 0.5f); }
    CHECK_EQ(fading.back(), 0.0f);    // 9e-43 would still have been a number
}
