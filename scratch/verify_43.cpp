// scratch/verify_43.cpp — the numeric harness behind Lesson 4.3.
//
//   A. WHAT THE TOOLCHAIN PRODUCED. The four shaders, in every format this
//      machine can emit, with sizes — the answer to "what did my HLSL become".
//   B. THE REFLECTION IS THE ANSWER. shadercross's counts against hand-counting
//      the HLSL, for all four shaders.
//   C. LOADING. Every shader onto the real device, through gpu_shader.
//   D. THE ENTRY POINT. What happens when you pass "main" to an MSL shader —
//      the rename SPIRV-Cross performs, measured rather than described.
//   E. THE COUNTS. What SDL does when they are wrong: too low, and too high.
//   F. ENUM PARITY. shader_stage against SDL_GPUShaderStage.
//   G. THE PARSER. parse_shader_reflection against inputs it must refuse.
//   H. WHAT LOADING COSTS. SDL_CreateGPUShader, timed — the part of the
//      toolchain that offline precompilation does not remove.
//
// Build (from the repository root, after `cmake --build build`):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_43.cpp src/gfx/gpu_device.cpp src/gfx/gpu_shader.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_43
//
// Run it from the directory holding `shaders/` — i.e. `build/`, or anywhere the
// compiled shaders sit beside the binary.

#include "gfx/gpu_device.hpp"
#include "gfx/gpu_shader.hpp"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

struct shader_spec
{
    const char* name;
    engine::shader_stage stage;
    // What a careful reader counts BY HAND from the HLSL source.
    engine::shader_resources by_hand;
};

const shader_spec k_shaders[] = {
    {"triangle.vert", engine::shader_stage::vertex,   {0, 0, 0, 0}},
    {"triangle.frag", engine::shader_stage::fragment, {0, 0, 0, 0}},
    {"textured.vert", engine::shader_stage::vertex,   {0, 0, 0, 1}},
    {"textured.frag", engine::shader_stage::fragment, {1, 0, 0, 1}},
};

/// Read a whole file beside the executable, or return an empty string.
std::string read_shader_file(const std::string& relative)
{
    const std::string path = engine::shader_path(relative.c_str());
    std::size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (data == nullptr) { return {}; }
    std::string out(static_cast<const char*>(data), size);
    SDL_free(data);
    return out;
}

// ============================================================================
// A. WHAT THE TOOLCHAIN PRODUCED
// ============================================================================

void section_a()
{
    std::printf("\n=== A. What the toolchain produced ===\n");
    std::printf("  %-16s %-8s %-8s %-8s %-8s\n", "shader", "hlsl", "spv", "msl", "json");

    const char* formats[] = {"spv", "msl", "dxil", "json"};
    int present[4] = {0, 0, 0, 0};

    for (const shader_spec& s : k_shaders)
    {
        std::size_t sizes[4] = {0, 0, 0, 0};
        for (int i = 0; i < 4; ++i)
        {
            const std::string body = read_shader_file(std::string(s.name) + "." + formats[i]);
            sizes[i] = body.size();
            if (!body.empty()) { ++present[i]; }
        }

        // The HLSL is a source file, not a build output, so it is read from the
        // source tree rather than from beside the binary.
        std::size_t hlsl_size = 0;
        for (const char* prefix : {"shaders/", "../shaders/"})
        {
            const std::string p = std::string(prefix) + s.name + ".hlsl";
            std::size_t sz = 0;
            void* d = SDL_LoadFile(p.c_str(), &sz);
            if (d != nullptr) { hlsl_size = sz; SDL_free(d); break; }
        }

        std::printf("  %-16s %-8zu %-8zu %-8zu %-8zu\n",
                    s.name, hlsl_size, sizes[0], sizes[1], sizes[3]);
    }

    std::printf("\n  formats present: spv %d/4, msl %d/4, dxil %d/4, json %d/4\n",
                present[0], present[1], present[2], present[3]);
    if (present[2] == 0)
    {
        std::printf("  NOTE: no DXIL on this machine. DXIL needs DirectXShaderCompiler, which\n"
                    "        this shadercross build does not have. Not a failure — a fact to\n"
                    "        know before promising a D3D12 build.\n");
    }

    check(present[3] == 4, "every shader has a reflection file — SDL's counts come from somewhere");
    check(present[0] == 4 || present[1] == 4,
          "at least one loadable format was produced for every shader");
}

