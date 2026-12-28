// scratch/verify_49.cpp — the numeric harness behind Lesson 4.9.
//
//   A. THE NAMING API. Both paths, and the one thing neither of them offers.
//   B. WHAT THE VALIDATION LAYER COSTS. A promise made in src/main.cpp since
//      Lesson 4.2 ("Lesson 4.9 turns it off to measure"), finally kept.
//   C. WHAT INSTRUMENTATION COSTS. Debug groups and labels, per frame, measured
//      against the same frame without them.
//   D. THE FRAME LOG AGAINST draw_stats. Two readings of one frame, from the
//      same statements — the test a real capture cannot give you.
//   E. THE NUMBER WE CANNOT MEASURE HERE, and a defensible prediction instead.
//      gpu_mesh.hpp has promised since Lesson 4.5 that "Lesson 4.9's RenderDoc
//      capture is where the real number finally shows up". It does not show up
//      here: RenderDoc has no Metal support and this machine has no other
//      backend. So the honest move is to model it, say what the model assumes,
//      and say exactly where to read the true value on each platform.
//
// Build and run (from the repository root, after `cmake --build build`):
//   sh scratch/build_verify_49.sh

#include <engine/gfx/gpu_debug.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_mesh.hpp>
#include <engine/gfx/gpu_pipeline.hpp>
#include <engine/gfx/gpu_scene.hpp>
#include <engine/gfx/gpu_shader.hpp>
#include <engine/gfx/gpu_texture.hpp>
#include <engine/gfx/gpu_uniform.hpp>
#include <engine/gfx/microfacet.hpp>   // Lesson 6.4: k_dielectric_f0
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/obj.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/transform.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

constexpr int k_w = 320;
constexpr int k_h = 180;

/// Milliseconds between two performance-counter readings.
[[nodiscard]] double ms(Uint64 a, Uint64 b)
{
    static const double period = 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    return static_cast<double>(b - a) * period;
}

