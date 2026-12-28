// scratch/verify_review.cpp — the defects the December 2026 review found, one
// section each, written to FAIL on the engine as it stood and to pass now.
//
// Build and run, from the repository root, after `cmake --build build`:
//
//   sh scratch/build_verify_review.sh
//
// The review ran the course on Linux for the first time — GCC and Clang, Vulkan
// with validation, the sanitizers, a fuzzer — so every defect here is one that a
// Mac could not show. None of these sections needs a GPU or a display. (The two
// that do, the shaders DXC refused and the GPU programs that hung on exit, are
// checked by CI: it compiles every shader with DXC and runs the programs.)
//
// Lesson 9.2 turns harnesses like this one into a test suite; until then CI runs
// this file as it is.

#include <engine/audio/mixer.hpp>
#include <engine/audio/sound.hpp>
#include <engine/audio/spatial.hpp>
#include <engine/gfx/gpu_device.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok) { ++g_failures; }
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
}

void section(const char* title) { std::printf("\n=== %s ===\n", title); }

/// Somewhere to write fixtures: a directory beside the executable, so nothing lands
/// in the source tree.
std::string g_tmp;

void write_file(const std::string& path, const std::string& text)
{
    if (!SDL_SaveFile(path.c_str(), text.data(), text.size()))
    {
        std::printf("  could not write %s: %s\n", path.c_str(), SDL_GetError());
        ++g_failures;
    }
}

// ===========================================================================
//  §A — a device is asked for only the formats the build wrote
// ===========================================================================
//
// `gpu_device::create` used to offer SPIRV | DXIL | MSL whatever had been built.
// On Windows SDL tries D3D12 before Vulkan and D3D12 needs DXIL, which only a
// shadercross with DXC writes — so with Lesson 4.3's glslc fallback it returned a
// device none of the shaders could run on.

void section_a()
{
    section("A. the shader formats we offer are the ones on disk");

    const SDL_GPUShaderFormat spirv = SDL_GPU_SHADERFORMAT_SPIRV;
    const SDL_GPUShaderFormat dxil = SDL_GPU_SHADERFORMAT_DXIL;
    const SDL_GPUShaderFormat msl = SDL_GPU_SHADERFORMAT_MSL;

    const auto dir_with = [](const char* name, std::initializer_list<const char*> files) {
        const std::string dir = g_tmp + "/" + name;
        SDL_CreateDirectory(dir.c_str());
        for (const char* f : files) { write_file(dir + "/" + f, "x"); }
        return dir;
    };

    const std::string all = dir_with("dxc", {"a.vert.spv", "a.vert.dxil", "a.vert.msl", "a.vert.json"});
    const std::string two = dir_with("glslc", {"a.vert.spv", "a.vert.msl", "a.vert.json"});
    const std::string none = dir_with("empty", {"a.vert.json"});

    check(engine::shader_formats_in(all.c_str()) == (spirv | dxil | msl),
          "a DXC build offers all three");
    check(engine::shader_formats_in(two.c_str()) == (spirv | msl),
          "a glslc build does NOT offer DXIL, so SDL cannot choose D3D12 for it");
    check(engine::shader_formats_in(none.c_str()) == SDL_GPU_SHADERFORMAT_INVALID,
          "reflection JSON alone is not a format");
    check(engine::shader_formats_in((g_tmp + "/missing").c_str()) == SDL_GPU_SHADERFORMAT_INVALID,
          "a directory that is not there offers nothing, and does not fail");
}

// ===========================================================================
//  §B — a spatial voice is never heard at the wrong gain, not even once
// ===========================================================================
//
// `mixer::play_spatial` used to insert the voice at gain 1 and write the spatial
// gain under a SECOND lock. A buffer mixed between the two came out centred and
// at full volume, however far away the emitter was. Both accesses were locked, so
// this is a race condition with no data race: ThreadSanitizer has nothing to say.
//
// The audio thread is a spinning `mix_into`, so that the gap between the locks is
// nearly always hit. In a game the callback runs a hundred times a second and the
// same bug is one click in a very long while, which is why it survived.

void section_b()
{
    section("B. play_spatial never lets a buffer out at the wrong gain");

    using namespace engine::audio;

    mixer mx;
    mixer_config cfg;
    cfg.freq = 48000;
    cfg.buffer_frames = 64;
    cfg.max_voices = 8;
    if (!mx.open_offline(cfg)) { check(false, "open_offline"); return; }

    // DC at 1.0, so the peak of a buffer IS the gain it was mixed at.
    sound s;
    s.freq = 48000;
    s.channels = 1;
    s.samples.assign(4096, 1.0f);

    const listener l;
    emitter e;
    e.position = {3.0f, 0.0f, -20.0f};   // twenty metres off, a little to the right
    const engine::audio::stereo_gain right_gain = spatialise(l, e).gain;
    const float loudest_allowed = std::max(right_gain.left, right_gain.right) + 1e-5f;

    std::atomic<bool> run{true};
    std::atomic<int> loud{0};
    std::atomic<int> heard{0};
    std::thread audio([&] {
        std::vector<float> out(128);
        while (run.load())
        {
            mx.mix_into(out.data(), 64);
            float peak = 0.0f;
            for (float v : out) { peak = std::max(peak, std::abs(v)); }
            if (peak > 0.0f) { ++heard; }
            if (peak > loudest_allowed) { ++loud; }
        }
    });

    for (int i = 0; i < 4000; ++i)
    {
        const voice_id id = mx.play_spatial(s, l, e);
        std::this_thread::sleep_for(std::chrono::microseconds(20));
        mx.stop(id);
        mx.update();
    }
    run = false;
    audio.join();

    std::printf("  the right gain is %.4f; %d buffers held sound, %d were louder than that\n",
                static_cast<double>(std::max(right_gain.left, right_gain.right)),
                heard.load(), loud.load());
    check(heard.load() > 0, "the mixer thread heard the voices (or this test proves nothing)");
    check(loud.load() == 0, "and never one of them louder than its distance allows");
}

}   // namespace

int main()
{
    // The sections provoke errors on purpose; their log lines would bury the report.
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);

    const std::string base = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "verify_review_tmp";
    g_tmp = base;
    SDL_CreateDirectory(g_tmp.c_str());

    section_a();
    section_b();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
