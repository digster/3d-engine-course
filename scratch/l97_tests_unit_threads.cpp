// tests/unit/threads.cpp — Lessons 9.3 and 9.4.
//
// A test of threads can only fail by luck: the bad order has to happen while it is looking.
// So each of these does its work many times and without pausing, and CI runs the whole group a
// second time under ThreadSanitizer, which does not need the bad order to happen. It needs
// both accesses to happen, in any order, and notices that nothing kept them apart.
#include "check.hpp"

#include <engine/audio/mixer.hpp>
#include <engine/audio/sound.hpp>
#include <engine/core/denormals.hpp>
#include <engine/core/jobs.hpp>
#include <engine/core/log.hpp>
#include <engine/core/spsc_queue.hpp>
#include <engine/core/thread_owner.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/image.hpp>
#include <engine/phys/query.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace engine;
using test::for_random;
using test::rng;

namespace {

/// Run `body(i)` on `n` threads that start together. (A thread takes a good while to start,
/// and work this short would be over in the first before the second was awake.)
///
/// SDL keeps some memory for each thread, such as its last error. Its own threads give it back,
/// and one that SDL did not make has to do so itself, or it leaks. (AddressSanitizer said so.)
template <class Body>
void together(int n, Body&& body)
{
    std::atomic<int> ready{0};
    std::vector<std::thread> threads;
    for (int i = 0; i < n; ++i)
    {
        threads.emplace_back([&, i] {
            ready.fetch_add(1);
            while (ready.load() < n) { std::this_thread::yield(); }
            body(i);
            SDL_CleanupTLS();
        });
    }
    for (std::thread& t : threads) { t.join(); }
}

/// While one of these exists nothing is printed: for tests whose errors are the point.
class quiet_log
{
public:
    quiet_log()
    {
        SDL_GetLogOutputFunction(&before_, &userdata_);
        SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority, const char*) {}, nullptr);
    }
    ~quiet_log() { SDL_SetLogOutputFunction(before_, userdata_); }
    quiet_log(const quiet_log&) = delete;
    quiet_log& operator=(const quiet_log&) = delete;

private:
    SDL_LogOutputFunction before_ = nullptr;
    void* userdata_ = nullptr;
};

/// Too wide to be written in one go, so that a slot read too early is recognisable.
struct parcel
{
    std::uint32_t number = 0;
    std::uint32_t copies[7] = {};
};

parcel make_parcel(std::uint32_t n)
{
    parcel p;
    p.number = n;
    for (std::uint32_t& c : p.copies) { c = n * 2654435761u; }
    return p;
}

bool intact(const parcel& p)
{
    return std::all_of(std::begin(p.copies), std::end(p.copies), [&](std::uint32_t c) { return c == p.number * 2654435761u; });
}

/// Sixteen different types, for the ids below.
template <int N>
struct component
{
    int value = N;
};

template <int... N>
void ask_for_ids(std::uint32_t* out, std::integer_sequence<int, N...>)
{
    ((out[N] = ecs::component_id_of<component<N>>()), ...);
}

} // namespace

TEST(threads, a_queue_keeps_its_order_and_its_contents)
{
    spsc_queue<parcel> q(64);   // small, so that both ends keep running into each other
    constexpr std::uint32_t k_count = 100000;
    std::uint32_t wrong = 0;
    std::thread consumer([&] {
        for (std::uint32_t n = 0; n < k_count;)
        {
            parcel p;
            if (!q.pop(p))
            {
                std::this_thread::yield();
                continue;
            }
            wrong += p.number != n || !intact(p) ? 1u : 0u;
            ++n;
        }
    });
    for (std::uint32_t n = 0; n < k_count;)
    {
        if (q.push(make_parcel(n))) { ++n; }
        else { std::this_thread::yield(); }   // or a busy machine spends its time on our waiting
    }
    consumer.join();
    CHECK_EQ(wrong, 0u);
}

TEST(threads, a_queue_is_a_queue)
{
    // On one thread, against the standard's: full, empty and wrapped round.
    for_random(50, [](rng& r) {
        spsc_queue<int> q(static_cast<std::size_t>(r.whole(1, 9)));
        std::deque<int> twin;
        for (int i = 0; i < 400; ++i)
        {
            CHECK_EQ(q.room(), q.capacity() - twin.size());
            if (r.chance(0.55f))
            {
                const bool fits = twin.size() < q.capacity();
                CHECK_EQ(q.push(i), fits);
                if (fits) { twin.push_back(i); }
                continue;
            }
            int got = -1;
            CHECK_EQ(q.pop(got), !twin.empty());
            if (!twin.empty())
            {
                CHECK_EQ(got, twin.front());
                twin.pop_front();
            }
        }
    });
}