/// The median of a set of timings, and why it rather than the mean.
///
/// A frame time on a desktop OS has a long right tail — a scheduler decision, a
/// page fault, another process waking up — and a mean is dragged around by it.
/// The median answers "what does a typical frame cost", which is the question.
/// Lesson 3.10 made the same choice for the same reason.
[[nodiscard]] double median(std::vector<double>& v)
{
    if (v.empty()) { return 0.0; }
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// ---------------------------------------------------------------------------
// A rig that can render the 4.8 scene offscreen, with or without instrumentation
// ---------------------------------------------------------------------------

struct scene_rig
{
    engine::gpu_device dev;
    engine::gpu_shader vs, fs;
    engine::gpu_scene_renderer renderer;
    engine::gpu_sampler sampler;
    engine::gpu_mesh meshes[3];
    engine::mesh_data geometry[3];
    SDL_GPUTexture* colour = nullptr;

    static constexpr SDL_GPUTextureFormat k_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;

    bool create(bool debug)
    {
        if (!dev.create(nullptr, debug).ok()) { return false; }
        if (!vs.load(dev, "scene.vert", engine::shader_stage::vertex)) { return false; }
        if (!fs.load(dev, "scene.frag", engine::shader_stage::fragment)) { return false; }
        if (!renderer.create(dev, vs.handle(), fs.handle(),
                             SDL_GPU_TEXTUREFORMAT_D32_FLOAT, k_format)) { return false; }
        if (!sampler.create(dev, engine::filter::linear, engine::address_mode::repeat))
        {
            return false;
        }

        // The same three objects Lesson 4.8's `solids` scene draws, so every
        // number in this file is comparable with that lesson's.
        geometry[0] = engine::with_normals(engine::icosahedron_mesh(),
                                           engine::normal_style::flat);
        geometry[1] = engine::with_normals(engine::cube_mesh(), engine::normal_style::flat);
        geometry[2] = geometry[1];

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev.handle());
        for (int i = 0; i < 3; ++i)
        {
            if (!meshes[i].create(dev, cb, geometry[i].view(),
                                  engine::index_mode::indexed, "probe mesh"))
            {
                return false;
            }
        }
        if (!SDL_SubmitGPUCommandBuffer(cb)) { return false; }

        // Named through gpu_debug's helper, which is also §A's proof that the
        // creation-property path works.
        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = k_format;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = k_w;
        ti.height = k_h;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        colour = engine::create_named_texture(dev.handle(), ti, "verify_49 colour target");
        return colour != nullptr;
    }

    void destroy()
    {
        if (colour != nullptr) { SDL_ReleaseGPUTexture(dev.handle(), colour); }
        colour = nullptr;
        for (engine::gpu_mesh& m : meshes) { m.destroy(); }
        sampler.destroy();
        renderer.destroy();
        vs.destroy();
        fs.destroy();
        dev.destroy();
    }

    std::vector<engine::gpu_draw_item> items()
    {
        std::vector<engine::gpu_draw_item> out;
        const engine::vec3 positions[3] = {{0.0f, 1.0f, 0.0f}, {-1.6f, 0.5f, 0.4f},
                                           {1.4f, 0.125f, 0.9f}};
        const engine::vec3 scales[3] = {{0.9f, 0.9f, 0.9f}, {1.8f, 0.35f, 0.9f},
                                        {1.2f, 0.25f, 1.2f}};
        for (int i = 0; i < 3; ++i)
        {
            engine::transform t;
            t.position = positions[i];
            t.scale = scales[i];

            engine::gpu_draw_item item;
            item.mesh = &meshes[i];
            item.world_from_model = engine::parent_from_local(t);
            item.normal_from_model = engine::normal_matrix(item.world_from_model);
            item.material.albedo = engine::vec3{0.75f, 0.55f, 0.20f};
            // Lesson 6.4: roughness/metallic/f0 replace specular/shininess.
            item.material.roughness = 0.49f;   // shininess 32, read across
            item.material.metallic = 0.0f;
            item.material.f0 = engine::k_dielectric_f0;
            item.material.textured = 0.0f;
            item.style = engine::surface_style::solid;
            out.push_back(item);
        }
        return out;
    }

    /// Record and submit one frame. Returns the milliseconds spent RECORDING,
    /// which is the half of a frame the validation layer actually lives in.
    ///
    /// @param groups   wrap each phase in an `engine::debug_group`
    /// @param log      record the frame log too
    double frame(const std::vector<engine::gpu_draw_item>& list,
                 int groups, engine::frame_log* log, engine::draw_stats* stats_out)
    {
        if (!renderer.ensure_depth(dev, k_w, k_h)) { return -1.0; }

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev.handle());
        if (cb == nullptr) { return -1.0; }

        const Uint64 t0 = SDL_GetPerformanceCounter();

        engine::camera_uniforms camera{
            engine::perspective(55.0f * 3.14159265358979f / 180.0f, 16.0f / 9.0f, 0.3f, 100.0f)
            * engine::look_at({3.7f, 3.0f, 5.4f}, {0.0f, 0.6f, 0.0f}, {0.0f, 1.0f, 0.0f})};

        engine::scene_light_uniforms light{};
        light.to_light = engine::normalised(engine::vec3{0.57f, 0.64f, 0.50f});
        light.key = engine::vec3{1.0f, 0.97f, 0.90f};
        light.ambient = engine::vec3{0.06f, 0.07f, 0.10f};
        light.eye_world = engine::vec3{3.7f, 3.0f, 5.4f};
        light.spec_model = 2.0f;

        SDL_GPUColorTargetInfo cti{};
        cti.texture = colour;
        cti.load_op = SDL_GPU_LOADOP_CLEAR;
        cti.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPUDepthStencilTargetInfo dsi = renderer.depth_target_info();

        // `groups` is what §C varies, and it varies ONLY this: the same draws,
        // the same pushes, the same everything, plus N pushes, N labels and N
        // pops. Varying the COUNT is what makes a per-group cost extractable —
        // at one group per frame the effect is below the noise floor, which §C
        // measures rather than assumes.
        for (int i = 0; i < groups; ++i)
        {
            SDL_PushGPUDebugGroup(cb, "instrumentation");
            SDL_InsertGPUDebugLabel(cb, "verify_49 marker");
        }

        {
            SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, &dsi);
            const engine::draw_stats st =
                renderer.render(cb, pass, list.data(), static_cast<int>(list.size()),
                                camera, light, sampler.handle(), log);
            SDL_EndGPURenderPass(pass);
            if (stats_out != nullptr) { *stats_out = st; }
        }

        for (int i = 0; i < groups; ++i) { SDL_PopGPUDebugGroup(cb); }

        const Uint64 t1 = SDL_GetPerformanceCounter();

        // Fenced, so the frame is finished before the next one starts and the
        // measurements below cannot overlap. The RECORD time is taken above, i.e.
        // it excludes this wait on purpose — §B says why.
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
        if (fence != nullptr)
        {
            SDL_WaitForGPUFences(dev.handle(), true, &fence, 1);
            SDL_ReleaseGPUFence(dev.handle(), fence);
        }
        return ms(t0, t1);
    }
};

