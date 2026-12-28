// tests/unit/core.cpp — Lesson 9.2.
//
// Handles, the clock and the ECS keep state, and a law about one call says little about a
// thousand in a row. So: do random things to ours and the same things to a simple version
// that is too slow to ship and too plain to be wrong, and compare after every one.
#include "check.hpp"

#include <engine/core/actions.hpp>
#include <engine/core/arena.hpp>
#include <engine/core/block_pool.hpp>
#include <engine/core/denormals.hpp>
#include <engine/core/file_watcher.hpp>
#include <engine/core/fixed_step.hpp>
#include <engine/core/input.hpp>
#include <engine/core/log.hpp>
#include <engine/core/poison.hpp>
#include <engine/core/pool.hpp>
#include <engine/core/save_file.hpp>
#include <engine/core/timeline.hpp>
#include <engine/core/user_files.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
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

// ---- Memory of our own (Lesson 9.7) -------------------------------------------------------------

TEST(core, an_arena_never_gives_out_the_same_byte_twice)
{
    for_random(200, [](rng& r) {
        arena a(static_cast<std::size_t>(r.whole(1, 4096)));
        struct piece
        {
            unsigned char* p;
            std::size_t n;
            unsigned char mark;
        };
        for (int frame = 0; frame < 3; ++frame)
        {
            std::vector<piece> pieces;
            for (int i = 0; i < 100; ++i)
            {
                const std::size_t align = std::size_t{1} << r.whole(0, 6);
                const std::size_t n = static_cast<std::size_t>(r.whole(0, 300));
                auto* const p = static_cast<unsigned char*>(a.allocate(n, align));
                CHECK_EQ(reinterpret_cast<std::uintptr_t>(p) % align, std::uintptr_t{0});
                const auto mark = static_cast<unsigned char>(i + 1);
                std::memset(p, mark, n);
                pieces.push_back({p, n, mark});
            }
            // Everything is still what it was, so nothing lies on top of anything else.
            for (const piece& q : pieces)
            {
                CHECK(std::all_of(q.p, q.p + q.n, [&](unsigned char c) { return c == q.mark; }));
            }
            CHECK(a.used() <= a.capacity() && a.used() <= a.most_used());
            a.reset();
            CHECK_EQ(a.used(), std::size_t{0});
            CHECK_EQ(a.block_count(), std::size_t{1});   // however many it took
        }
    });
}

TEST(core, an_arena_that_was_too_small_is_so_once)
{
    arena a(256);
    const auto frame = [&] {
        for (int i = 0; i < 50; ++i) { (void)a.make_array<float>(100); }
    };
    frame();
    CHECK(a.block_count() > 1);
    a.reset();
    const std::size_t held = a.capacity();
    for (int i = 0; i < 10; ++i)
    {
        frame();
        CHECK_EQ(a.block_count(), std::size_t{1});
        a.reset();
    }
    CHECK_EQ(a.capacity(), held);
}

TEST(core, a_scope_gives_back_what_was_taken_in_it)
{
    arena a(128);
    const std::span<int> kept = a.make_array<int>(8);
    CHECK_EQ(kept[7], 0);
    kept[7] = 42;
    const std::size_t before = a.used();
    for (int i = 0; i < 5; ++i)
    {
        const arena_scope outer(a);
        arena_vector<int> v(a);
        for (int k = 0; k < 1000; ++k) { v.push_back(k); }   // it grows, and into other blocks
        {
            const arena_scope inner(a);
            (void)a.make_array<double>(500);
        }
        CHECK_EQ(v[999], 999);
    }
    CHECK_EQ(a.used(), before);
    CHECK_EQ(kept[7], 42);
}

TEST(core, what_was_given_back_is_forbidden)
{
#ifdef ENGINE_ASAN
    // Only the sanitizer's build can say, and CI has one.
    const auto forbidden = [](const void* p) { return __asan_address_is_poisoned(p) != 0; };
#else
    const auto forbidden = [](const void*) { return true; };
#endif
    arena a;
    const std::span<double> old = a.make_array<double>(4);
#ifdef ENGINE_ASAN
    CHECK(!forbidden(&old[3]));
    CHECK(forbidden(&old[3] + 1));   // one past the end is nobody's yet
#endif
    a.reset();
    CHECK(forbidden(&old[0]) && forbidden(&old[3]));

    block_pool<std::pair<double, double>> pool;
    std::pair<double, double>* const p = pool.create(1.0, 2.0);
    pool.destroy(p);
    CHECK(forbidden(&p->second));    // the first half is a link of the free list
}