TEST(threads, component_types_asked_for_at_once_get_different_ids)
{
    // Each thread is the first to ask for some of them. Two types with one id share a pool,
    // and then a position is read as a velocity.
    std::array<std::array<std::uint32_t, 16>, 4> ids{};
    together(4, [&](int i) {
        if (i == 0)
        {
            ask_for_ids(ids[0].data(), std::make_integer_sequence<int, 16>{});
            return;
        }
        ids[static_cast<std::size_t>(i)][0] = i == 1 ? ecs::component_id_of<component<101>>()
                                            : i == 2 ? ecs::component_id_of<component<102>>()
                                                     : ecs::component_id_of<component<103>>();
    });
    std::vector<std::uint32_t> all(ids[0].begin(), ids[0].end());
    for (std::size_t i = 1; i < 4; ++i) { all.push_back(ids[i][0]); }
    std::sort(all.begin(), all.end());
    CHECK(std::adjacent_find(all.begin(), all.end()) == all.end());
}

TEST(threads, a_stopped_sound_is_not_being_read)
{
    // `stop_sound` promises that the samples may be thrown away the moment it returns. So
    // scribble on them, loudly, and listen. (Under ThreadSanitizer the scribbling itself is
    // the test: a write nobody ordered after the mixer's reads.)
    audio::mixer mx;
    audio::mixer_config cfg;
    cfg.freq = 48000;
    cfg.max_voices = 8;
    CHECK(mx.open_offline(cfg));
    std::array<audio::sound, 3> sounds;
    for (audio::sound& s : sounds)
    {
        s.freq = 48000;
        s.channels = 1;
        s.samples.assign(512, 0.1f);
    }
    std::atomic<bool> run{true};
    std::atomic<int> buffers{0};
    std::thread audio_thread([&] {
        std::array<float, 128> out{};
        while (run.load())
        {
            mx.mix_into(out.data(), 64);
            buffers.fetch_add(1);
        }
    });
    rng r(12345);
    std::array<audio::voice_id, 8> held{};
    // Until both have done enough, and not until one has. On a busy machine this loop can be
    // over before the other thread has had a turn, and then it has tested nothing.
    for (int i = 0; i < 6000 || buffers.load() < 200; ++i)
    {
        audio::voice_id& slot = held[static_cast<std::size_t>(r.whole(0, 7))];
        audio::sound& s = sounds[static_cast<std::size_t>(r.whole(0, 2))];
        mx.set_gain(slot, {r.unit(), r.unit()});
        mx.set_pitch(slot, r.range(0.5f, 2.0f));
        if (r.chance(0.3f)) { mx.stop(slot); }
        if (r.chance(0.2f))
        {
            mx.stop_sound(s);
            std::fill(s.samples.begin(), s.samples.end(), 1.0e9f);
            std::fill(s.samples.begin(), s.samples.end(), 0.1f);
        }
        slot = mx.play(s, {.gain = r.unit(), .loops = r.chance(0.5f)});
        mx.update();
    }
    mx.stop_all();
    run = false;
    audio_thread.join();
    CHECK(mx.report().peak <= 8 * 0.1f + 1e-4f);
    CHECK_EQ(mx.report().commands_refused, std::uint64_t{0});

    // And everything asked for was done: one more buffer, and the table is empty.
    std::array<float, 128> out{};
    mx.mix_into(out.data(), 64);
    mx.update();
    CHECK_EQ(mx.report().live_voices, std::size_t{0});
    CHECK(std::all_of(out.begin(), out.end(), [](float v) { return v == 0.0f; }));
}

TEST(threads, a_silent_device_loses_changes_and_never_a_stop)
{
    // Nobody is mixing. Changes of gain pile up and are refused after a while; the starts and
    // the stops must still fit, because nobody will send them again.
    audio::mixer mx;
    audio::mixer_config cfg;
    cfg.freq = 48000;
    cfg.max_voices = 4;
    CHECK(mx.open_offline(cfg));
    audio::sound s;
    s.freq = 48000;
    s.channels = 1;
    s.samples.assign(4096, 0.5f);
    std::array<audio::voice_id, 4> ids{};
    for (audio::voice_id& id : ids) { id = mx.play(s, {.loops = true}); }
    for (int i = 0; i < 1000; ++i) { CHECK(mx.set_gain(ids[0], {0.5f, 0.5f})); }
    CHECK(mx.report().commands_refused > 0);
    CHECK(!mx.play(s).valid());   // the table is full
    for (const audio::voice_id id : ids) { CHECK(mx.stop(id)); }
    mx.update();
    CHECK_EQ(mx.report().live_voices, std::size_t{4});   // stopped, and not let go yet
    std::array<float, 128> out{};
    mx.mix_into(out.data(), 64);
    mx.update();
    CHECK_EQ(mx.report().live_voices, std::size_t{0});
    CHECK(mx.play(s).valid());
}