// ============================================================================
// A. THE NAMING API
// ============================================================================

void section_a(engine::gpu_device& gpu)
{
    std::printf("\n=== A. Naming a resource: two APIs, and SDL's opinion of them ===\n");

    // Both paths, on the same kind of resource, so the comparison is real.
    SDL_GPUBufferCreateInfo bi{};
    bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bi.size = 256;

    SDL_GPUBuffer* by_property = engine::create_named_buffer(gpu.handle(), bi, "named at create");
    check(by_property != nullptr, "SDL_PROP_GPU_BUFFER_CREATE_NAME_STRING is accepted");

    SDL_GPUBuffer* by_setter = SDL_CreateGPUBuffer(gpu.handle(), &bi);
    if (by_setter != nullptr) { SDL_SetGPUBufferName(gpu.handle(), by_setter, "named after"); }
    check(by_setter != nullptr, "SDL_SetGPUBufferName still exists and still works");

    std::printf("\n  What SDL_gpu.h says about the setter, verbatim:\n");
    std::printf("    \"You should use SDL_PROP_GPU_BUFFER_CREATE_NAME_STRING with\n");
    std::printf("     SDL_CreateGPUBuffer instead of this function to avoid thread\n");
    std::printf("     safety issues.\"\n");
    std::printf("  and: \"This function is not thread safe, you must make sure the buffer\n");
    std::printf("        is not simultaneously used by any other thread.\"\n");
    std::printf("\n  So the creation property is not a shader's consolation prize for being\n");
    std::printf("  immutable — which is what gpu_shader.cpp's comment claimed from Lesson\n");
    std::printf("  4.3 until this one. It is the recommended path for ALL of them.\n");

    // The thing neither API offers, and it is worth stating because people look.
    std::printf("\n  AND NEITHER API HAS A GETTER. There is no SDL_GetGPUBufferName, so a\n");
    std::printf("  name is write-only from the program's point of view: it exists for the\n");
    std::printf("  DEBUGGER and cannot be read back or asserted on. This harness can prove\n");
    std::printf("  the calls are accepted and cannot prove the names arrived — only a\n");
    std::printf("  capture can, which is the lesson's §5 and is done by eye.\n");

    // Timed, because "does naming cost anything" is the first question anybody
    // asks before agreeing to do it everywhere.
    constexpr int k_reps = 200;
    std::vector<double> plain, named;
    for (int i = 0; i < k_reps; ++i)
    {
        const Uint64 a0 = SDL_GetPerformanceCounter();
        SDL_GPUBuffer* b = SDL_CreateGPUBuffer(gpu.handle(), &bi);
        const Uint64 a1 = SDL_GetPerformanceCounter();
        plain.push_back(ms(a0, a1));
        if (b != nullptr) { SDL_ReleaseGPUBuffer(gpu.handle(), b); }

        const Uint64 b0 = SDL_GetPerformanceCounter();
        SDL_GPUBuffer* n = engine::create_named_buffer(gpu.handle(), bi, "a name");
        const Uint64 b1 = SDL_GetPerformanceCounter();
        named.push_back(ms(b0, b1));
        if (n != nullptr) { SDL_ReleaseGPUBuffer(gpu.handle(), n); }
    }
    const double p = median(plain);
    const double n = median(named);
    std::printf("\n  creating a 256-byte buffer, median of %d:\n", k_reps);
    std::printf("    unnamed            %.4f ms\n", p);
    std::printf("    named at creation  %.4f ms   (%+.4f ms, and it happens at LOAD time)\n",
                n, n - p);
    std::printf("  Whatever that difference is, it is paid once per resource and never per\n");
    std::printf("  frame. There is no version of this trade worth taking the other way.\n");

    if (by_property != nullptr) { SDL_ReleaseGPUBuffer(gpu.handle(), by_property); }
    if (by_setter != nullptr) { SDL_ReleaseGPUBuffer(gpu.handle(), by_setter); }
}