TEST(core, a_block_pool_uses_its_blocks_again)
{
    for_random(50, [](rng& r) {
        block_pool<std::pair<int, std::shared_ptr<int>>> pool(static_cast<std::size_t>(r.whole(1, 20)));
        const auto witness = std::make_shared<int>(7);
        std::vector<std::pair<int, std::shared_ptr<int>>*> mine;
        std::size_t most = 0;
        for (int i = 0; i < 1000; ++i)
        {
            if (mine.empty() || r.chance(0.55f)) { mine.push_back(pool.create(i, witness)); }
            else
            {
                const std::size_t k = static_cast<std::size_t>(r.whole(0, static_cast<int>(mine.size()) - 1));
                pool.destroy(mine[k]);
                mine[k] = mine.back();
                mine.pop_back();
            }
            most = std::max(most, mine.size());
            CHECK_EQ(pool.living(), mine.size());
            CHECK_EQ(static_cast<std::size_t>(witness.use_count()), mine.size() + 1);   // destroyed, and once
        }
        CHECK(pool.capacity() <= 2 * most + 40);   // twice, for the doubling, and not a thousand
        for (auto* p : mine) { pool.destroy(p); }
        CHECK_EQ(witness.use_count(), 1l);
    });
}

TEST(core, a_warning_is_seen_unless_somebody_turns_it_off)
{
    // Lesson 9.8, December 2026: SDL shows nothing below an error for a category that it does not
    // know, and ours are such. A level full of mistakes was read, reported, and nobody saw it.
    SDL_LogPriority before[log_category_count - log_core];
    for (int c = log_core; c < log_category_count; ++c) { before[c - log_core] = SDL_GetLogPriority(c); }

    char program[] = "program";
    char flag[] = "--log";
    char spec[] = "gfx=quiet";
    char* bare[] = {program};
    char* asked[] = {program, flag, spec};
    SDL_SetLogPriority(log_asset, SDL_LOG_PRIORITY_ERROR);
    CHECK(configure_logging(1, bare));
    CHECK(SDL_GetLogPriority(log_asset) == SDL_LOG_PRIORITY_WARN);
    CHECK(SDL_GetLogPriority(log_gfx) == SDL_LOG_PRIORITY_WARN);
    CHECK(configure_logging(3, asked));
    CHECK(SDL_GetLogPriority(log_asset) == SDL_LOG_PRIORITY_WARN);
    CHECK(SDL_GetLogPriority(log_gfx) > SDL_LOG_PRIORITY_CRITICAL);

    for (int c = log_core; c < log_category_count; ++c) { SDL_SetLogPriority(c, before[c - log_core]); }
}

// ---- Files that change (Lesson 9.9) ---------------------------------------------------------------

TEST(core, a_file_is_reported_when_it_has_come_to_rest)
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / test::only_ours("engine_tests_watch");
    fs::create_directories(dir);
    const std::string path = (dir / "a.txt").string();
    const auto write = [&](const char* text, std::ios::openmode how) { std::ofstream(path, std::ios::binary | how) << text; };
    constexpr Uint64 ms = 1'000'000;

    write("one", std::ios::trunc);
    file_watcher w(250 * ms, 100 * ms);
    w.watch(path);
    w.watch(path);   // twice is once
    w.watch((dir / "not there yet").string());
    CHECK_EQ(w.size(), std::size_t{2});
    Uint64 now = 0;
    int reported = 0;
    const auto run = [&](Uint64 for_ms) {
        for (Uint64 t = 0; t < for_ms; t += 16)
        {
            now += 16 * ms;
            reported += static_cast<int>(w.update(now).size());
        }
    };
    run(2000);
    CHECK_EQ(reported, 0);   // as it was is not a change

    // Somebody writes for half a second, a piece now and a piece then.
    for (int i = 0; i < 10; ++i)
    {
        write("and more ", std::ios::app);
        run(48);
        CHECK_EQ(reported, 0);
    }
    run(400);
    CHECK_EQ(reported, 1);   // once, and only now
    run(2000);
    CHECK_EQ(reported, 1);

    // An older file with another name is moved over it. Its time is before the one we know.
    const std::string other = (dir / "b.txt").string();
    std::ofstream(other, std::ios::binary) << "of the same length as a bit more, or not";
    fs::last_write_time(other, fs::last_write_time(path) - std::chrono::hours(24));
    fs::rename(other, path);
    run(400);
    CHECK_EQ(reported, 2);

    // Gone is not a change that anybody can read, and back again is one.
    fs::remove(path);
    run(1000);
    CHECK_EQ(reported, 2);
    write("again", std::ios::trunc);
    run(400);
    CHECK_EQ(reported, 3);
    std::ofstream(dir / "not there yet") << "now";
    run(400);
    CHECK_EQ(reported, 4);
    std::error_code ignored;
    fs::remove_all(dir, ignored);
}