TEST(threads, questions_may_be_asked_by_everybody)
{
    // 8.14 made every query const, with no scratch hidden in the world. This is what it is for.
    phys::query_world world;
    std::vector<phys::rigid_body> bodies;
    std::vector<phys::shape> shapes;
    rng r(99);
    for (int i = 0; i < 60; ++i)
    {
        bodies.push_back(phys::make_fixed(r.vector(8.0f)));
        shapes.push_back(phys::box_shape({r.range(0.2f, 1.0f), r.range(0.2f, 1.0f), r.range(0.2f, 1.0f)}));
    }
    world.bodies = bodies;
    world.shapes = shapes;
    constexpr std::size_t k_rays = 400;
    std::vector<ray> rays;
    std::vector<phys::query_hit> alone;
    for (std::size_t i = 0; i < k_rays; ++i)
    {
        rays.push_back(ray_between(r.vector(12.0f), r.vector(12.0f)));
        alone.push_back(phys::raycast(world, rays.back()));
    }
    std::atomic<int> different{0};
    together(4, [&](int) {
        for (std::size_t i = 0; i < k_rays; ++i)
        {
            const phys::query_hit h = phys::raycast(world, rays[i]);
            different += h.body != alone[i].body || h.t != alone[i].t ? 1 : 0;
        }
    });
    CHECK_EQ(different.load(), 0);
}

TEST(threads, files_may_be_read_by_everybody)
{
    gltf_scene_data model;
    image_data picture;
    CHECK(load_gltf("assets/lantern.glb", model).ok());
    CHECK(load_image("assets/uv_grid.png", picture).ok());
    const quiet_log hush;
    std::atomic<int> different{0};
    together(4, [&](int i) {
        for (int k = 0; k < 2; ++k)
        {
            gltf_scene_data m;
            image_data p;
            different += load_gltf("assets/lantern.glb", m).ok() && m.primitives.size() == model.primitives.size() ? 0 : 1;
            different += load_image("assets/uv_grid.png", p).ok() && p.pixels == picture.pixels ? 0 : 1;
            image_data none;   // and the errors, which stb keeps in a global of its own
            const std::string missing = "assets/no_such_file_" + std::to_string(i) + ".png";
            different += load_image(missing.c_str(), none).ok() ? 1 : 0;
        }
    });
    CHECK_EQ(different.load(), 0);
}

TEST(threads, a_log_line_is_written_whole)
{
    const auto path = std::filesystem::temp_directory_path() / test::only_ours("engine_tests_threads.log");
    const quiet_log hush;   // into the file and not onto the screen
    CHECK(set_log_file(path.string().c_str()));
    together(4, [](int i) {
        for (int k = 0; k < 50; ++k) { ENGINE_LOG_ERROR(log_core, "thread %d says %d and then stops", i, k); }
    });
    CHECK(set_log_file(nullptr));
    std::ifstream in(path);
    int lines = 0;
    int torn = 0;
    for (std::string line; std::getline(in, line);)
    {
        ++lines;
        torn += line.starts_with("[error] core: thread ") && line.ends_with(" and then stops") ? 0 : 1;
    }
    in.close();
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    CHECK_EQ(lines, 200);
    CHECK_EQ(torn, 0);
}

TEST(threads, an_owner_knows_its_thread)
{
    thread_owner owner;
    CHECK(owner.here());
    bool there = true;
    bool after = false;
    std::thread other([&] { there = owner.here(); owner.take(); after = owner.here(); });
    other.join();
    CHECK(!there);
    CHECK(after);
    CHECK(!owner.here());
}

// ---- Jobs (9.4) --------------------------------------------------------------------------