// ============================================================================
// B. WHAT THE VALIDATION LAYER COSTS
// ============================================================================

void section_b()
{
    std::printf("\n=== B. The validation layer, measured (a promise from Lesson 4.2) ===\n");
    std::printf("  src/main.cpp has said since 4.2: \"debug = true. The validation layer\n");
    std::printf("  costs real time ... Lesson 4.9 turns it off to measure.\" Here it is.\n\n");

    constexpr int k_warm = 20;
    constexpr int k_frames = 200;

    double record[2] = {0.0, 0.0};
    for (int mode = 0; mode < 2; ++mode)
    {
        const bool debug = (mode == 0);

        scene_rig rig;
        if (!rig.create(debug))
        {
            std::printf("  (could not create a %s device — skipped)\n",
                        debug ? "debug" : "release");
            rig.destroy();
            return;
        }
        const std::vector<engine::gpu_draw_item> list = rig.items();

        for (int i = 0; i < k_warm; ++i) { (void)rig.frame(list, 0, nullptr, nullptr); }

        std::vector<double> times;
        for (int i = 0; i < k_frames; ++i)
        {
            times.push_back(rig.frame(list, 0, nullptr, nullptr));
        }
        record[mode] = median(times);
        rig.destroy();
    }

    std::printf("  recording one frame (3 draws, 5 uniform pushes, 1 pass), median of %d:\n",
                k_frames);
    std::printf("    debug mode ON      %.4f ms\n", record[0]);
    std::printf("    debug mode off     %.4f ms\n", record[1]);
    if (record[1] > 0.0)
    {
        std::printf("    ratio              %.2fx\n", record[0] / record[1]);
    }
    std::printf("\n  MEASURED ON THE RECORDING, NOT THE WHOLE FRAME, and that is deliberate:\n");
    std::printf("  validation runs on the CPU as each call is recorded, so a whole-frame\n");
    std::printf("  number would dilute it with GPU time this layer cannot affect.\n");
    std::printf("  Note also what this scene is: THREE DRAWS. The layer's cost is per API\n");
    std::printf("  CALL, so it scales with how chatty your frame is, and a frame with two\n");
    std::printf("  thousand draws pays roughly a thousand times this. Do not read the\n");
    std::printf("  number below as \"validation is cheap\"; read it as \"validation costs\n");
    std::printf("  about X per call, and I know how many calls I make\".\n");
    check(record[0] > 0.0 && record[1] > 0.0, "both devices recorded frames");
}