// ============================================================================
// B. THE REFLECTION IS THE ANSWER
// ============================================================================

void section_b()
{
    std::printf("\n=== B. Reflection against hand-counting ===\n");
    std::printf("  %-16s %-22s %-22s\n", "shader", "shadercross says", "counted by hand");

    for (const shader_spec& s : k_shaders)
    {
        const std::string json = read_shader_file(std::string(s.name) + ".json");
        engine::shader_resources got;
        const bool parsed = engine::parse_shader_reflection(json, got);
        if (!parsed)
        {
            check(false, "reflection parsed");
            continue;
        }

        char a[64];
        char b[64];
        std::snprintf(a, sizeof(a), "smp %u tex %u buf %u uni %u",
                      got.samplers, got.storage_textures,
                      got.storage_buffers, got.uniform_buffers);
        std::snprintf(b, sizeof(b), "smp %u tex %u buf %u uni %u",
                      s.by_hand.samplers, s.by_hand.storage_textures,
                      s.by_hand.storage_buffers, s.by_hand.uniform_buffers);
        std::printf("  %-16s %-22s %-22s %s\n", s.name, a, b,
                    std::strcmp(a, b) == 0 ? "" : "  <- DISAGREE");

        check(std::strcmp(a, b) == 0, "reflection agrees with the source, read by hand");
    }

    std::printf("\n  The agreement is the point, and so is the reason to use the file anyway:\n"
                "  hand-counting is right until somebody edits the shader, and SDL_gpu.h's FAQ\n"
                "  names wrong counts as the commonest cause of a shader that does not work.\n");
}

// ============================================================================
// C. LOADING
// ============================================================================

void section_c(engine::gpu_device& gpu)
{
    std::printf("\n=== C. Loading onto the device ===\n");

    const engine::shader_target target = engine::choose_shader_target(gpu.report().granted);
    std::printf("  device grants     : ");
    for (Uint32 bit = 1; bit <= SDL_GPU_SHADERFORMAT_METALLIB; bit <<= 1)
    {
        if ((gpu.report().granted & bit) != 0u)
        {
            std::printf("%s ", engine::name_of(static_cast<SDL_GPUShaderFormat>(bit)));
        }
    }
    std::printf("\n  we will load      : %s (.%s), entry point \"%s\"\n",
                engine::name_of(target.format), target.extension, target.entrypoint);

    check(target.ok(), "a format this device accepts, that our build emits");

    for (const shader_spec& s : k_shaders)
    {
        engine::gpu_shader shader;
        const bool ok = shader.load(gpu, s.name, s.stage);
        std::printf("  %-16s %s  %zu bytes  smp %u uni %u\n", s.name,
                    ok ? "loaded" : "FAILED", shader.code_bytes(),
                    shader.resources().samplers, shader.resources().uniform_buffers);
        check(ok, "created on the device");
    }
    std::printf("  (all four released by their destructors on the way out of this scope)\n");
}

// ============================================================================
// D. THE ENTRY POINT
// ============================================================================

/// Create a shader by hand, so the entry point can be varied. Returns whether
/// SDL accepted it.
bool try_entrypoint(engine::gpu_device& gpu, const shader_spec& s,
                    const engine::shader_target& target, const char* entrypoint)
{
    const std::string code = read_shader_file(std::string(s.name) + "." + target.extension);
    if (code.empty()) { return false; }

    SDL_GPUShaderCreateInfo info{};
    info.code_size = code.size();
    info.code = reinterpret_cast<const Uint8*>(code.data());
    info.entrypoint = entrypoint;
    info.format = target.format;
    info.stage = (s.stage == engine::shader_stage::vertex) ? SDL_GPU_SHADERSTAGE_VERTEX
                                                           : SDL_GPU_SHADERSTAGE_FRAGMENT;

    SDL_GPUShader* sh = SDL_CreateGPUShader(gpu.handle(), &info);
    if (sh == nullptr) { return false; }
    SDL_ReleaseGPUShader(gpu.handle(), sh);
    return true;
}

