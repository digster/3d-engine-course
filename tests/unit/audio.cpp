// tests/unit/audio.cpp — Lesson 9.2.
#include "check.hpp"

#include <engine/audio/mixer.hpp>
#include <engine/audio/sound.hpp>
#include <engine/audio/spatial.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

using namespace engine;
using namespace engine::audio;
using test::for_random;
using test::rng;

TEST(audio, a_pan_keeps_the_loudness)
{
    // Constant power (7.8): however far to one side, the two channels' squares add to one.
    for (int i = -20; i <= 20; ++i)
    {
        const stereo_gain g = pan_constant_power(static_cast<float>(i) / 20.0f);
        CHECK_NEAR(g.power(), 1.0f, 1e-6f);
        CHECK(i <= 0 || g.right > g.left);
        CHECK(i >= 0 || g.left > g.right);
    }
}

TEST(audio, further_is_never_louder)
{
    for_random(300, [](rng& r) {
        emitter e;
        e.ref_distance = r.range(0.5f, 3.0f);
        e.max_distance = r.range(10.0f, 60.0f);
        e.rolloff = r.range(0.2f, 3.0f);
        for (const falloff law : {falloff::none, falloff::inverse, falloff::linear, falloff::inverse_ranged})
        {
            e.law = law;
            float last = attenuation(e, 0.0f);
            CHECK(last <= 1.0f);
            for (float d = 0.0f; d < 80.0f; d += 0.5f)
            {
                const float now = attenuation(e, d);
                CHECK(now >= 0.0f && now <= last + 1e-6f);
                last = now;
            }
        }
    });
}

TEST(audio, what_is_on_the_right_is_heard_on_the_right)
{
    const listener ear;   // at the origin, looking down -z
    emitter e;
    e.position = {5.0f, 0.0f, -2.0f};
    CHECK(spatialise(ear, e).gain.right > 2.0f * spatialise(ear, e).gain.left);
    e.position.x = -5.0f;
    CHECK(spatialise(ear, e).gain.left > 2.0f * spatialise(ear, e).gain.right);
}

TEST(audio, decibels_there_and_back)
{
    for (float db = -60.0f; db <= 12.0f; db += 1.5f) { CHECK_NEAR(amplitude_to_db(db_to_amplitude(db)), db, 1e-3f); }
    CHECK_NEAR(db_to_amplitude(-6.0205999f), 0.5f, 1e-6f);
}

TEST(audio, a_distant_sound_is_never_heard_close)
{
    // December 2026. `play_spatial` started a voice at full gain and set the right one under a
    // second lock; a buffer mixed between the two was a shout. Both accesses were locked, so
    // no tool objects: this is a race in the LOGIC, and only a test of the answer sees it.
    mixer mx;
    mixer_config cfg;
    cfg.freq = 48000;
    cfg.buffer_frames = 64;
    cfg.max_voices = 8;
    CHECK(mx.open_offline(cfg));
    sound s;   // a constant 1, so that the peak of a buffer IS the gain it was mixed at
    s.freq = 48000;
    s.channels = 1;
    s.samples.assign(4096, 1.0f);
    const listener ear;
    emitter e;
    e.position = {3.0f, 0.0f, -20.0f};
    const stereo_gain right_gain = spatialise(ear, e).gain;
    const float allowed = std::max(right_gain.left, right_gain.right) + 1e-5f;

    std::atomic<bool> run{true};
    std::atomic<int> loud{0};
    std::atomic<int> heard{0};
    std::thread callback([&] {
        float out[128];
        while (run.load())
        {
            mx.mix_into(out, 64);
            float peak = 0.0f;
            for (const float v : out) { peak = std::max(peak, std::fabs(v)); }
            heard += peak > 0.0f ? 1 : 0;
            loud += peak > allowed ? 1 : 0;
        }
    });
    for (int i = 0; i < 1500; ++i)
    {
        const voice_id id = mx.play_spatial(s, ear, e);
        // Not sleep_for: on Windows the shortest sleep is a tick of the clock, 15 ms.
        const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(20);
        while (std::chrono::steady_clock::now() < until) {}
        mx.stop(id);
        mx.update();
    }
    run = false;
    callback.join();
    CHECK(heard.load() > 100);   // or this proves nothing
    CHECK_EQ(loud.load(), 0);
}

TEST(audio, a_sound_is_whole_up_close_and_gone_far_off)
{
    // "Never louder" is true of silence. This pins the two ends (7.8).
    emitter e;
    e.ref_distance = 2.0f;
    e.max_distance = 40.0f;
    CHECK_NEAR(attenuation(e, 2.0f), 1.0f, 1e-6f);
    CHECK_NEAR(attenuation(e, 40.0f), 0.0f, 1e-6f);
    CHECK_NEAR(attenuation(e, 1000.0f), 0.0f, 1e-6f);
}

TEST(audio, a_gain_is_a_gain_wherever_the_sound_is)
{
    sound s;
    s.freq = 48000;
    s.channels = 1;
    s.samples.assign(4096, 1.0f);
    emitter e;
    e.position = {0.0f, 0.0f, -3.0f};
    const auto peak_at = [&](float gain) {
        mixer mx;
        mixer_config cfg;
        cfg.freq = 48000;
        cfg.buffer_frames = 64;
        if (!mx.open_offline(cfg)) { return -1.0f; }
        voice_params p;
        p.gain = gain;
        (void)mx.play_spatial(s, listener{}, e, p);
        float out[128];
        mx.mix_into(out, 64);
        float peak = 0.0f;
        for (const float v : out) { peak = std::max(peak, std::fabs(v)); }
        return peak;
    };
    CHECK(peak_at(1.0f) > 0.05f);
    CHECK_NEAR(peak_at(0.25f), 0.25f * peak_at(1.0f), 1e-5f);
}