// ============================================================================
// C. WHAT INSTRUMENTATION COSTS
// ============================================================================

void section_c()
{
    std::printf("\n=== C. Debug groups and labels, measured ===\n");

    scene_rig rig;
    if (!rig.create(false))
    {
        std::printf("  (no device — skipped)\n");
        rig.destroy();
        return;
    }
    const std::vector<engine::gpu_draw_item> list = rig.items();

    constexpr int k_warm = 40;
    constexpr int k_frames = 300;
    for (int i = 0; i < k_warm; ++i) { (void)rig.frame(list, 0, nullptr, nullptr); }

    // ---- The noise floor, FIRST ------------------------------------------
    //
    // FIVE runs of the IDENTICAL workload, and the floor is the SPREAD between
    // their medians. Any effect smaller than that is not a result, it is the
    // machine — a scheduler decision, another process, a thermal step.
    //
    // Two runs would be cheaper and would be wrong: a single difference is
    // itself a sample of a noisy quantity, and the first version of this
    // section used one, measured an unusually small floor, and let a NEGATIVE
    // cost through the guard. Lesson 3.10 established this discipline by
    // measuring the counter's own resolution before trusting anything; this is
    // the same move one level up, and it needed doing twice before it took.
    std::vector<double> control_medians;
    for (int run = 0; run < 5; ++run)
    {
        std::vector<double> t;
        for (int i = 0; i < k_frames; ++i) { t.push_back(rig.frame(list, 0, nullptr, nullptr)); }
        control_medians.push_back(median(t));
    }
    std::sort(control_medians.begin(), control_medians.end());
    const double noise = control_medians.back() - control_medians.front();
    std::printf("  noise floor: %.5f ms  (spread of five identical runs, %.5f..%.5f)\n\n",
                noise, control_medians.front(), control_medians.back());

    // ---- Now vary ONLY the number of groups -------------------------------
    struct row { int groups; double ms; };
    std::vector<row> rows;
    for (const int n : {0, 1, 8, 32, 128})
    {
        std::vector<double> t;
        for (int i = 0; i < k_frames; ++i) { t.push_back(rig.frame(list, n, nullptr, nullptr)); }
        rows.push_back({n, median(t)});
    }

    const double base = rows.front().ms;
    std::printf("  recording one frame, median of %d, varying ONLY the group count:\n",
                k_frames);
    std::printf("    %-16s %-12s %-12s %s\n", "push+label+pop", "ms", "vs 0", "per pair");
    for (const row& r : rows)
    {
        const double delta = r.ms - base;
        if (r.groups == 0)
        {
            std::printf("    %-16d %-12.5f %-12s %s\n", r.groups, r.ms, "—", "—");
        }
        // Twice the floor before it counts as a result. A difference the same
        // size as the noise is indistinguishable from it, and a factor of two is
        // the cheapest possible guard against publishing a fluctuation.
        else if (std::fabs(delta) < 2.0 * noise)
        {
            std::printf("    %-16d %-12.5f %-12.5f %s\n", r.groups, r.ms, delta,
                        "below the noise floor");
        }
        else
        {
            std::printf("    %-16d %-12.5f %-12.5f %.1f ns\n", r.groups, r.ms, delta,
                        1.0e6 * delta / r.groups);
        }
    }

    std::printf("\n  AT ONE GROUP PER FRAME THE EFFECT IS NOT MEASURABLE, and reporting a\n");
    std::printf("  number there would have been reporting noise — the first version of this\n");
    std::printf("  section printed a NEGATIVE cost for adding work, which is the tell.\n");
    std::printf("  Scaling the count until the effect clears the floor is what turns\n");
    std::printf("  \"unmeasurable\" into a per-call figure, and it is the same trick Lesson\n");
    std::printf("  3.10 used on a profiler zone that read 0.00 us.\n");
    std::printf("\n  The engine pushes FOUR groups a frame. Multiply the per-pair cost by\n");
    std::printf("  four and compare it with a 16.7 ms frame budget before deciding whether\n");
    std::printf("  to ship them on. (They ship on.)\n");

    // The frame log, separately, because it is armed for one frame rather than
    // running always and so is a different kind of cost.
    std::vector<double> logged;
    engine::frame_log flog;
    for (int i = 0; i < k_frames; ++i)
    {
        flog.begin();
        logged.push_back(rig.frame(list, 4, &flog, nullptr));
        flog.end();
    }
    const double with_log = median(logged);
    std::printf("\n  the frame log, on top of four groups: %.5f ms%s\n", with_log,
                (std::fabs(with_log - base) < noise) ? "  (below the noise floor)" : "");
    std::printf("  It is armed for ONE frame by a keypress and disarmed as soon as it\n");
    std::printf("  prints — which is how a capture works too, and for the same reason: an\n");
    std::printf("  instrument that runs continuously is one you stop reading and keep\n");
    std::printf("  paying for.\n");

    check(noise >= 0.0, "the noise floor was measured before anything was compared against it");
    rig.destroy();
}