void section_d(engine::gpu_device& gpu)
{
    std::printf("\n=== D. The entry point SPIRV-Cross renamed ===\n");

    const engine::shader_target target = engine::choose_shader_target(gpu.report().granted);
    const shader_spec& s = k_shaders[0];   // triangle.vert, no resources to confuse it

    // What the HLSL actually says.
    std::printf("  the HLSL declares : Output main(Input input)\n");

    // What the compiled artefact says. Look for the entry point in the text of
    // the MSL, which is readable source rather than a binary.
    const std::string body = read_shader_file(std::string(s.name) + "." + target.extension);
    if (target.format == SDL_GPU_SHADERFORMAT_MSL)
    {
        const bool has_main0 = body.find("main0(") != std::string::npos;
        std::printf("  the MSL declares  : %s\n",
                    has_main0 ? "vertex main0_out main0(...)" : "(no main0 found)");
        check(has_main0, "SPIRV-Cross renamed main to main0 — `main` is reserved in MSL");
    }

    const bool with_correct = try_entrypoint(gpu, s, target, target.entrypoint);
    const bool with_main = try_entrypoint(gpu, s, target, "main");
    const bool with_nonsense = try_entrypoint(gpu, s, target, "not_a_function");

    std::printf("  entrypoint \"%s\"%*s-> %s\n", target.entrypoint,
                static_cast<int>(14 - std::strlen(target.entrypoint)), "",
                with_correct ? "created" : "REFUSED");
    std::printf("  entrypoint \"main\"          -> %s\n", with_main ? "created" : "REFUSED");
    std::printf("  entrypoint \"not_a_function\"-> %s\n", with_nonsense ? "created" : "REFUSED");

    check(with_correct, "the entry point our loader uses works");

    if (with_main && target.format == SDL_GPU_SHADERFORMAT_MSL)
    {
        std::printf("  NOTE: \"main\" was ACCEPTED here even though the function is called main0.\n"
                    "        Creation does not validate the name on this backend, so the mistake\n"
                    "        survives until something tries to run the shader. Worse, not better.\n");
    }
}

// ============================================================================
// E. THE COUNTS
// ============================================================================

bool try_counts(engine::gpu_device& gpu, const shader_spec& s,
                const engine::shader_target& target, engine::shader_resources counts)
{
    const std::string code = read_shader_file(std::string(s.name) + "." + target.extension);
    if (code.empty()) { return false; }

    SDL_GPUShaderCreateInfo info{};
    info.code_size = code.size();
    info.code = reinterpret_cast<const Uint8*>(code.data());
    info.entrypoint = target.entrypoint;
    info.format = target.format;
    info.stage = (s.stage == engine::shader_stage::vertex) ? SDL_GPU_SHADERSTAGE_VERTEX
                                                           : SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = counts.samplers;
    info.num_storage_textures = counts.storage_textures;
    info.num_storage_buffers = counts.storage_buffers;
    info.num_uniform_buffers = counts.uniform_buffers;

    SDL_GPUShader* sh = SDL_CreateGPUShader(gpu.handle(), &info);
    if (sh == nullptr) { return false; }
    SDL_ReleaseGPUShader(gpu.handle(), sh);
    return true;
}

