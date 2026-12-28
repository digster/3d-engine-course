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

#include <engine/gfx/gpu_device.hpp>

#include <SDL3/SDL.h>

#include <cstdio>
#include <string>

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

}   // namespace

int main()
{
    // The sections provoke errors on purpose; their log lines would bury the report.
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);

    const std::string base = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "verify_review_tmp";
    g_tmp = base;
    SDL_CreateDirectory(g_tmp.c_str());

    section_a();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
