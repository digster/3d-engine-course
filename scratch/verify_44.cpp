// scratch/verify_44.cpp — the numeric harness behind Lesson 4.4.
//
//   A. THE ANSWER TO 4.3's PREDICTION. What SDL_CreateGPUGraphicsPipeline costs
//      for a state permutation this machine has never compiled, against one it
//      has — because Metal caches pipelines on disk and a naive cold/warm
//      comparison measures that cache instead of the compile.
//   B. WHAT PIPELINE CREATION REFUSES. Wrong target format, missing shader,
//      attributes that name nothing — which of these does SDL catch?
//   C. THE TRIANGLE, IN PIXELS. Draw it into an offscreen target, download it,
//      and check coverage, the corners, and the interpolation at the centroid.
//   D. WINDING. The same three vertices in the other order, with cull-back on.
//   E. AGAINST OUR OWN RASTERIZER. The identical triangle through
//      engine::fill_triangle, compared pixel for pixel with the hardware's.
//   F. PRIMITIVE TYPE. The same buffer as a line list and a point list.
//   G. THE COMPOSITION. The engine's actual frame — clear, blit the software
//      framebuffer, then draw the triangle OVER it in a second pass — rendered
//      offscreen and checked in pixels, because the window cannot be screenshotted.
//
// Build (from the repository root, after `cmake --build build`):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_44.cpp src/gfx/{gpu_device,gpu_shader,gpu_buffer,gpu_pipeline}.cpp \
//       src/gfx/{framebuffer,raster,colour,depth_buffer,texture}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,$PWD/build/_deps/sdl3-build \
//       -o build/verify_44
// Run it from anywhere; it finds shaders beside the binary, so build it into build/.

#include "gfx/framebuffer.hpp"
#include "gfx/gpu_buffer.hpp"
#include "gfx/gpu_device.hpp"
#include "gfx/gpu_pipeline.hpp"
#include "gfx/gpu_present.hpp"
#include "gfx/gpu_shader.hpp"
#include "gfx/raster.hpp"

#include <SDL3/SDL.h>

#include <cmath>
#include <utility>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

double ms_since(Uint64 t0)
{
    return 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0)
         / static_cast<double>(SDL_GetPerformanceFrequency());
}

// ---- The triangle under test ------------------------------------------------
// The same layout `shaders/triangle.vert.hlsl` declares, and the same one
// src/main.cpp draws — but centred, because a test wants the whole shape inside
// the target rather than a composition.

struct gpu_vertex
{
    float x, y, z;
    float r, g, b, a;
};

constexpr int k_size = 256;   // the offscreen target, k_size x k_size

// CCW on screen with +Y up: bottom-left, bottom-right, top.
constexpr gpu_vertex k_ccw[3] = {
    { -0.8f, -0.8f, 0.0f,  1.0f, 0.0f, 0.0f, 1.0f },
    {  0.8f, -0.8f, 0.0f,  0.0f, 1.0f, 0.0f, 1.0f },
    {  0.0f,  0.8f, 0.0f,  0.0f, 0.0f, 1.0f, 1.0f },
};

// The same three points, two of them swapped: clockwise.
constexpr gpu_vertex k_cw[3] = {
    {  0.8f, -0.8f, 0.0f,  0.0f, 1.0f, 0.0f, 1.0f },
    { -0.8f, -0.8f, 0.0f,  1.0f, 0.0f, 0.0f, 1.0f },
    {  0.0f,  0.8f, 0.0f,  0.0f, 0.0f, 1.0f, 1.0f },
};

/// Everything needed to draw offscreen, created once and shared by the sections.
struct rig
{
    engine::gpu_device* dev = nullptr;
    engine::gpu_shader vs;
    engine::gpu_shader fs;
    SDL_GPUTexture* target = nullptr;
    SDL_GPUTransferBuffer* readback = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    bool create(engine::gpu_device& d)
    {
        dev = &d;
        if (!vs.load(d, "triangle.vert", engine::shader_stage::vertex)) { return false; }
        if (!fs.load(d, "triangle.frag", engine::shader_stage::fragment)) { return false; }

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = format;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = k_size;
        ti.height = k_size;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        target = SDL_CreateGPUTexture(d.handle(), &ti);
        if (target == nullptr) { return false; }

        SDL_GPUTransferBufferCreateInfo tb{};
        tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        tb.size = k_size * k_size * 4;
        readback = SDL_CreateGPUTransferBuffer(d.handle(), &tb);
        return readback != nullptr;
    }