void section_e(engine::gpu_device& gpu)
{
    std::printf("\n=== E. What SDL does about wrong counts ===\n");

    const engine::shader_target target = engine::choose_shader_target(gpu.report().granted);
    const shader_spec& s = k_shaders[3];   // textured.frag: 1 sampler, 1 uniform buffer

    struct trial { const char* what; engine::shader_resources counts; };
    const trial trials[] = {
        {"correct        (smp 1, uni 1)", {1, 0, 0, 1}},
        {"too low        (smp 0, uni 0)", {0, 0, 0, 0}},
        {"too high       (smp 4, uni 4)", {4, 0, 0, 4}},
        {"absurd         (smp 99, uni 99)", {99, 0, 0, 99}},
    };

    for (const trial& t : trials)
    {
        const bool created = try_counts(gpu, s, target, t.counts);
        std::printf("  %-32s -> %s\n", t.what, created ? "created" : "REFUSED");
    }

    check(try_counts(gpu, s, target, {1, 0, 0, 1}), "the correct counts create a shader");

    std::printf("\n  Read that table carefully. If the wrong counts were REFUSED, SDL caught the\n"
                "  mistake for you. If they were CREATED, nothing is checked here and the damage\n"
                "  appears later — at binding time, or as a shader reading a slot nobody filled.\n"
                "  Either way the fix is the same: take the numbers from the reflection file.\n");
}

// ============================================================================
// F. ENUM PARITY
// ============================================================================

void section_f()
{
    std::printf("\n=== F. Enum parity ===\n");
    check(static_cast<int>(engine::shader_stage::vertex) == SDL_GPU_SHADERSTAGE_VERTEX,
          "engine::shader_stage::vertex == SDL_GPU_SHADERSTAGE_VERTEX");
    check(static_cast<int>(engine::shader_stage::fragment) == SDL_GPU_SHADERSTAGE_FRAGMENT,
          "engine::shader_stage::fragment == SDL_GPU_SHADERSTAGE_FRAGMENT");
}

// ============================================================================
// G. THE PARSER
// ============================================================================

void section_g()
{
    std::printf("\n=== G. The reflection scanner, and what it refuses ===\n");

    engine::shader_resources r;

    const char* good = R"({ "samplers": 1, "storage_textures": 0, "storage_buffers": 0,
                            "uniform_buffers": 2, "inputs": [] })";
    check(engine::parse_shader_reflection(good, r) && r.samplers == 1 && r.uniform_buffers == 2,
          "reads all four counts from a well-formed file");

    // Whitespace and key order must not matter — shadercross is free to change
    // its formatting, and a scanner that depends on layout is a time bomb.
    const char* reordered = R"({"uniform_buffers":7,"storage_buffers":0,
                                "storage_textures":3,"samplers":5})";
    check(engine::parse_shader_reflection(reordered, r)
              && r.samplers == 5 && r.storage_textures == 3 && r.uniform_buffers == 7,
          "key order and whitespace do not matter");

    const char* missing = R"({ "samplers": 1, "storage_textures": 0, "uniform_buffers": 1 })";
    check(!engine::parse_shader_reflection(missing, r),
          "REFUSES a file missing a key rather than assuming zero");

    const char* not_a_number = R"({ "samplers": "one", "storage_textures": 0,
                                    "storage_buffers": 0, "uniform_buffers": 0 })";
    check(!engine::parse_shader_reflection(not_a_number, r),
          "refuses a non-numeric value");

    check(!engine::parse_shader_reflection("", r), "refuses an empty file");

    // The substring trap the quoting exists to avoid: a key that CONTAINS
    // another key's name must not satisfy the search for it.
    const char* trap = R"({ "num_samplers": 9, "storage_textures": 0,
                            "storage_buffers": 0, "uniform_buffers": 0 })";
    check(!engine::parse_shader_reflection(trap, r),
          "\"num_samplers\" does not satisfy the search for \"samplers\"");
}

// ============================================================================
// H. WHAT LOADING COSTS AT RUNTIME
// ============================================================================
//
// Offline precompilation removes the HLSL compiler from the shipped program. It
// does NOT remove the driver's own work: the MSL we hand over is still source
// text that Metal compiles. This measures the part that survives.