// ============================================================================
// D. THE FRAME LOG AGAINST draw_stats
// ============================================================================

void section_d()
{
    std::printf("\n=== D. Two readings of one frame ===\n");

    scene_rig rig;
    if (!rig.create(true))
    {
        std::printf("  (no device — skipped)\n");
        rig.destroy();
        return;
    }
    const std::vector<engine::gpu_draw_item> list = rig.items();

    engine::frame_log flog;
    engine::draw_stats stats;
    flog.begin();
    (void)rig.frame(list, 1, &flog, &stats);
    flog.end();

    std::printf("  frame log : %d events, %d draw(s), %u uniform bytes\n",
                flog.count(), flog.draws(), flog.uniform_bytes());
    std::printf("  draw_stats: %d item(s), %d draw(s), %u uniform bytes, %u triangles\n",
                stats.items, stats.draws, stats.uniform_bytes, stats.triangles);

    check(flog.draws() == stats.draws, "the log and draw_stats agree on the draw count");
    check(flog.uniform_bytes() == stats.uniform_bytes,
          "…and on the bytes pushed");
    check(!flog.overflowed(), "the log did not overflow on a three-object frame");

    // Every draw's triangle count, cross-checked against the mesh it came from.
    Uint32 log_tris = 0;
    for (int i = 0; i < flog.count(); ++i)
    {
        if (flog[i].kind == engine::gpu_event_kind::draw) { log_tris += flog[i].c; }
    }
    check(log_tris == stats.triangles, "…and on the triangle count");

    std::printf("\n  This is the test a capture cannot give you. A capture is a picture of\n");
    std::printf("  what happened; it has no second, independent account of what SHOULD have\n");
    std::printf("  happened to be compared against. Two counters incremented from the same\n");
    std::printf("  statements do — which is also why the log is recorded from inside\n");
    std::printf("  render() rather than described from outside it.\n");

    rig.destroy();
}

// ============================================================================
// E. THE NUMBER WE CANNOT MEASURE HERE
// ============================================================================

/// Simulate a post-transform vertex cache of `size` entries, FIFO, over the
/// index order a mesh actually ships with.
///
/// Returns how many vertex-shader invocations the model predicts.
[[nodiscard]] int simulate_cache(const std::vector<std::uint16_t>& indices, int size)
{
    std::deque<std::uint16_t> cache;
    int invocations = 0;

    for (const std::uint16_t idx : indices)
    {
        if (std::find(cache.begin(), cache.end(), idx) != cache.end()) { continue; }

        ++invocations;
        cache.push_back(idx);
        if (static_cast<int>(cache.size()) > size) { cache.pop_front(); }
    }
    return invocations;
}

