// tests/game/lamplighter.cpp — somebody plays the whole game, many times, before anybody buys it.
//
// Lesson 9.14. The rules know no window, so these play Lamplighter from the beginning to the end. The most important
// one is the first: that the level can be won. A crate too many before a door, a lantern ten centimetres further
// away, a step that is a little higher: each is one number in a file, and nobody notices until a player is stuck.
#include "../unit/check.hpp"

#include <game.hpp>

#include <engine/ecs/name.hpp>
#include <engine/gfx/light.hpp>

#include <cmath>
#include <vector>

using namespace engine;
using lamplighter::balance;
using lamplighter::controls;
using lamplighter::game;
using lamplighter::happening;
using lamplighter::heard;
using lamplighter::phase;
using lamplighter::pilot;

namespace {

constexpr float k_h = 1.0f / 60.0f;

struct table
{
    asset_store assets{search_path{}};
    game g;
    explicit table(const balance& b = {})
        : g(prepared(assets), b)
    {
        CHECK(g.load("lamplighter.scene"));
    }

private:
    static asset_store& prepared(asset_store& a)
    {
        a.paths().add_root("assets");
        return a;
    }
};

struct outcome
{
    float seconds = 0.0f;
    float lowest = 1.0f;
    int steps = 0;
    int won = 0;
    int lost = 0;
    int lit = 0;
    float walked = 0.0f;
    vec3 at{};
};

/// Let the pilot play until it is over.
outcome play(game& g, float at_most = 120.0f)
{
    outcome o;
    pilot p;
    vec3 before = g.player();
    for (float t = 0.0f; t < at_most && g.now() != phase::won && g.now() != phase::lost; t += k_h)
    {
        g.step(p.next(g), k_h);
        o.lowest = std::fmin(o.lowest, g.flame());
        for (const happening& h : g.heard_now())
        {
            o.steps += h.what == heard::step ? 1 : 0;
            o.won += h.what == heard::won ? 1 : 0;
            o.lost += h.what == heard::lost ? 1 : 0;
            o.lit += h.what == heard::lit ? 1 : 0;
        }
        o.walked += length(g.player() - before);
        before = g.player();
    }
    o.seconds = g.seconds();
    o.at = g.player();
    return o;
}

} // namespace

TEST(game, the_level_can_be_won)
{
    table t;
    CHECK_EQ(t.g.lanterns(), 7);
    CHECK(t.g.way().size() >= 7);
    const outcome o = play(t.g);
    CHECK(t.g.now() == phase::won);
    CHECK_EQ(t.g.lit(), 7);
    CHECK_EQ(o.lit, 7);
    CHECK(o.won == 1 && o.lost == 0);
    // Walking, not running, and by somebody who knows the way. So there must be plenty left for who does not.
    CHECK(o.lowest > 0.5f);
    // One hears as many steps as somebody takes: about 75 cm each.
    CHECK_NEAR(static_cast<float>(o.steps), o.walked / 0.75f, 0.35f * o.walked / 0.75f);
}

TEST(game, twice_the_same_is_the_same)
{
    table t;
    const outcome first = play(t.g);
    CHECK(t.g.again());
    CHECK(t.g.now() == phase::waiting && t.g.lit() == 0 && t.g.flame() == 1.0f && t.g.seconds() == 0.0f);
    const outcome second = play(t.g);
    CHECK_EQ(first.seconds, second.seconds);
    CHECK(first.at.x == second.at.x && first.at.y == second.at.y && first.at.z == second.at.z);   // to the last bit
    // And how many pictures are drawn in between is nobody's business.
    table slow;
    pilot p;
    int i = 0;
    while (slow.g.now() != phase::won && i < 7200)
    {
        slow.g.step(p.next(slow.g), k_h);
        if (++i % 3 == 0) { slow.g.place(0.4f, nullptr); }
    }
    CHECK_EQ(slow.g.seconds(), first.seconds);
}