TEST(core, the_watcher_spreads_its_questions)
{
    file_watcher w(250'000'000, 100'000'000);
    for (int i = 0; i < 100; ++i) { w.watch("nowhere/" + std::to_string(i)); }
    const Uint64 before = w.questions();
    Uint64 now = 0;
    Uint64 most = 0;
    for (int frame = 0; frame < 600; ++frame)   // ten seconds of 60 frames each
    {
        const Uint64 had = w.questions();
        now += 16'666'667;
        (void)w.update(now);
        most = std::max(most, w.questions() - had);
    }
    CHECK_NEAR(static_cast<double>(w.questions() - before), 100.0 * 4.0 * 10.0, 10.0);   // each four times a second
    CHECK(most <= 7);
    // And after a pause of an hour not a million at once.
    (void)w.update(now + 3'600'000'000'000);
    CHECK(w.questions() - before < 4200);
}

// ---- A program on its own (Lesson 9.12) ---------------------------------------------------------------

TEST(core, a_log_line_is_in_the_file_before_the_next_instruction)
{
    // Whoever crashes closes nothing. So read it while it is open. Windows does not let us: SDL opens
    // a file there so that nobody else may read it, and gives every line to the system at once.
#if defined(SDL_PLATFORM_WINDOWS)
    constexpr bool may_look = false;
#else
    constexpr bool may_look = true;
#endif
    const auto path = std::filesystem::temp_directory_path() / test::only_ours("engine_tests_crash.log");
    const auto written = [&] {
        std::ifstream in(path);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const test::quiet_log hush;
    CHECK(set_log_file(path.string().c_str()));
    ENGINE_LOG_ERROR(log_asset, "the reason");
    if (may_look) { CHECK_EQ(written(), std::string("[error] asset: the reason\n")); }
    ENGINE_LOG_ERROR(log_core, "what came of it");
    CHECK_EQ(first_logged_error(), std::string("the reason"));
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "a program");   // SDL's categories have names, too
    CHECK(set_log_file(nullptr));
    CHECK_EQ(written(), std::string("[error] asset: the reason\n[error] core: what came of it\n[error] app: a program\n"));
    CHECK(set_log_file(path.string().c_str()));   // a new file begins without errors
    CHECK(first_logged_error().empty());
    CHECK(set_log_file(nullptr));
    std::filesystem::remove(path);
}

TEST(core, a_program_may_write_to_its_own_directory)
{
    const std::string name = test::only_ours("engine tests \xC3\xA4");
    CHECK(SDL_SetAppMetadata(name.c_str(), "1", "org.engine-course.tests"));
    const std::string dir = user_directory();
    CHECK(!dir.empty() && dir.find(name) != std::string::npos);
    const std::string file = user_file("save.txt");
    CHECK(file.starts_with(dir) && save_file(file.c_str(), "here"));
    std::size_t size = 0;
    void* const back = SDL_LoadFile(file.c_str(), &size);
    CHECK_EQ(size, std::size_t{4});
    SDL_free(back);
    CHECK(SDL_RemovePath(file.c_str()) && SDL_RemovePath(dir.c_str()));
    CHECK(SDL_SetAppMetadata(nullptr, nullptr, nullptr));
}

TEST(core, a_short_tap_is_a_tap)
{
    // Down and up again between two frames, as when a frame takes a tenth of a second (Lesson 9.14).
    input in;
    const auto key = [&](SDL_EventType type, SDL_Scancode which) {
        SDL_Event e{};
        e.type = type;
        e.key.scancode = which;
        in.feed_event(e);
    };
    in.update();
    key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_R);
    key(SDL_EVENT_KEY_UP, SDL_SCANCODE_R);
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.button = SDL_BUTTON_LEFT;
    in.feed_event(click);
    in.update();
    CHECK(in.key_down(SDL_SCANCODE_R) && in.key_pressed(SDL_SCANCODE_R) && !in.key_released(SDL_SCANCODE_R));
    CHECK(in.mouse_down(SDL_BUTTON_LEFT) && in.mouse_pressed(SDL_BUTTON_LEFT) && !in.mouse_down(SDL_BUTTON_RIGHT));
    CHECK(!in.key_down(SDL_SCANCODE_E));
    in.update();   // and it is over
    CHECK(!in.key_down(SDL_SCANCODE_R) && !in.key_pressed(SDL_SCANCODE_R) && in.key_released(SDL_SCANCODE_R));
    CHECK(!in.mouse_down(SDL_BUTTON_LEFT) && in.mouse_released(SDL_BUTTON_LEFT));
    in.update();
    CHECK(!in.key_released(SDL_SCANCODE_R) && !in.mouse_released(SDL_BUTTON_LEFT));
}