TEST(threads, a_loop_does_every_index_once)
{
    for_random(60, [](rng& r) {
        job_system jobs(r.whole(1, 6));
        CHECK(jobs.threads() >= 1);
        for (int k = 0; k < 20; ++k)
        {
            const auto count = static_cast<std::size_t>(r.whole(0, 700));
            const auto grain = static_cast<std::size_t>(r.whole(0, 40));   // 0 is taken for 1
            std::vector<int> done(count, 0);
            std::atomic<int> bad{0};
            jobs.parallel_for(count, grain, [&](std::size_t first, std::size_t last) {
                // Cut by the grain, whoever is asking.
                const std::size_t g = std::max<std::size_t>(grain, 1);
                bad += first % g != 0 || last != std::min(first + g, count) || first >= last ? 1 : 0;
                bad += job_system::this_thread() < 0 || job_system::this_thread() >= jobs.threads() ? 1 : 0;
                for (std::size_t i = first; i < last; ++i) { ++done[i]; }
            });
            CHECK_EQ(bad.load(), 0);
            CHECK(std::all_of(done.begin(), done.end(), [](int n) { return n == 1; }));
        }
    });
}

TEST(threads, a_loop_may_be_inside_another)
{
    job_system jobs(4);
    std::array<std::array<int, 50>, 40> done{};
    for (int k = 0; k < 20; ++k)
    {
        jobs.parallel_for(done.size(), 1, [&](std::size_t first, std::size_t last) {
            for (std::size_t i = first; i < last; ++i)
            {
                jobs.parallel_for(done[i].size(), 3, [&](std::size_t f, std::size_t l) {
                    for (std::size_t j = f; j < l; ++j) { ++done[i][j]; }
                });
            }
        });
    }
    CHECK(std::all_of(done.begin(), done.end(), [](const auto& row) { return std::all_of(row.begin(), row.end(), [](int n) { return n == 20; }); }));
}

TEST(threads, a_sum_does_not_depend_on_who_added_it)
{
    // Floats, added in any order, make several sums. In one order they make one.
    rng r(7);
    std::vector<float> numbers(5000);
    for (float& x : numbers) { x = r.range(-1.0f, 1.0f) * std::pow(10.0f, r.range(-4.0f, 4.0f)); }
    const auto add = [&](std::size_t first, std::size_t last) {
        float s = 0.0f;
        for (std::size_t i = first; i < last; ++i) { s += numbers[i]; }
        return s;
    };
    float alone = 0.0f;
    for (std::size_t i = 0; i < numbers.size(); i += 64) { alone += add(i, std::min<std::size_t>(i + 64, numbers.size())); }
    for (int threads = 1; threads <= 5; ++threads)
    {
        job_system jobs(threads);
        for (int k = 0; k < 20; ++k)
        {
            CHECK(jobs.parallel_reduce(numbers.size(), 64, 0.0f, add, [](float a, float b) { return a + b; }) == alone);
        }
    }
}

TEST(threads, jobs_are_done_once_and_can_be_waited_for)
{
    for (int threads = 1; threads <= 4; ++threads)
    {
        std::atomic<int> done{0};
        int after = 0;
        {
            job_system jobs(threads);
            job_group group;
            CHECK(jobs.finished(group));   // of nothing
            for (int i = 0; i < 200; ++i)
            {
                jobs.submit(group, [&] { done.fetch_add(1, std::memory_order_relaxed); });
            }
            jobs.wait(group);
            CHECK(jobs.finished(group));
            CHECK_EQ(done.load(), 200);

            // What a job wrote may be read once its group has finished, and no lock is needed.
            jobs.submit(group, [&] { after = 5; });
            while (!jobs.finished(group)) { std::this_thread::yield(); }
            CHECK_EQ(after, 5);

            // And a job may give out others, in the same group.
            jobs.submit(group, [&] {
                for (int i = 0; i < 50; ++i)
                {
                    jobs.submit(group, [&] { done.fetch_add(1, std::memory_order_relaxed); });
                }
            });
            jobs.wait(group);
            CHECK_EQ(done.load(), 250);
        }
    }
}

TEST(threads, waiting_does_not_start_somebody_elses_work)
{
    // The only worker is busy, and there is a long job behind it in the queue. Waiting for `quick`
    // must do `quick` here and leave the long one alone, or a frame waits for a level to load.
    job_system jobs(2);
    job_group slow;
    job_group quick;
    std::atomic<bool> release{false};
    std::atomic<bool> started{false};
    std::atomic<int> long_job_ran_on{-1};
    jobs.submit(slow, [&] {
        started = true;
        while (!release.load()) { std::this_thread::yield(); }
    });
    while (!started.load()) { std::this_thread::yield(); }
    jobs.submit(slow, [&] { long_job_ran_on = job_system::this_thread(); });
    int done = 0;
    jobs.submit(quick, [&] { ++done; });
    jobs.wait(quick);
    CHECK_EQ(done, 1);
    CHECK_EQ(long_job_ran_on.load(), -1);

    // Nor does a loop need the worker: we do all of it.
    std::atomic<int> pieces{0};
    jobs.parallel_for(100, 1, [&](std::size_t, std::size_t) { pieces.fetch_add(1); });
    CHECK_EQ(pieces.load(), 100);
    release = true;
    jobs.wait(slow);
    CHECK(long_job_ran_on.load() >= 0);
}