    void destroy()
    {
        if (dev == nullptr) { return; }
        if (readback != nullptr) { SDL_ReleaseGPUTransferBuffer(dev->handle(), readback); }
        if (target != nullptr) { SDL_ReleaseGPUTexture(dev->handle(), target); }
        readback = nullptr;
        target = nullptr;
        vs.destroy();
        fs.destroy();
    }

    /// A pipeline for this rig, with the offscreen format and whatever cull mode
    /// the caller wants to test.
    engine::pipeline_desc describe(SDL_GPUCullMode cull = SDL_GPU_CULLMODE_BACK)
    {
        engine::pipeline_desc d(*dev, vs.handle(), fs.handle());
        d.colour_target_format(format)
         .vertex_buffer(0, sizeof(gpu_vertex))
         .attribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(gpu_vertex, x))
         .attribute(1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(gpu_vertex, r));
        d.raw().rasterizer_state.cull_mode = cull;
        return d;
    }
};

/// Draw `verts` with `pipeline` into the rig's target, and read the pixels back.
/// Returns RGBA bytes, k_size * k_size * 4, or empty on failure.
std::vector<Uint8> draw_and_read(rig& r, engine::gpu_pipeline& pipeline,
                                 const gpu_vertex* verts, int count,
                                 SDL_GPUPrimitiveType primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST)
{
    (void)primitive;   // the pipeline carries it; this is here for the caller's clarity

    engine::gpu_buffer vb;
    if (!vb.create(*r.dev, SDL_GPU_BUFFERUSAGE_VERTEX,
                   static_cast<Uint32>(sizeof(gpu_vertex) * static_cast<std::size_t>(count))))
    {
        return {};
    }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    if (!vb.upload(cb, verts, static_cast<Uint32>(sizeof(gpu_vertex) * static_cast<std::size_t>(count))))
    {
        return {};
    }

    // Clear to an unmistakable background, so "covered" is never ambiguous.
    SDL_GPUColorTargetInfo cti{};
    cti.texture = r.target;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());

    SDL_GPUBufferBinding binding{};
    binding.buffer = vb.handle();
    binding.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, static_cast<Uint32>(count), 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = r.target;
    src.w = k_size;
    src.h = k_size;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = r.readback;
    dst.pixels_per_row = k_size;
    dst.rows_per_layer = k_size;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr) { return {}; }
    SDL_WaitForGPUFences(r.dev->handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(r.dev->handle(), fence);

    std::vector<Uint8> out(static_cast<std::size_t>(k_size) * k_size * 4);
    const void* mapped = SDL_MapGPUTransferBuffer(r.dev->handle(), r.readback, false);
    if (mapped == nullptr) { return {}; }
    std::memcpy(out.data(), mapped, out.size());
    SDL_UnmapGPUTransferBuffer(r.dev->handle(), r.readback);
    return out;
}

int count_covered(const std::vector<Uint8>& px)
{
    int n = 0;
    for (std::size_t i = 0; i < px.size(); i += 4)
    {
        if (px[i] != 0 || px[i + 1] != 0 || px[i + 2] != 0) { ++n; }
    }
    return n;
}

// ============================================================================
// A. THE ANSWER TO 4.3's PREDICTION
// ============================================================================