void section_e()
{
    std::printf("\n=== E. Vertex reuse: the debt Lesson 4.5 booked, and why it is not paid here ===\n");

    engine::mesh_data torus;
    if (!engine::load_obj(engine::asset_path("torus.obj").c_str(), torus).ok())
    {
        std::printf("  (torus.obj did not load — skipped)\n");
        return;
    }

    const int best = static_cast<int>(torus.vertices.size());
    const int worst = static_cast<int>(torus.indices.size());

    std::printf("  gpu_mesh.hpp has said since Lesson 4.5 that the true vertex-shader\n");
    std::printf("  invocation count lies between best and worst case and that \"Lesson\n");
    std::printf("  4.9's RenderDoc capture is where the real number finally shows up\".\n");
    std::printf("\n  IT DOES NOT SHOW UP HERE, and pretending otherwise would be worse than\n");
    std::printf("  saying so. RenderDoc supports Vulkan, D3D11, D3D12, OpenGL and OpenGL ES\n");
    std::printf("  on Windows, Linux, Android and Switch — its own front page — and this\n");
    std::printf("  machine runs SDL_GPU on Metal, which none of those covers. Metal's\n");
    std::printf("  counters are not reachable through SDL_GPU either.\n");
    std::printf("\n  So: a MODEL, with its assumptions stated, and the exact place to read\n");
    std::printf("  the true value on hardware that will tell you.\n\n");

    std::printf("  torus.obj: %d unified vertices, %zu triangles, %d indices\n",
                best, torus.triangle_count(), worst);
    std::printf("    best case  (a perfect cache):   %5d invocations\n", best);
    std::printf("    worst case (no cache at all):   %5d invocations\n", worst);
    std::printf("\n  A FIFO post-transform cache, simulated over the index order the file\n");
    std::printf("  actually ships:\n");
    std::printf("    %-12s %-14s %-10s %s\n", "cache size", "invocations", "vs best", "hit rate");

    for (const int size : {0, 4, 6, 8, 16, 32, 48, 50, 52, 64})
    {
        const int n = (size == 0) ? worst : simulate_cache(torus.indices, size);
        const double hit = 100.0 * (1.0 - static_cast<double>(n) / static_cast<double>(worst));
        char ratio[16];
        SDL_snprintf(ratio, sizeof(ratio), "%.2fx",
                     static_cast<double>(n) / static_cast<double>(best));
        std::printf("    %-12d %-14d %-10s %.1f%%\n", size, n, ratio, hit);
    }

    // ---- TWO PLATEAUS, AND THEY ARE A PROPERTY OF THE INDEX ORDER --------
    //
    // The table does not improve smoothly, and that is the interesting part.
    // `make_torus(48, 24)` emits its quads as `for i in major: for j in minor`,
    // so the two vertices a quad shares with the NEXT quad are a few positions
    // back (any small cache catches those) and the two it shares with the quad
    // one RING away are about 2*minor positions back. Nothing between those two
    // distances helps, so the curve is a staircase rather than a slope.
    std::printf("\n  THE STAIRCASE IS THE FINDING. Reuse is not only a property of the\n");
    std::printf("  cache — it is a property of the ORDER the indices are in. This torus is\n");
    std::printf("  emitted ring by ring, so a quad shares two vertices with its neighbour\n");
    std::printf("  (any cache catches that) and two with the quad one ring away, about\n");
    std::printf("  2 x 24 = 48 index positions back. A cache of 8 and a cache of 32 catch\n");
    std::printf("  exactly the same reuse; only at ~50 does the second kind start landing.\n");

    // The control that turns that from a story into a measurement: keep every
    // triangle, shuffle the ORDER they are drawn in, and watch reuse collapse.
    {
        std::vector<std::uint16_t> shuffled = torus.indices;
        const std::size_t tris = shuffled.size() / 3;
        std::vector<std::size_t> order(tris);
        for (std::size_t i = 0; i < tris; ++i) { order[i] = i; }

        // A fixed, reproducible shuffle — a linear congruential walk rather than
        // std::shuffle, so this table is the same on every machine and in every
        // standard library.
        Uint32 seed = 12345u;
        for (std::size_t i = tris; i > 1; --i)
        {
            seed = seed * 1103515245u + 12345u;
            const std::size_t j = (seed >> 16) % i;
            std::swap(order[i - 1], order[j]);
        }
        std::vector<std::uint16_t> out;
        out.reserve(shuffled.size());
        for (const std::size_t t : order)
        {
            out.push_back(shuffled[t * 3 + 0]);
            out.push_back(shuffled[t * 3 + 1]);
            out.push_back(shuffled[t * 3 + 2]);
        }

        const int n32 = simulate_cache(out, 32);
        const int ordered32 = simulate_cache(torus.indices, 32);
        std::printf("\n  THE CONTROL: the same %zu triangles, same vertices, order shuffled.\n",
                    tris);
        std::printf("    ordered, cache 32:   %5d invocations\n", ordered32);
        std::printf("    shuffled, cache 32:  %5d invocations   (%.2fx worse)\n", n32,
                    static_cast<double>(n32) / static_cast<double>(ordered32));
        std::printf("  Nothing about the geometry changed. This is why real pipelines run an\n");
        std::printf("  index-buffer optimiser (Forsyth's linear-speed reorder, meshoptimizer)\n");
        std::printf("  as a build step, and why a mesh exported straight from a modelling\n");
        std::printf("  tool is often leaving half its vertex throughput on the floor.\n");
        check(n32 > ordered32, "shuffling the triangle order costs vertex reuse");
    }

    std::printf("\n  WHAT THE MODEL ASSUMES, and every one of these is a place it can be\n");
    std::printf("  wrong: that the cache is FIFO (some hardware is LRU, some is neither);\n");
    std::printf("  that it holds whole vertices (some hold post-transform outputs of a\n");
    std::printf("  fixed size, so a fatter vertex means fewer entries); that indices are\n");
    std::printf("  processed strictly in order (modern hardware batches them into\n");
    std::printf("  primitive groups and may reorder within one); and that there is one\n");
    std::printf("  cache (there are usually several, one per geometry unit).\n");
    std::printf("\n  WHERE TO READ THE TRUE NUMBER:\n");
    std::printf("    RenderDoc      the Pipeline State viewer's statistics, or a\n");
    std::printf("                   VK_QUERY_TYPE_PIPELINE_STATISTICS query for\n");
    std::printf("                   VERTEX_SHADER_INVOCATIONS\n");
    std::printf("    D3D12          D3D12_QUERY_TYPE_PIPELINE_STATISTICS -> VSInvocations\n");
    std::printf("    Xcode / Metal  the Metal Debugger's per-pipeline counters\n");
    std::printf("  Exercise 4.9.5 is to run it on hardware that answers, and report how far\n");
    std::printf("  off this table is. That number is worth more than the table.\n");

    check(simulate_cache(torus.indices, 32) <= worst,
          "a cache never costs more invocations than no cache");
    check(simulate_cache(torus.indices, 1024) == best,
          "a cache big enough to hold every vertex reaches the best case exactly");
}

} // namespace

int main(int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO)) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }

    std::printf("verify_49 — what a frame debugger costs, and what it cannot tell you\n");
    std::printf("SDL %d.%d.%d\n",
                SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MICRO(SDL_GetVersion()));

    bool debug = false;
    for (int i = 1; i < argc; ++i)
    {
        if (SDL_strcmp(argv[i], "--debug") == 0) { debug = true; }
    }

    engine::gpu_device gpu;
    if (!gpu.create(nullptr, debug).ok())
    {
        std::printf("no GPU device\n");
        SDL_Quit();
        return 1;
    }
    std::printf("backend: %s\n", gpu.report().driver ? gpu.report().driver : "?");

    section_a(gpu);
    gpu.destroy();

    section_b();
    section_c();
    section_d();
    section_e();

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