TEST(threads, a_job_system_finishes_what_it_was_given)
{
    std::atomic<int> done{0};
    for (int k = 0; k < 50; ++k)
    {
        job_group group;
        {
            job_system jobs(1 + k % 4);
            for (int i = 0; i < 20; ++i)
            {
                jobs.submit(group, [&] { done.fetch_add(1); });
            }
        }
        CHECK_EQ(done.load(), 20 * (k + 1));
    }
}

TEST(threads, very_many_very_short_loops)
{
    // The loop lives on this function's stack, and it is gone the moment `parallel_for` returns.
    // If anybody were still looking at it, this is where it would show.
    job_system jobs(4);
    std::atomic<int> pieces{0};
    for (int k = 0; k < 20000; ++k)
    {
        jobs.parallel_for(static_cast<std::size_t>(2 + k % 7), 1, [&](std::size_t, std::size_t) { pieces.fetch_add(1, std::memory_order_relaxed); });
    }
    int want = 0;
    for (int k = 0; k < 20000; ++k) { want += 2 + k % 7; }
    CHECK_EQ(pieces.load(), want);
}

TEST(threads, an_environment_is_the_same_whoever_bakes_it)
{
    const cube_map sky = make_sky_environment(8, sky_settings{});
    const environment alone = bake_environment(sky, 4, 3, 8);
    job_system jobs(4);
    const environment shared = bake_environment(sky, 4, 3, 8, &jobs);
    CHECK(std::ranges::equal(alone.brdf_lut.texels(), shared.brdf_lut.texels()));
    const auto same = [](const cube_map& a, const cube_map& b, int level) {
        for (int f = 0; f < k_cube_faces; ++f)
        {
            if (!std::ranges::equal(a.face(static_cast<cube_face>(f), level).pixels(), b.face(static_cast<cube_face>(f), level).pixels(),
                                    [](linear_rgb x, linear_rgb y) { return x.r == y.r && x.g == y.g && x.b == y.b; }))
            {
                return false;
            }
        }
        return true;
    };
    CHECK(same(alone.irradiance, shared.irradiance, 0));
    for (int level = 0; level < 3; ++level) { CHECK(same(alone.prefiltered, shared.prefiltered, level)); }
}

TEST(threads, what_a_job_has_captured_dies_with_it)
{
    // It lives in the job itself, 64 bytes of it (9.7), and no destructor runs by itself there.
    const auto witness = std::make_shared<std::atomic<int>>(0);
    {
        job_system jobs(3);
        job_group group;
        for (int i = 0; i < 2000; ++i)
        {
            jobs.submit(group, [witness, i, more = std::array<int, 8>{i}] { witness->fetch_add(more[0] == i ? 1 : 0); });
        }
        jobs.wait(group);
        CHECK_EQ(witness->load(), 2000);
        CHECK_EQ(witness.use_count(), 1l);
    }
    // And with nobody to hand it to, it is done at once.
    job_system alone(1);
    job_group group;
    alone.submit(group, [witness] { witness->store(-1); });
    CHECK_EQ(witness->load(), -1);
    CHECK_EQ(witness.use_count(), 1l);
}

TEST(threads, every_worker_writes_its_own_timeline)
{
    timeline::start();
    std::atomic<int> flushed{0};
    {
        job_system jobs(4);
        jobs.parallel_for(400, 1, [&](std::size_t, std::size_t) {
            SDL_DelayNS(20'000);
            flushed += denormals_are_flushed() ? 1 : 0;   // on whichever thread this is
        });
    }
    timeline::stop();
    CHECK_EQ(flushed.load(), 400);

    std::size_t pieces = 0;
    int workers = 0;
    for (const timeline::lane& l : timeline::lanes())
    {
        for (const timeline::event& e : l.events)
        {
            CHECK(e.end >= e.begin);
            pieces += std::string(e.name) == "piece" ? 1u : 0u;
        }
        workers += l.thread.starts_with("worker ") ? 1 : 0;
        for (std::size_t i = 1; i < l.events.size(); ++i) { CHECK(l.events[i].end >= l.events[i - 1].end); }
    }
    CHECK_EQ(pieces, std::size_t{400});
    CHECK(workers >= 1);
}