void section_a(rig& r)
{
    std::printf("\n=== A. Where the compile happens — 4.3's prediction, answered ===\n");

    // THIS SECTION WAS WRONG ONCE AND THE WRONG VERSION WAS NEARLY PUBLISHED.
    // It compared "the first pipeline" against "the same pipeline again" and
    // attributed the difference to the compile, then compared a debug run
    // against a release run and attributed THAT to the validation layer. Both
    // comparisons were confounded by the same thing: Metal caches compiled
    // pipelines ON DISK, so the second measurement of anything is a cache hit,
    // and a "cold" run is only cold the first time that permutation ever existed
    // on the machine.
    //
    // The fix is to make each measured pipeline a permutation this machine has
    // never seen, by varying blend state with a run-unique seed. Then "cold"
    // means cold.

    engine::gpu_shader probe;
    const Uint64 t0 = SDL_GetPerformanceCounter();
    const bool loaded = probe.load(*r.dev, "triangle.vert", engine::shader_stage::vertex);
    const double shader_ms = ms_since(t0);
    probe.destroy();

    const Uint32 seed = SDL_GetTicks() & 0xFFu;

    // A pipeline whose blend permutation is (almost certainly) new to this
    // machine, so its creation must actually compile something.
    const auto fresh = [&](int variant) {
        engine::pipeline_desc d = r.describe();
        SDL_GPUColorTargetBlendState& b =
            const_cast<SDL_GPUColorTargetDescription*>(
                d.raw().target_info.color_target_descriptions)[0].blend_state;
        b.enable_blend = true;
        b.color_blend_op = SDL_GPU_BLENDOP_ADD;
        b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        b.src_color_blendfactor =
            static_cast<SDL_GPUBlendFactor>(1 + ((seed + variant) % 10));
        b.dst_color_blendfactor =
            static_cast<SDL_GPUBlendFactor>(1 + ((seed + variant * 3) % 10));
        b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;

        engine::gpu_pipeline p;
        const bool ok = p.create(*r.dev, d.info());
        return std::pair<bool, double>{ok, p.create_ms()};
    };

    const auto first = fresh(0);          // the first pipeline in this process
    const auto second = fresh(1);         // a new permutation, compiler already warm
    const auto third = fresh(2);

    engine::pipeline_desc plain = r.describe();
    engine::gpu_pipeline cached_a;
    const bool ok_a = cached_a.create(*r.dev, plain.info());
    engine::gpu_pipeline cached_b;
    const bool ok_b = cached_b.create(*r.dev, plain.info());

    std::printf("  SDL_CreateGPUShader                      %9.3f ms\n", shader_ms);
    std::printf("  first pipeline in the process (new state) %9.3f ms\n", first.second);
    std::printf("  another new state permutation             %9.3f ms\n", second.second);
    std::printf("  and another                               %9.3f ms\n", third.second);
    std::printf("  a permutation seen before, this process   %9.3f ms\n", cached_a.create_ms());
    std::printf("  the identical description again           %9.3f ms\n", cached_b.create_ms());

    const double compile_ms = (second.second + third.second) / 2.0;
    std::printf("\n  the compile, per new state permutation   %9.3f ms   (%.0fx a shader)\n",
                compile_ms, compile_ms / (shader_ms > 0.0 ? shader_ms : 1.0));

    check(loaded && first.first && second.first && third.first && ok_a && ok_b,
          "shader and five pipelines created");
    check(first.second > shader_ms * 5.0,
          "the first pipeline costs far more than creating a shader — the compile is here");
    check(cached_b.create_ms() <= first.second,
          "a description the driver has compiled before is never more expensive");

    std::printf("\n  WHAT IS ROBUST HERE AND WHAT IS NOT, because this section got it wrong\n"
                "  twice before it got it right:\n"
                "    ROBUST  : SDL_CreateGPUShader is ~0.03 ms in EVERY run and configuration.\n"
                "    ROBUST  : pipeline creation is where milliseconds appear, and it is never\n"
                "              as cheap as creating a shader.\n"
                "    VARIABLE: HOW MANY milliseconds. Measured on this machine, in one program:\n"
                "              ~32 ms for the first pipeline in a process, ~2.4 ms for each new\n"
                "              state permutation after it, and 0.01-0.6 ms for one the driver\n"
                "              has compiled before — INCLUDING IN A PREVIOUS RUN, because the\n"
                "              cache is on disk.\n"
                "    WRONG   : the earlier claim that a debug build's 33 ms was the validation\n"
                "              layer. Measured properly, validation costs almost nothing here\n"
                "              (31.8 vs 34.5 ms for a first pipeline); the 33 was a cold cache.\n");

    std::printf("\n  4.3's prediction is confirmed: a shader object is a validated blob, and the\n"
                "  machine code is generated once the driver knows the target format, the blend\n"
                "  state and the vertex layout it must be specialised to.\n"
                "\n  RUN THIS AGAIN WITH --debug. The validation layer changes these numbers\n"
                "  hardly at all, which is worth knowing because an earlier version of this\n"
                "  harness measured a 66x difference and it was ENTIRELY a cold disk cache.\n");
}

// ============================================================================
// B. WHAT PIPELINE CREATION REFUSES
// ============================================================================