TEST(game, nothing_burns_before_one_has_moved)
{
    table t;
    for (int i = 0; i < 600; ++i) { t.g.step({}, k_h); }
    CHECK(t.g.now() == phase::waiting && t.g.flame() == 1.0f);
    t.g.step({.wish = {0.0f, 0.0f, 3.0f}}, k_h);
    CHECK(t.g.now() == phase::playing);
}

TEST(game, who_stands_about_is_left_in_the_dark)
{
    table t;
    int lost = 0;
    int i = 0;
    for (; i < 3000 && t.g.now() != phase::lost; ++i)
    {
        t.g.step({.wish = {0.0f, 0.0f, i < 10 ? 1.0f : 0.0f}}, k_h);
        for (const happening& h : t.g.heard_now()) { lost += h.what == heard::lost ? 1 : 0; }
    }
    CHECK_NEAR(static_cast<float>(i) * k_h, t.g.rules().flame_seconds, 0.05f);
    CHECK_EQ(lost, 1);
    const vec3 here = t.g.player();
    for (int k = 0; k < 60; ++k) { t.g.step({.wish = {5.0f, 0.0f, 0.0f}}, k_h); }
    CHECK_NEAR(length(t.g.player() - here), 0.0f, 0.05f);   // it is over, and nobody walks on
}

TEST(game, no_light_through_a_wall)
{
    // The lantern in the house stands 1.4 metres from somebody who is outside, behind the wall.
    table t;
    const auto stand = [&](vec3 at, float seconds) {
        t.g.physics().put_walker(0, at);
        for (float s = 0.0f; s < seconds; s += k_h) { t.g.step({.wish = {0.0f, 0.0f, 0.11f}}, k_h); }
        return t.g.lit();
    };
    CHECK_EQ(stand({-7.85f, 0.1f, -6.3f}, 1.0f), 0);
    CHECK_EQ(stand({-5.0f, 0.15f, -6.3f}, 1.0f), 1);
    // Nor from below: the one on the landing is two metres higher.
    CHECK_EQ(stand({6.6f, 0.1f, -6.2f}, 1.0f), 1);
    CHECK_EQ(stand({6.6f, 2.3f, -6.2f}, 1.0f), 2);
}

TEST(game, whatever_somebody_does_the_world_holds)
{
    // Ten people who press everything. Nobody falls through the floor, or off the edge, or into a number that is none.
    table t(balance{.flame_seconds = 1.0e6f});
    for (Uint32 who = 0; who < 10; ++who)
    {
        test::rng r{who + 1};
        CHECK(t.g.again());
        controls c;
        for (int i = 0; i < 1800; ++i)
        {
            if (i % 20 == 0) { c = {.wish = {r.range(-9.0f, 9.0f), 0.0f, r.range(-9.0f, 9.0f)}, .jump = r.range(0.0f, 1.0f) < 0.4f}; }
            t.g.step(c, k_h);
            const vec3 p = t.g.player();
            if (!(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) && p.y > -2.0f && p.y < 12.0f && std::fabs(p.x) < 21.5f && std::fabs(p.z) < 21.5f))
            {
                CHECK_NEAR(p, (vec3{}), 21.0);
                break;
            }
        }
    }
}

TEST(game, a_light_is_as_bright_as_its_flame)
{
    table t;
    const ecs::entity me = ecs::find_named(t.g.world(), "player");
    const ecs::entity fountain = ecs::find_named(t.g.world(), "fountain");
    const auto bright = [&](ecs::entity e) {
        t.g.place(1.0f, nullptr);
        return t.g.world().get<local_light>(e)->intensity;
    };
    CHECK_EQ(bright(fountain), 0.0f);
    const float full = bright(me);
    pilot p;
    while (t.g.lit() == 0) { t.g.step(p.next(t.g), k_h); }
    for (int i = 0; i < 90; ++i) { t.g.step({}, k_h); }
    CHECK(bright(fountain) > 5.0f);
    while (t.g.flame() > 0.05f) { t.g.step({}, k_h); }
    CHECK(bright(me) < 0.3f * full && bright(me) > 0.0f);
}