void section_h(engine::gpu_device& gpu)
{
    std::printf("\n=== H. What SDL_CreateGPUShader costs ===\n");

    const engine::shader_target target = engine::choose_shader_target(gpu.report().granted);
    std::printf("  %-16s %-10s %-12s %-12s\n", "shader", "bytes", "first (ms)", "repeat (ms)");

    // THE METHODOLOGY MATTERS MORE THAN THE NUMBER HERE, and the first draft of
    // this section got it wrong in exactly the way Lesson 4.2 warned about.
    // Taking the minimum of eight identical creations reported 0.005 ms — five
    // microseconds to compile a shader, which cannot be true. It was measuring
    // the driver's cache, by construction. So: report the FIRST creation, which
    // is the one a program actually pays, and the repeat beside it, because the
    // gap between them is the cache and is worth seeing.
    double total_first = 0.0;
    for (const shader_spec& s : k_shaders)
    {
        const std::string code = read_shader_file(std::string(s.name) + "." + target.extension);
        if (code.empty()) { continue; }

        const std::string json = read_shader_file(std::string(s.name) + ".json");
        engine::shader_resources r;
        if (!engine::parse_shader_reflection(json, r)) { continue; }

        SDL_GPUShaderCreateInfo info{};
        info.code_size = code.size();
        info.code = reinterpret_cast<const Uint8*>(code.data());
        info.entrypoint = target.entrypoint;
        info.format = target.format;
        info.stage = (s.stage == engine::shader_stage::vertex) ? SDL_GPU_SHADERSTAGE_VERTEX
                                                               : SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.num_samplers = r.samplers;
        info.num_storage_textures = r.storage_textures;
        info.num_storage_buffers = r.storage_buffers;
        info.num_uniform_buffers = r.uniform_buffers;

        const auto create_once = [&]() -> double
        {
            const Uint64 t0 = SDL_GetPerformanceCounter();
            SDL_GPUShader* sh = SDL_CreateGPUShader(gpu.handle(), &info);
            const Uint64 t1 = SDL_GetPerformanceCounter();
            if (sh == nullptr) { return -1.0; }
            SDL_ReleaseGPUShader(gpu.handle(), sh);
            return 1000.0 * static_cast<double>(t1 - t0)
                 / static_cast<double>(SDL_GetPerformanceFrequency());
        };

        const double first = create_once();
        double repeat = 1e30;
        for (int i = 0; i < 8; ++i)
        {
            const double ms = create_once();
            if (ms >= 0.0 && ms < repeat) { repeat = ms; }
        }

        total_first += first;
        std::printf("  %-16s %-10zu %-12.3f %-12.3f\n", s.name, code.size(), first, repeat);
    }

    std::printf("  %-16s %-10s %-12.3f\n", "all four, cold", "", total_first);
    std::printf("\n  READ THAT AND DISBELIEVE IT. Eight microseconds cannot include compiling\n"
                "  %s into machine code, and the cold and repeat columns are the same, so it\n"
                "  is not a cache either. SDL_CreateGPUShader is evidently NOT where the\n"
                "  compile happens.\n"
                "\n  The prediction, for Lesson 4.4 to check: it happens at PIPELINE creation,\n"
                "  because only there does the driver know the target formats, the blend state\n"
                "  and the vertex layout that the machine code must be specialised to. That is\n"
                "  what Lesson 4.1 measured as the real reason pipeline objects exist, and what\n"
                "  SDL_gpu.h means by calling them \"precalculated rendering state\".\n",
                engine::name_of(target.format));

    check(total_first < 1000.0,
          "creating every shader in the program is a startup cost, not a frame cost");
}

} // namespace

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_43 — the shader toolchain, measured\n");
    std::printf("SDL %d.%d.%d\n",
                SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MICRO(SDL_GetVersion()));

    section_a();
    section_b();

    // A device with NO WINDOW. Everything from here on is about getting shaders
    // onto the device, and none of it needs anything on screen — SDL_gpu.h says
    // outright that rendering offscreen with no window at all is supported, and
    // Lesson 4.2 separated the device from the claim precisely so this is one
    // argument rather than a different code path.
    engine::gpu_device gpu;
    const engine::gpu_report rep = gpu.create(nullptr, false);
    if (!rep.ok())
    {
        std::printf("\nSDL_CreateGPUDevice: %s\n", engine::name_of(rep.status));
        SDL_Quit();
        return 1;
    }

    section_c(gpu);
    section_d(gpu);
    section_e(gpu);
    section_f();
    section_g();
    section_h(gpu);

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