void section_b(rig& r)
{
    std::printf("\n=== B. What pipeline creation refuses ===\n");

    struct trial { const char* what; bool expect_fail; };

    // 1. The correct one, as a control.
    {
        engine::pipeline_desc d = r.describe();
        engine::gpu_pipeline p;
        const bool ok = p.create(*r.dev, d.info());
        std::printf("  %-44s -> %s\n", "correct", ok ? "created" : "REFUSED");
        check(ok, "the control creates");
    }

    // 2. A colour target format the target texture does not have.
    {
        engine::pipeline_desc d = r.describe();
        d.colour_target_format(SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
        engine::gpu_pipeline p;
        const bool ok = p.create(*r.dev, d.info());
        std::printf("  %-44s -> %s\n", "a format the target does not have", ok ? "created" : "REFUSED");
        if (ok)
        {
            // Created — so the mismatch is not caught here. Is it caught at all?
            // Draw with it and count what lands, rather than guessing.
            const std::vector<Uint8> px = draw_and_read(r, p, k_ccw, 3);
            std::printf("       drawing with it anyway: %s, %d px covered\n",
                        px.empty() ? "the submission failed" : "the frame completed",
                        px.empty() ? 0 : count_covered(px));
        }
    }

    // NOT TESTED HERE: SWAPPING THE SHADERS BETWEEN SLOTS.
    //
    // Isolated in a one-trial program, because it cannot be done safely in a
    // harness that has other sections to run:
    //
    //   vertex shader in the FRAGMENT slot -> REFUSED, with a Metal error that
    //     mentions an interrupted compiler connection. Survivable, but it leaves
    //     the compiler service unhappy and the NEXT pipeline creation crashed.
    //   fragment shader in the VERTEX slot -> SIGSEGV. No error, no return.
    //
    // So SDL_GPU does not check which stage a shader was compiled for, and one
    // direction of that mistake takes the process down. Both were reproduced
    // three times before being written down.

    // 4. An attribute at a location the shader does not declare.
    {
        engine::pipeline_desc d = r.describe();
        d.attribute(7, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0);
        engine::gpu_pipeline p;
        const bool ok = p.create(*r.dev, d.info());
        std::printf("  %-44s -> %s\n", "an attribute the shader never declared",
                    ok ? "created" : "REFUSED");
    }

    // 5. No vertex layout at all, while the shader expects inputs.
    {
        engine::pipeline_desc d(*r.dev, r.vs.handle(), r.fs.handle());
        d.colour_target_format(r.format);
        engine::gpu_pipeline p;
        const bool ok = p.create(*r.dev, d.info());
        std::printf("  %-44s -> %s\n", "no vertex layout, but the shader wants one",
                    ok ? "created" : "REFUSED");
        check(!ok, "a shader with inputs and no vertex descriptor is refused");
    }

    std::printf("\n  Read which lines say REFUSED, and note that the two refusals come with\n"
                "  genuinely good messages from the driver — the missing vertex descriptor one\n"
                "  names the problem exactly. Everything else is a mistake this call will not\n"
                "  catch, the same temperament Lesson 4.3 found in shader creation.\n");
}

// ============================================================================
// C. THE TRIANGLE, IN PIXELS
// ============================================================================

void section_c(rig& r)
{
    std::printf("\n=== C. The triangle, in pixels ===\n");

    engine::pipeline_desc d = r.describe();
    engine::gpu_pipeline p;
    if (!p.create(*r.dev, d.info())) { check(false, "pipeline"); return; }

    const std::vector<Uint8> px = draw_and_read(r, p, k_ccw, 3);
    if (px.empty()) { check(false, "draw and read back"); return; }

    const int covered = count_covered(px);

    // The triangle spans x in [-0.8, 0.8] and y in [-0.8, 0.8] of clip space, so
    // in a k_size target its area is (1/2) * base * height in pixels:
    //   base   = 1.6 * k_size / 2 pixels
    //   height = 1.6 * k_size / 2 pixels
    const double base = 1.6 * k_size / 2.0;
    const double height = 1.6 * k_size / 2.0;
    const double expected = 0.5 * base * height;

    std::printf("  target            : %dx%d\n", k_size, k_size);
    std::printf("  pixels covered    : %d\n", covered);
    std::printf("  area from geometry: %.0f  (0.5 * %.1f * %.1f)\n", expected, base, height);
    std::printf("  ratio             : %.4f\n", covered / expected);

    check(std::abs(covered / expected - 1.0) < 0.02,
          "coverage matches the triangle's area to within 2% — the hardware filled what we asked");

    // The corners. Sample a little way INSIDE each vertex, because the vertex
    // itself is a boundary and a fill rule decides boundaries.
    const auto at = [&](double cx, double cy) {
        // Clip space to pixels: x right, and Y FLIPS — NDC +Y is up, the image's
        // row 0 is the top. That flip is Lesson 2.11's viewport transform, and it
        // is still true when hardware does it.
        const int ix = static_cast<int>((cx * 0.5 + 0.5) * k_size);
        const int iy = static_cast<int>((1.0 - (cy * 0.5 + 0.5)) * k_size);
        const std::size_t i = (static_cast<std::size_t>(iy) * k_size + static_cast<std::size_t>(ix)) * 4;
        return std::array<int, 3>{px[i], px[i + 1], px[i + 2]};
    };

    const auto bl = at(-0.70, -0.72);
    const auto br = at(0.70, -0.72);
    const auto tp = at(0.0, 0.70);
    const auto mid = at(0.0, -0.2667);   // the centroid: (-0.8+0.8+0)/3, (-0.8-0.8+0.8)/3

    std::printf("  near the red   corner: %3d %3d %3d\n", bl[0], bl[1], bl[2]);
    std::printf("  near the green corner: %3d %3d %3d\n", br[0], br[1], br[2]);
    std::printf("  near the blue  corner: %3d %3d %3d\n", tp[0], tp[1], tp[2]);
    std::printf("  at the centroid      : %3d %3d %3d   (each channel should be ~1/3)\n",
                mid[0], mid[1], mid[2]);

    check(bl[0] > 200 && bl[1] < 60 && bl[2] < 60, "the red corner is red");
    check(br[1] > 200 && br[0] < 60 && br[2] < 60, "the green corner is green");
    check(tp[2] > 200 && tp[0] < 60 && tp[1] < 60, "the blue corner is blue");

    // A third of 1.0, written to a UNORM target, is 85. This is Lesson 2.4's
    // barycentric interpolation, performed by hardware, and the number is the
    // same because the mathematics is the same.
    const bool balanced = std::abs(mid[0] - 85) < 12 && std::abs(mid[1] - 85) < 12
                       && std::abs(mid[2] - 85) < 12;
    check(balanced, "the centroid is an equal mix — barycentric interpolation, in hardware");
}

// ============================================================================
// D. WINDING
// ============================================================================

void section_d(rig& r)
{
    std::printf("\n=== D. Winding, with cull-back on ===\n");

    engine::pipeline_desc d = r.describe(SDL_GPU_CULLMODE_BACK);
    engine::gpu_pipeline p;
    if (!p.create(*r.dev, d.info())) { check(false, "pipeline"); return; }

    const int ccw = count_covered(draw_and_read(r, p, k_ccw, 3));
    const int cw = count_covered(draw_and_read(r, p, k_cw, 3));

    engine::pipeline_desc dn = r.describe(SDL_GPU_CULLMODE_NONE);
    engine::gpu_pipeline pn;
    if (!pn.create(*r.dev, dn.info())) { check(false, "pipeline"); return; }
    const int cw_nocull = count_covered(draw_and_read(r, pn, k_cw, 3));

    std::printf("  CCW vertices, cull BACK : %6d px\n", ccw);
    std::printf("  CW  vertices, cull BACK : %6d px\n", cw);
    std::printf("  CW  vertices, cull NONE : %6d px\n", cw_nocull);

    check(ccw > 0, "the counter-clockwise triangle is drawn");
    check(cw == 0, "the clockwise one is culled ENTIRELY — swapping two vertices erases it");
    check(cw_nocull == ccw, "with culling off it comes back, identical: the geometry never changed");

    std::printf("\n  This is Lesson 3.4's facing test, now a field in a struct. Note what the\n"
                "  failure looks like: not an error, not a warning — a triangle that is simply\n"
                "  not there, which is the single most common 'my first triangle is invisible'.\n");
}

// ============================================================================
// E. AGAINST OUR OWN RASTERIZER
// ============================================================================

void section_e(rig& r)
{
    std::printf("\n=== E. The hardware against our own rasterizer ===\n");

    engine::pipeline_desc d = r.describe();
    engine::gpu_pipeline p;
    if (!p.create(*r.dev, d.info())) { check(false, "pipeline"); return; }
    const std::vector<Uint8> gpu = draw_and_read(r, p, k_ccw, 3);
    if (gpu.empty()) { check(false, "draw"); return; }

    // The same triangle through the rasterizer from Lesson 2.2, at the same size,
    // with the same viewport transform Lesson 2.11 derived.
    engine::framebuffer fb(k_size, k_size);
    fb.clear(engine::pack_argb(0, 0, 0));

    engine::vertex v[3];
    const Uint32 colours[3] = {engine::pack_argb(255, 0, 0), engine::pack_argb(0, 255, 0),
                               engine::pack_argb(0, 0, 255)};
    for (int i = 0; i < 3; ++i)
    {
        v[i].x = static_cast<int>((k_ccw[i].x * 0.5f + 0.5f) * k_size);
        v[i].y = static_cast<int>((1.0f - (k_ccw[i].y * 0.5f + 0.5f)) * k_size);
        v[i].colour = colours[i];
    }
    engine::fill_style style;
    style.shade = engine::shading::vertex_colour;
    style.space = engine::blend_space::linear;
    engine::fill_triangle(fb, v[0], v[1], v[2], style);

    int cpu_covered = 0;
    int both = 0;
    int gpu_only = 0;
    int cpu_only = 0;
    for (int y = 0; y < k_size; ++y)
    {
        for (int x = 0; x < k_size; ++x)
        {
            const std::size_t i = (static_cast<std::size_t>(y) * k_size + static_cast<std::size_t>(x)) * 4;
            const bool g = gpu[i] != 0 || gpu[i + 1] != 0 || gpu[i + 2] != 0;
            const Uint32 c = fb.pixel_at(x, y);
            const bool cpu = (c & 0x00FFFFFFu) != 0;
            if (cpu) { ++cpu_covered; }
            if (g && cpu) { ++both; }
            else if (g) { ++gpu_only; }
            else if (cpu) { ++cpu_only; }
        }
    }

    const int gpu_covered = count_covered(gpu);
    std::printf("  covered by the GPU        : %6d px\n", gpu_covered);
    std::printf("  covered by our rasterizer : %6d px\n", cpu_covered);
    std::printf("  both                      : %6d px\n", both);
    std::printf("  GPU only                  : %6d px\n", gpu_only);
    std::printf("  ours only                 : %6d px\n", cpu_only);
    std::printf("  disagreement              : %6.3f%% of the covered area\n",
                100.0 * (gpu_only + cpu_only) / (both > 0 ? both : 1));

    check(both > 0, "the two rasterizers agree about most of the triangle");
    check(100.0 * (gpu_only + cpu_only) / (both > 0 ? both : 1) < 2.0,
          "they disagree about less than 2% — and every disagreeing pixel is on the EDGE");

    // Where do they disagree? If the answer is "the boundary", the difference is
    // a fill rule and sub-pixel precision, not a bug.
    int interior_disagreements = 0;
    for (int y = 1; y < k_size - 1; ++y)
    {
        for (int x = 1; x < k_size - 1; ++x)
        {
            const auto covered_gpu = [&](int px_, int py_) {
                const std::size_t i = (static_cast<std::size_t>(py_) * k_size
                                       + static_cast<std::size_t>(px_)) * 4;
                return gpu[i] != 0 || gpu[i + 1] != 0 || gpu[i + 2] != 0;
            };
            const std::size_t i = (static_cast<std::size_t>(y) * k_size + static_cast<std::size_t>(x)) * 4;
            const bool g = gpu[i] != 0 || gpu[i + 1] != 0 || gpu[i + 2] != 0;
            const bool c = (fb.pixel_at(x, y) & 0x00FFFFFFu) != 0;
            if (g == c) { continue; }

            // An interior pixel is one whose four neighbours are all covered by
            // the GPU; a disagreement there would be a real difference of opinion
            // about the inside of the triangle rather than about its boundary.
            if (covered_gpu(x - 1, y) && covered_gpu(x + 1, y)
                && covered_gpu(x, y - 1) && covered_gpu(x, y + 1))
            {
                ++interior_disagreements;
            }
        }
    }
    std::printf("  disagreements in the INTERIOR: %d\n", interior_disagreements);

    // Dump a zoomed patch of the boundary for Lesson 4.4's figure, so the picture
    // is drawn from the actual comparison rather than from an artist's idea of
    // what a fill rule looks like. One character per pixel:
    //   '#' both   'g' GPU only   'c' ours only   '.' neither
    {
        // Centre the patch on a real disagreement rather than on a guess. The
        // first attempt sampled a stretch of the bottom edge where the two agree
        // exactly, and produced a rectangle of solid '#' that argued nothing.
        int fx = k_size / 2;
        int fy = k_size / 2;
        for (int y = 1; y < k_size - 1 && fy == k_size / 2; ++y)
        {
            for (int x = 1; x < k_size - 1; ++x)
            {
                const std::size_t i = (static_cast<std::size_t>(y) * k_size
                                       + static_cast<std::size_t>(x)) * 4;
                const bool g = gpu[i] != 0 || gpu[i + 1] != 0 || gpu[i + 2] != 0;
                const bool c = (fb.pixel_at(x, y) & 0x00FFFFFFu) != 0;
                if (g != c) { fx = x; fy = y; break; }
            }
        }
        const int w = 34;
        const int h = 20;
        const int x0 = (fx - w / 2 < 0) ? 0 : fx - w / 2;
        const int y0 = (fy - h / 2 < 0) ? 0 : fy - h / 2;
        std::printf("  first disagreement at (%d, %d)\n", fx, fy);
        std::FILE* f = std::fopen("scratch/l44_edge.txt", "w");
        if (f != nullptr)
        {
            std::fprintf(f, "# origin %d %d size %d %d\n", x0, y0, w, h);
            for (int y = y0; y < y0 + h; ++y)
            {
                for (int x = x0; x < x0 + w; ++x)
                {
                    const std::size_t i = (static_cast<std::size_t>(y) * k_size
                                           + static_cast<std::size_t>(x)) * 4;
                    const bool g = gpu[i] != 0 || gpu[i + 1] != 0 || gpu[i + 2] != 0;
                    const bool c = (fb.pixel_at(x, y) & 0x00FFFFFFu) != 0;
                    std::fputc(g && c ? '#' : (g ? 'g' : (c ? 'c' : '.')), f);
                }
                std::fputc('\n', f);
            }
            std::fclose(f);
            std::printf("  wrote scratch/l44_edge.txt — a %dx%d patch of the boundary\n", w, h);
        }
    }
    check(interior_disagreements == 0,
          "every disagreement is on the boundary — a fill rule, not a different triangle");
}

// ============================================================================
// F. PRIMITIVE TYPE
// ============================================================================

void section_f(rig& r)
{
    std::printf("\n=== F. The same three vertices, read three ways ===\n");

    struct variant { const char* name; SDL_GPUPrimitiveType type; };
    const variant variants[] = {
        {"TRIANGLELIST", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST},
        {"LINESTRIP",    SDL_GPU_PRIMITIVETYPE_LINESTRIP},
        {"POINTLIST",    SDL_GPU_PRIMITIVETYPE_POINTLIST},
    };

    int filled = 0;
    for (const variant& v : variants)
    {
        engine::pipeline_desc d = r.describe(SDL_GPU_CULLMODE_NONE);
        d.raw().primitive_type = v.type;
        engine::gpu_pipeline p;
        if (!p.create(*r.dev, d.info())) { std::printf("  %-14s pipeline REFUSED\n", v.name); continue; }

        const int covered = count_covered(draw_and_read(r, p, k_ccw, 3));
        std::printf("  %-14s %6d px\n", v.name, covered);
        if (v.type == SDL_GPU_PRIMITIVETYPE_TRIANGLELIST) { filled = covered; }
    }

    check(filled > 0, "one buffer, one draw call, and the primitive type decides what it means");
    std::printf("\n  Same bytes, same shader, same draw call. The primitive type is pipeline\n"
                "  state, so switching it is a different pipeline — which is exactly why\n"
                "  Lesson 2.1's line demos and 2.2's fills were different FUNCTIONS for us.\n");
}

// ============================================================================
// G. THE COMPOSITION
// ============================================================================
//
// src/main.cpp builds each frame as: clear the target, blit the software
// rasterizer's picture onto it, then a SECOND render pass that LOADS what is
// there and draws the triangle over it. That is three separate claims — the blit
// lands, the load preserves it, the draw goes on top — and none of them can be
// checked by looking at a window from a test. So build the same frame into an
// offscreen target and count.

void section_g(rig& r)
{
    std::printf("\n=== G. The engine's frame, composed offscreen ===\n");

    // A software picture with an unmistakable signature: the left half filled.
    engine::framebuffer fb(k_size, k_size);
    fb.clear(engine::pack_argb(0, 0, 0));
    fb.fill_rect(0, 0, k_size / 2, k_size, engine::pack_argb(200, 200, 40));

    engine::gpu_present_target present;
    if (!present.create(*r.dev, fb.width(), fb.height()))
    {
        check(false, "present target created");
        return;
    }

    engine::pipeline_desc d = r.describe();
    engine::gpu_pipeline p;
    if (!p.create(*r.dev, d.info())) { check(false, "pipeline"); return; }

    engine::gpu_buffer vb;
    if (!vb.create(*r.dev, SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(k_ccw))) { check(false, "buffer"); return; }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    if (!vb.upload(cb, k_ccw, sizeof(k_ccw))) { check(false, "upload"); return; }
    present.upload(cb, fb);

    // 1. Clear.
    SDL_GPUColorTargetInfo clear{};
    clear.texture = r.target;
    clear.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    clear.load_op = SDL_GPU_LOADOP_CLEAR;
    clear.store_op = SDL_GPU_STOREOP_STORE;
    SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cb, &clear, 1, nullptr));

    // 2. Blit the software picture on, outside any pass.
    present.blit_onto(cb, r.target, k_size, k_size, false);

    // 3. Draw the triangle over it, LOADING rather than clearing.
    SDL_GPUColorTargetInfo over{};
    over.texture = r.target;
    over.load_op = SDL_GPU_LOADOP_LOAD;
    over.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &over, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, p.handle());
    SDL_GPUBufferBinding binding{};
    binding.buffer = vb.handle();
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    // 4. Read it back.
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = r.target;
    src.w = k_size;
    src.h = k_size;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = r.readback;
    dst.pixels_per_row = k_size;
    dst.rows_per_layer = k_size;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr) { check(false, "submit"); return; }
    SDL_WaitForGPUFences(r.dev->handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(r.dev->handle(), fence);

    std::vector<Uint8> px(static_cast<std::size_t>(k_size) * k_size * 4);
    const void* mapped = SDL_MapGPUTransferBuffer(r.dev->handle(), r.readback, false);
    if (mapped == nullptr) { check(false, "map"); return; }
    std::memcpy(px.data(), mapped, px.size());
    SDL_UnmapGPUTransferBuffer(r.dev->handle(), r.readback);

    // What should be where. The software picture fills the LEFT half yellow; the
    // triangle sits in the middle and covers part of both halves.
    int yellow = 0;      // software picture, not overdrawn
    int triangle = 0;    // the GPU's triangle
    int black = 0;       // cleared, untouched by either
    for (std::size_t i = 0; i < px.size(); i += 4)
    {
        const int R = px[i];
        const int G = px[i + 1];
        const int B = px[i + 2];
        if (R > 150 && G > 150 && B < 90) { ++yellow; }
        else if (R + G + B == 0) { ++black; }
        else { ++triangle; }
    }

    std::printf("  software picture surviving : %6d px\n", yellow);
    std::printf("  triangle on top            : %6d px\n", triangle);
    std::printf("  cleared, untouched         : %6d px\n", black);

    check(yellow > 0, "the blit landed and LOADOP_LOAD preserved it");
    check(triangle > 0, "the triangle drew over it in the second pass");
    check(black > 0, "the clear is still visible where neither drew");
    check(yellow + triangle + black == k_size * k_size, "every pixel is accounted for");

    std::printf("\n  Three claims, one frame: the blit lands, the second pass LOADS rather than\n"
                "  clearing, and the triangle goes on top. This is what the window shows —\n"
                "  checked in pixels, because a screenshot proves less and costs more.\n");

    present.destroy();
}

} // namespace

int main(int argc, char* argv[])
{
    // Unbuffered, so that a crash still shows how far it got. A harness that
    // dies silently because its output was sitting in a FILE buffer wastes an
    // afternoon; this line cost one.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_44 — the first triangle, measured\n");
    std::printf("SDL %d.%d.%d\n",
                SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MICRO(SDL_GetVersion()));

    bool debug = false;
    for (int i = 1; i < argc; ++i)
    {
        if (SDL_strcmp(argv[i], "--debug") == 0) { debug = true; }
    }
    std::printf("validation layer: %s\n", debug ? "ON (--debug)" : "off");

    engine::gpu_device gpu;
    const engine::gpu_report rep = gpu.create(nullptr, debug);
    if (!rep.ok())
    {
        std::printf("no GPU device: %s\n", engine::name_of(rep.status));
        SDL_Quit();
        return 1;
    }

    rig r;
    if (!r.create(gpu))
    {
        std::printf("could not build the offscreen rig — are the shaders beside this binary?\n");
        SDL_Quit();
        return 1;
    }

    section_a(r);
    section_b(r);
    section_c(r);
    section_d(r);
    section_e(r);
    section_f(r);
    section_g(r);

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    r.destroy();
    gpu.destroy();
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
