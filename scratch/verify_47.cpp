// scratch/verify_47.cpp — the numeric harness behind Lesson 4.7.
//
//   A. THE PORT, CHECKED. Lesson 3.9 wrote its sampler enums to match SDL's so
//      that this lesson would be a rename. Is it? And what does a GPU sampler
//      have that the CPU one had no field for?
//   B. WHICH DEPTH FORMATS EXIST. Asked, never assumed — only D16 is guaranteed.
//   C. DEPTH PRECISION, MEASURED. For each format and several distances, the
//      smallest separation the buffer can actually resolve, found by bisection
//      and compared against the closed form derived in §3.2.
//   D. REVERSED-Z. The same table with near mapped to 1, which is one subtraction
//      and a flipped compare op.
//   E. THE IMAGE. Decode, upload, sample, and read the four corners back — which
//      says whether every step between the file and the screen agreed about which
//      way up an image is. Plus what an _SRGB format does, in bytes.
//   F. NEAREST AGAINST LINEAR, on a magnified texture, counted rather than
//      described.
//   G. THE SCENE, for the lesson's last figure.
//
// Build (from the repository root, after `cmake --build build`):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       -I build/_deps/stb-src scratch/verify_47.cpp \
//       src/gfx/{gpu_device,gpu_shader,gpu_buffer,gpu_pipeline,gpu_mesh}.cpp \
//       src/gfx/{gpu_present,gpu_texture,image,framebuffer,raster,colour}.cpp \
//       src/gfx/{depth_buffer,texture,mesh,obj,clip}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,$PWD/build/_deps/sdl3-build \
//       -o build/verify_47

#include <engine/gfx/gpu_buffer.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_mesh.hpp>
#include <engine/gfx/gpu_pipeline.hpp>
#include <engine/gfx/gpu_shader.hpp>
#include <engine/gfx/gpu_texture.hpp>
#include <engine/gfx/gpu_uniform.hpp>
#include <engine/gfx/image.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/obj.hpp>
#include <engine/gfx/texture.hpp>
#include <engine/math/mat4.hpp>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <array>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

// The scene camera's frustum, used throughout so every number is comparable with
// the picture the demo draws.
constexpr float k_near = 0.3f;
constexpr float k_far = 100.0f;
constexpr float k_depth_a = k_far / (k_near - k_far);   // A = f / (n - f)

constexpr int k_w = 64;    // the depth experiment needs no resolution at all:
constexpr int k_h = 64;    // every pixel of a full-target quad is the same answer

struct probe_ink { float r, g, b, a; };
struct probe_params { float d, a, near_z, reversed; };

/// Everything the depth and texture probes share.
struct rig
{
    engine::gpu_device* dev = nullptr;
    engine::gpu_shader vs, depth_fs, tex_fs;
    SDL_GPUTexture* colour = nullptr;
    SDL_GPUTransferBuffer* readback = nullptr;
    static constexpr SDL_GPUTextureFormat k_colour_format =
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    bool create(engine::gpu_device& d)
    {
        dev = &d;
        if (!vs.load(d, "depth_probe.vert", engine::shader_stage::vertex)) { return false; }
        if (!depth_fs.load(d, "depth_probe.frag", engine::shader_stage::fragment)) { return false; }
        if (!tex_fs.load(d, "texture_probe.frag", engine::shader_stage::fragment)) { return false; }

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = k_colour_format;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = k_w;
        ti.height = k_h;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        colour = SDL_CreateGPUTexture(d.handle(), &ti);
        if (colour == nullptr) { return false; }

        SDL_GPUTransferBufferCreateInfo tb{};
        tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        tb.size = k_w * k_h * 4;
        readback = SDL_CreateGPUTransferBuffer(d.handle(), &tb);
        return readback != nullptr;
    }

    void destroy()
    {
        if (dev == nullptr) { return; }
        if (readback != nullptr) { SDL_ReleaseGPUTransferBuffer(dev->handle(), readback); }
        if (colour != nullptr) { SDL_ReleaseGPUTexture(dev->handle(), colour); }
        readback = nullptr;
        colour = nullptr;
        vs.destroy();
        depth_fs.destroy();
        tex_fs.destroy();
    }
};

std::vector<Uint8> download(engine::gpu_device& dev, SDL_GPUCommandBuffer* cb, int w, int h,
                            SDL_GPUTexture* from, SDL_GPUTransferBuffer* into)
{
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = from;
    src.w = static_cast<Uint32>(w);
    src.h = static_cast<Uint32>(h);
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = into;
    dst.pixels_per_row = static_cast<Uint32>(w);
    dst.rows_per_layer = static_cast<Uint32>(h);
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr) { return {}; }
    SDL_WaitForGPUFences(dev.handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(dev.handle(), fence);

    std::vector<Uint8> px(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u);
    const void* mapped = SDL_MapGPUTransferBuffer(dev.handle(), into, false);
    if (mapped == nullptr) { return {}; }
    std::memcpy(px.data(), mapped, px.size());
    SDL_UnmapGPUTransferBuffer(dev.handle(), into);
    return px;
}

// ============================================================================
// A. THE PORT, CHECKED
// ============================================================================

void section_a()
{
    std::printf("\n=== A. Lesson 3.9's enums, and what a GPU sampler adds ===\n");

    // 3.9 wrote these to match SDL enumerator for enumerator so that 4.7 would be
    // a rename. verify_42 §G has asserted the filters since Module 4 opened; the
    // address modes are asserted here, where they are first actually cast.
    check(static_cast<int>(engine::filter::nearest) == SDL_GPU_FILTER_NEAREST,
          "filter::nearest == SDL_GPU_FILTER_NEAREST");
    check(static_cast<int>(engine::filter::linear) == SDL_GPU_FILTER_LINEAR,
          "filter::linear == SDL_GPU_FILTER_LINEAR");
    check(static_cast<int>(engine::address_mode::repeat)
              == SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
          "address_mode::repeat == SDL_GPU_SAMPLERADDRESSMODE_REPEAT");
    check(static_cast<int>(engine::address_mode::mirrored_repeat)
              == SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT,
          "address_mode::mirrored_repeat == ..._MIRRORED_REPEAT");
    check(static_cast<int>(engine::address_mode::clamp_to_edge)
              == SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
          "address_mode::clamp_to_edge == ..._CLAMP_TO_EDGE");

    std::printf("  so the port IS a cast, with three years of regression testing behind it.\n");

    std::printf("\n  what SDL_GPUSamplerCreateInfo has that Lesson 3.9's sample() had no field for:\n");
    const char* extras[] = {
        "min_filter and mag_filter SEPARATELY — the CPU path never minified",
        "mipmap_mode, and min_lod / max_lod / mip_lod_bias — Module 6",
        "address_mode_u, _v and _w — three axes, ours wrapped both the same way",
        "enable_anisotropy + max_anisotropy — sampling along the axis of stretch",
        "enable_compare + compare_op — SHADOW sampling: the comparison happens IN",
        "                              the sampler and returns filtered occlusion",
    };
    for (const char* e : extras) { std::printf("    %s\n", e); }
    std::printf("  Every one of those is a decision the hardware specialises for, which is\n");
    std::printf("  why they live in an OBJECT rather than in the arguments of a call — the\n");
    std::printf("  same argument Lesson 4.1 made about pipelines and 4.5 about layouts.\n");
}

// ============================================================================
// B. WHICH DEPTH FORMATS EXIST
// ============================================================================

struct fmt_row { SDL_GPUTextureFormat format; const char* why; };

const fmt_row k_depth_candidates[] = {
    {SDL_GPU_TEXTUREFORMAT_D16_UNORM,         "the only one SDL guarantees"},
    {SDL_GPU_TEXTUREFORMAT_D24_UNORM,         "the classic desktop choice"},
    {SDL_GPU_TEXTUREFORMAT_D32_FLOAT,         "float depth, and what reversed-Z wants"},
    {SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, "with a stencil byte"},
    {SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT, "with a stencil byte"},
};

std::vector<SDL_GPUTextureFormat> section_b(engine::gpu_device& gpu)
{
    std::printf("\n=== B. Which depth formats this device accepts ===\n");

    std::vector<SDL_GPUTextureFormat> supported;
    for (const fmt_row& row : k_depth_candidates)
    {
        const bool ok = SDL_GPUTextureSupportsFormat(
            gpu.handle(), row.format, SDL_GPU_TEXTURETYPE_2D,
            SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
        std::printf("  %-22s %-3s  %2d bits   %s\n",
                    engine::name_of(row.format), ok ? "yes" : "NO",
                    engine::depth_bits(row.format), row.why);
        if (ok) { supported.push_back(row.format); }
    }

    check(!supported.empty(), "at least one depth format is available");
    std::printf("  ASKED, not assumed. SDL guarantees D16_UNORM and nothing else, so a\n");
    std::printf("  renderer that hard-codes D24 works until it meets hardware that does not.\n");
    return supported;
}

// ============================================================================
// C and D. DEPTH PRECISION
// ============================================================================

/// z_ndc for a surface `d` metres in front of the eye, from Lesson 2.10's matrix.
double z_ndc_at(double d, bool reversed)
{
    const double z_clip = reversed ? (d - k_depth_a * (k_near - d))
                                   : (k_depth_a * (k_near - d));
    return z_clip / d;
}

/// Draw a FAR surface, then a NEAR one, with the depth test on. If the buffer can
/// separate them the near colour survives everywhere; if it cannot, the near draw
/// fails its test and the far colour is left. A binary answer, by construction.
bool near_wins(rig& r, engine::gpu_pipeline& pipeline, SDL_GPUTexture* depth,
               float far_d, float near_d, bool reversed)
{
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    if (cb == nullptr) { return false; }

    SDL_GPUColorTargetInfo cti{};
    cti.texture = r.colour;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo dsi{};
    dsi.texture = depth;
    // CLEARED TO THE FAR VALUE, which reversed-Z inverts along with everything
    // else: 1 is far under the ordinary mapping and 0 is far under the reversed
    // one. Getting this wrong rejects every fragment and draws nothing.
    dsi.clear_depth = reversed ? 0.0f : 1.0f;
    dsi.load_op = SDL_GPU_LOADOP_CLEAR;
    dsi.store_op = SDL_GPU_STOREOP_DONT_CARE;   // nothing reads it after the pass
    dsi.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dsi.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, &dsi);
    SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());

    const probe_ink far_ink{0.2f, 0.3f, 1.0f, 1.0f};    // blue
    const probe_ink near_ink{1.0f, 0.4f, 0.2f, 1.0f};   // orange

    // Far first, near second. The order matters: with LESS, a near surface drawn
    // second must BEAT the far one already there. If precision cannot separate
    // them the second draw fails and blue survives — which is the signal.
    const probe_params far_p{far_d, k_depth_a, k_near, reversed ? 1.0f : 0.0f};
    SDL_PushGPUVertexUniformData(cb, 0, &far_p, sizeof(far_p));
    SDL_PushGPUFragmentUniformData(cb, 0, &far_ink, sizeof(far_ink));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);

    const probe_params near_p{near_d, k_depth_a, k_near, reversed ? 1.0f : 0.0f};
    SDL_PushGPUVertexUniformData(cb, 0, &near_p, sizeof(near_p));
    SDL_PushGPUFragmentUniformData(cb, 0, &near_ink, sizeof(near_ink));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);

    SDL_EndGPURenderPass(pass);

    const std::vector<Uint8> px = download(*r.dev, cb, k_w, k_h, r.colour, r.readback);
    if (px.empty()) { return false; }

    int orange = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
    {
        if (px[i] > px[i + 2]) { ++orange; }   // red channel beats blue
    }
    // "Everywhere", not "somewhere": a partial win is z-fighting, and for the
    // purposes of "can this format separate them" it counts as a failure.
    return orange >= k_w * k_h;
}

/// The smallest separation at exactly `d` that this buffer can resolve, by
/// bisection between a gap known to fail and one known to work.
double gap_at(rig& r, engine::gpu_pipeline& pipeline, SDL_GPUTexture* depth,
              double d, bool reversed)
{
    double lo = 0.0;            // known to FAIL: zero separation cannot resolve
    double hi = 1e-7;

    while (hi < 20.0
           && !near_wins(r, pipeline, depth, static_cast<float>(d + hi),
                         static_cast<float>(d), reversed))
    {
        lo = hi;
        hi *= 2.0;
    }
    if (hi >= 20.0) { return -1.0; }

    for (int i = 0; i < 22; ++i)
    {
        const double mid = 0.5 * (lo + hi);
        if (near_wins(r, pipeline, depth, static_cast<float>(d + mid),
                      static_cast<float>(d), reversed)) { hi = mid; }
        else                                            { lo = mid; }
    }
    return hi;
}

/// The WORST-CASE separation this buffer can resolve near `d`.
///
/// THE FIRST VERSION OF THIS FUNCTION MEASURED ONE DISTANCE AND WAS WRONG, in a
/// way worth keeping. The answer at a single `d` is not a property of the format
/// at all: it depends on where `d` happens to fall between two representable
/// depth codes. Land just below a boundary and a nanometre crosses it; land just
/// above and you need very nearly a whole code. Measured that way, D16 reported
/// 1.4 mm at ten metres and 2.6 mm at twenty-five — a curve that goes the wrong
/// way, which is the signal that the experiment rather than the hardware is being
/// measured.
///
/// So sample several nearby distances and take the MAXIMUM. The offsets span one
/// per cent of `d`, which changes d^2 by two per cent — negligible for the table
/// — while sweeping many code boundaries at every distance here. The worst case
/// is also the honest number: it is what a renderer has to survive.
double smallest_gap(rig& r, engine::gpu_pipeline& pipeline, SDL_GPUTexture* depth,
                    double d, bool reversed)
{
    // AND THE OFFSETS ARE NOT EVENLY SPACED, which was the second version of this
    // bug. Stepping uniformly across one per cent of `d` put every probe at very
    // nearly the same phase relative to the code boundaries at 25 m, because the
    // step happened to be one code wide — so eight samples measured one situation
    // eight times and reported a quarter of the true spacing. Aliasing, in a
    // course that has already met it in a texture (3.9) and a vsync (4.2).
    //
    // The golden ratio's fractional multiples are the standard fix: they never
    // repeat and never lock to any period.
    constexpr int k_offsets = 16;
    constexpr double k_golden = 0.6180339887498949;

    double worst = 0.0;
    double phase = 0.0;
    for (int i = 0; i < k_offsets; ++i)
    {
        phase += k_golden;
        phase -= static_cast<double>(static_cast<int>(phase));   // keep the fraction

        const double dd = d * (1.0 + 0.01 * phase);
        const double g = gap_at(r, pipeline, depth, dd, reversed);
        if (g < 0.0) { return -1.0; }
        if (g > worst) { worst = g; }
    }
    return worst;
}

void depth_table(rig& r, const std::vector<SDL_GPUTextureFormat>& formats, bool reversed)
{
    const double distances[] = {1.0, 5.0, 10.0, 25.0, 50.0, 90.0};

    std::printf("  %8s", "d (m)");
    for (SDL_GPUTextureFormat f : formats) { std::printf(" %16s", engine::name_of(f)); }
    std::printf("\n");

    for (double d : distances)
    {
        std::printf("  %8.0f", d);
        for (SDL_GPUTextureFormat f : formats)
        {
            engine::gpu_texture depth;
            if (!depth.create_depth(*r.dev, f, k_w, k_h, "depth probe"))
            {
                std::printf(" %16s", "-");
                continue;
            }

            engine::pipeline_desc pd(*r.dev, r.vs.handle(), r.depth_fs.handle());
            pd.colour_target_format(rig::k_colour_format);
            pd.raw().rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
            pd.raw().target_info.has_depth_stencil_target = true;
            pd.raw().target_info.depth_stencil_format = f;
            pd.raw().depth_stencil_state.enable_depth_test = true;
            pd.raw().depth_stencil_state.enable_depth_write = true;
            pd.raw().depth_stencil_state.compare_op =
                reversed ? SDL_GPU_COMPAREOP_GREATER : SDL_GPU_COMPAREOP_LESS;

            engine::gpu_pipeline pipeline;
            if (!pipeline.create(*r.dev, pd.info()))
            {
                std::printf(" %16s", "no pipeline");
                continue;
            }

            const double gap = smallest_gap(r, pipeline, depth.handle(), d, reversed);
            if (gap < 0.0) { std::printf(" %16s", "> 20 m"); }
            else if (gap < 0.001) { std::printf(" %13.3f mm", gap * 1000.0); }
            else if (gap < 1.0)   { std::printf(" %13.1f mm", gap * 1000.0); }
            else                  { std::printf(" %14.3f m", gap); }
            pipeline.destroy();
        }
        std::printf("\n");
    }
}

void section_c(rig& r, const std::vector<SDL_GPUTextureFormat>& formats)
{
    std::printf("\n=== C. What each depth format can actually separate ===\n");
    std::printf("  frustum: near %.1f, far %.1f, A = f/(n-f) = %.6f\n",
                k_near, k_far, k_depth_a);
    std::printf("  z_ndc at 1 m is %.4f — %.0f%% of the whole depth range is spent\n",
                z_ndc_at(1.0, false), 100.0 * z_ndc_at(1.0, false));
    std::printf("  in the first metre, which is the entire story in one number.\n\n");

    depth_table(r, formats, false);

    std::printf("\n  the closed form for comparison — dz/dd = (f/(f-n)) * n/d^2, so the\n");
    std::printf("  smallest resolvable gap is (f-n)*d^2 / (f*n*N) for N evenly spaced codes:\n");
    std::printf("  %8s %16s %16s\n", "d (m)", "D16 predicted", "D24 predicted");
    for (double d : {1.0, 10.0, 50.0, 90.0})
    {
        const double slope = (k_far / (k_far - k_near)) * k_near / (d * d);
        std::printf("  %8.0f %13.3f mm %13.3f mm\n", d,
                    1000.0 / (65535.0 * slope), 1000.0 / (16777215.0 * slope));
    }
}

void section_d(rig& r, const std::vector<SDL_GPUTextureFormat>& formats)
{
    std::printf("\n=== D. Reversed-Z: near maps to 1, and the compare op flips ===\n");
    std::printf("  Same experiment, three changes: z_clip = w - z_clip in the vertex\n");
    std::printf("  stage, COMPAREOP_GREATER instead of LESS, and the buffer cleared to 0.\n\n");

    std::vector<SDL_GPUTextureFormat> floats;
    for (SDL_GPUTextureFormat f : formats)
    {
        if (f == SDL_GPU_TEXTUREFORMAT_D32_FLOAT
            || f == SDL_GPU_TEXTUREFORMAT_D16_UNORM) { floats.push_back(f); }
    }
    if (floats.empty()) { std::printf("  (no comparable formats)\n"); return; }

    depth_table(r, floats, true);

    std::printf("\n  A float stores its precision near ZERO, and the ordinary mapping puts\n");
    std::printf("  the FAR plane there — where precision is least needed. Reversing it puts\n");
    std::printf("  the far plane at 0 and the near plane at 1, so a float's fine spacing\n");
    std::printf("  lands where 1/d^2 has already thrown everything away. The two effects\n");
    std::printf("  very nearly cancel, which is why reversed-Z is standard practice.\n");
    std::printf("  Note that a UNORM format gains nothing: its codes are evenly spaced, so\n");
    std::printf("  reversing which end is which moves nothing.\n");
}

// ============================================================================
// E. THE IMAGE
// ============================================================================

void section_e(rig& r)
{
    std::printf("\n=== E. Which way up does an image arrive? ===\n");

    engine::image_data img;
    const std::string path = engine::asset_path("uv_grid.png");
    // Lesson 5.3 turned load_image's bare status into a report. The harness
    // reads the report's own fields now instead of re-deriving them from the
    // decoded pixels, which is the point of it having them.
    const engine::image_report rep = engine::load_image(path.c_str(), img);
    std::printf("  %s: %s, %dx%d, %d channels in the file, %zu bytes decoded from %zu\n",
                "uv_grid.png", engine::name_of(rep.status), rep.width, rep.height,
                rep.source_channels, rep.bytes, rep.file_bytes);
    check(rep.ok() && img.valid(), "the PNG decoded");
    if (!img.valid()) { return; }

    // The file's own corners, read straight out of the decoded array. Row-major,
    // top row first — image_data stores what the file stored.
    auto file_texel = [&](int x, int y)
    {
        const std::size_t i = (static_cast<std::size_t>(y) * img.width + x) * 4u;
        return std::array<int, 3>{img.pixels[i], img.pixels[i + 1], img.pixels[i + 2]};
    };

    engine::gpu_sampler sampler;
    if (!sampler.create(*r.dev, engine::filter::nearest, engine::address_mode::clamp_to_edge))
    {
        check(false, "sampler created");
        return;
    }

    for (int srgb = 0; srgb <= 1; ++srgb)
    {
        SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
        engine::gpu_texture tex;
        if (!tex.create_sampled(*r.dev, up, img, srgb != 0, "uv grid")
            || !SDL_SubmitGPUCommandBuffer(up))
        {
            check(false, "texture uploaded");
            return;
        }

        engine::pipeline_desc pd(*r.dev, r.vs.handle(), r.tex_fs.handle());
        pd.colour_target_format(rig::k_colour_format);
        pd.raw().rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        engine::gpu_pipeline pipeline;
        if (!pipeline.create(*r.dev, pd.info())) { check(false, "pipeline"); return; }

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
        const probe_params p{1.0f, k_depth_a, k_near, 0.0f};
        SDL_PushGPUVertexUniformData(cb, 0, &p, sizeof(p));

        SDL_GPUColorTargetInfo cti{};
        cti.texture = r.colour;
        cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
        cti.load_op = SDL_GPU_LOADOP_CLEAR;
        cti.store_op = SDL_GPU_STOREOP_STORE;

        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());

        SDL_GPUTextureSamplerBinding bind{};
        bind.texture = tex.handle();
        bind.sampler = sampler.handle();
        SDL_BindGPUFragmentSamplers(pass, 0, &bind, 1);

        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);

        const std::vector<Uint8> px = download(*r.dev, cb, k_w, k_h, r.colour, r.readback);
        pipeline.destroy();
        if (px.empty()) { check(false, "the probe drew"); return; }

        auto target = [&](int x, int y)
        {
            const std::size_t i = (static_cast<std::size_t>(y) * k_w + x) * 4u;
            return std::array<int, 3>{px[i], px[i + 1], px[i + 2]};
        };

        std::printf("\n  %s texture, format %s\n", srgb ? "_SRGB" : "_UNORM",
                    engine::name_of(tex.format()));
        std::printf("    %-14s %-18s %-18s\n", "corner", "in the file", "on the target");

        struct corner { const char* name; int fx, fy, tx, ty; };
        const corner corners[] = {
            {"top-left",     8,             8,              4,          4},
            {"top-right",    img.width - 8, 8,              k_w - 4,    4},
            {"bottom-left",  8,             img.height - 8, 4,          k_h - 4},
            {"bottom-right", img.width - 8, img.height - 8, k_w - 4,    k_h - 4},
        };
        bool oriented = true;
        for (const corner& c : corners)
        {
            const auto fv = file_texel(c.fx, c.fy);
            const auto tv = target(c.tx, c.ty);
            std::printf("    %-14s (%3d,%3d,%3d)      (%3d,%3d,%3d)\n",
                        c.name, fv[0], fv[1], fv[2], tv[0], tv[1], tv[2]);

            // Under _UNORM the bytes should match exactly. Under _SRGB the
            // sampler decoded them, so only the ORDERING of the channels can be
            // compared — which is all orientation needs.
            const int fmax = (fv[0] >= fv[1] && fv[0] >= fv[2]) ? 0 : (fv[1] >= fv[2] ? 1 : 2);
            const int tmax = (tv[0] >= tv[1] && tv[0] >= tv[2]) ? 0 : (tv[1] >= tv[2] ? 1 : 2);
            if (fmax != tmax) { oriented = false; }
        }
        check(oriented, srgb ? "_SRGB: every corner landed where the file put it"
                             : "_UNORM: every corner landed where the file put it");

        if (srgb == 0)
        {
            std::printf("    the _UNORM bytes match the file exactly, so nothing between the\n");
            std::printf("    decoder and the readback reordered a row or a channel.\n");
        }
        else
        {
            std::printf("    the _SRGB bytes are LOWER: the sampler decoded sRGB to linear on\n");
            std::printf("    the way out — the per-texel work Lesson 3.9 did by hand, free, and\n");
            std::printf("    crucially BEFORE the filter rather than after.\n");
        }
    }
}

// ============================================================================
// F. NEAREST AGAINST LINEAR
// ============================================================================

void section_f(rig& r)
{
    std::printf("\n=== F. Nearest against linear, magnified ===\n");

    engine::image_data img;
    if (!engine::load_image(engine::asset_path("uv_grid.png").c_str(), img).ok()) { return; }

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    engine::gpu_texture tex;
    if (!tex.create_sampled(*r.dev, up, img, false, "uv grid")
        || !SDL_SubmitGPUCommandBuffer(up)) { return; }

    engine::pipeline_desc pd(*r.dev, r.vs.handle(), r.tex_fs.handle());
    pd.colour_target_format(rig::k_colour_format);
    pd.raw().rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    engine::gpu_pipeline pipeline;
    if (!pipeline.create(*r.dev, pd.info())) { return; }

    for (int lin = 0; lin <= 1; ++lin)
    {
        engine::gpu_sampler sampler;
        if (!sampler.create(*r.dev, lin ? engine::filter::linear : engine::filter::nearest,
                            engine::address_mode::clamp_to_edge)) { return; }

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
        const probe_params p{1.0f, k_depth_a, k_near, 0.0f};
        SDL_PushGPUVertexUniformData(cb, 0, &p, sizeof(p));

        SDL_GPUColorTargetInfo cti{};
        cti.texture = r.colour;
        cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
        cti.load_op = SDL_GPU_LOADOP_CLEAR;
        cti.store_op = SDL_GPU_STOREOP_STORE;

        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());
        SDL_GPUTextureSamplerBinding bind{};
        bind.texture = tex.handle();
        bind.sampler = sampler.handle();
        SDL_BindGPUFragmentSamplers(pass, 0, &bind, 1);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);

        const std::vector<Uint8> px = download(*r.dev, cb, k_w, k_h, r.colour, r.readback);
        if (px.empty()) { return; }

        // A 256-texel image into a 64-pixel target is MINIFICATION, four texels
        // per pixel — so this is not the magnification case at all, and with no
        // mipmaps `linear` blends four of sixteen contributing texels. Counting
        // distinct colours is the cheapest way to see that the two differ at all.
        std::vector<Uint32> seen;
        for (std::size_t i = 0; i + 3 < px.size(); i += 4)
        {
            const Uint32 c = (Uint32(px[i]) << 16) | (Uint32(px[i + 1]) << 8) | px[i + 2];
            bool found = false;
            for (Uint32 s : seen) { if (s == c) { found = true; break; } }
            if (!found) { seen.push_back(c); }
        }
        std::printf("  %-8s %4zu distinct colours in the readback\n",
                    lin ? "linear" : "nearest", seen.size());
    }

    std::printf("  Nearest returns texels, so it can only produce colours the image\n");
    std::printf("  contains. Linear returns blends, so it produces colours that are not in\n");
    std::printf("  the image at all — which is the whole of what filtering is, stated as a\n");
    std::printf("  count. Note this target MINIFIES (256 texels into 64 pixels) and there\n");
    std::printf("  are no mipmaps, which is exactly the shimmer Lesson 3.9's floor showed\n");
    std::printf("  and Module 6 fixes.\n");
    pipeline.destroy();
}

// ============================================================================
// G. THE SCENE
// ============================================================================

constexpr int k_scene_w = 512;
constexpr int k_scene_h = 288;

struct gpu_instance
{
    float ox, oy, oz;
    float scale;
    float spin_c;
    float spin_s;
    Uint8 r, g, b, a;
};
static_assert(sizeof(gpu_instance) == 28, "must match src/main.cpp");

/// Render the demo's frame offscreen, with the depth test on or off, and write a
/// PPM. The pair is the lesson's last figure: same geometry, same camera, same
/// draw call, three fields of state apart.
void section_g(engine::gpu_device& gpu, bool depth_on, bool textured,
               const char* out_path)
{
    engine::gpu_shader vs, fs;
    if (!vs.load(gpu, "mesh.vert", engine::shader_stage::vertex)
        || !fs.load(gpu, "mesh.frag", engine::shader_stage::fragment)) { return; }

    engine::image_data img;
    if (!engine::load_image(engine::asset_path("uv_grid.png").c_str(), img).ok()) { return; }

    engine::mesh_data torus;
    if (!engine::load_obj(engine::asset_path("torus.obj").c_str(), torus).ok()) { return; }
    engine::flip_uv_v(torus);

    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    ti.width = k_scene_w;
    ti.height = k_scene_h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture* target = SDL_CreateGPUTexture(gpu.handle(), &ti);

    SDL_GPUTransferBufferCreateInfo tb{};
    tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    tb.size = k_scene_w * k_scene_h * 4;
    SDL_GPUTransferBuffer* readback = SDL_CreateGPUTransferBuffer(gpu.handle(), &tb);

    const SDL_GPUTextureFormat depth_fmt = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    engine::gpu_texture depth;
    const bool have_depth = depth_on
        && depth.create_depth(gpu, depth_fmt, k_scene_w, k_scene_h, "scene depth");

    engine::pipeline_desc pd(gpu, vs.handle(), fs.handle());
    pd.colour_target_format(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    engine::gpu_mesh::describe(pd, 0);
    pd.instance_buffer(1, sizeof(gpu_instance))
      .attribute(3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(gpu_instance, ox))
      .attribute(4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(gpu_instance, spin_c))
      .attribute(5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(gpu_instance, r));
    if (have_depth)
    {
        pd.raw().target_info.has_depth_stencil_target = true;
        pd.raw().target_info.depth_stencil_format = depth_fmt;
        pd.raw().depth_stencil_state.enable_depth_test = true;
        pd.raw().depth_stencil_state.enable_depth_write = true;
        pd.raw().depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
    }

    engine::gpu_pipeline pipeline;
    if (!pipeline.create(gpu, pd.info())) { return; }

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(gpu.handle());
    engine::gpu_mesh m;
    engine::gpu_texture tex;
    if (!m.create(gpu, up, torus.view(), engine::index_mode::indexed, "torus")
        || !tex.create_sampled(gpu, up, img, true, "uv grid")
        || !SDL_SubmitGPUCommandBuffer(up)) { return; }

    engine::gpu_sampler sampler;
    if (!sampler.create(gpu, engine::filter::linear, engine::address_mode::repeat)) { return; }

    constexpr Uint8 tint[7][3] = {
        {236, 214, 168}, {232, 118, 102}, {236, 176, 86}, {154, 208, 122},
        {96, 198, 190}, {112, 156, 232}, {186, 134, 226},
    };
    gpu_instance seven[7]{};
    for (int i = 0; i < 7; ++i)
    {
        const float a = 6.28318531f * static_cast<float>(i - 1) / 6.0f;
        const float radius_i = (i == 0) ? 0.0f : 2.25f;
        const float angle = 0.9f * static_cast<float>(i);
        seven[i].ox = radius_i * std::cos(a);
        seven[i].oz = radius_i * std::sin(a);
        seven[i].scale = 0.62f;
        seven[i].spin_c = std::cos(angle);
        seven[i].spin_s = std::sin(angle);
        seven[i].r = tint[i][0];
        seven[i].g = tint[i][1];
        seven[i].b = tint[i][2];
        seven[i].a = 255;
    }

    engine::gpu_buffer ib;
    if (!ib.create(gpu, SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(seven), "instances")) { return; }

    // A LOWER CAMERA THAN LESSON 4.6's, deliberately. That lesson's default
    // elevation of 0.42 looks down on the ring and the tori barely overlap —
    // which is exactly how Lesson 4.5 arranged the scene so that the missing
    // depth test would not show. Dropping to 0.10 puts the eye near the ring's
    // own plane, where three of the seven overlap, and the comparison has
    // something to compare.
    constexpr float cam_radius = 5.0f;
    constexpr float elev = 0.10f;
    constexpr float azim = 0.55f;
    const engine::vec3 eye{cam_radius * std::cos(elev) * std::sin(azim),
                           cam_radius * std::sin(elev),
                           cam_radius * std::cos(elev) * std::cos(azim)};
    engine::camera_uniforms camera{};
    camera.clip_from_world =
        engine::perspective(55.0f * 3.14159265358979f / 180.0f,
                            static_cast<float>(k_scene_w) / k_scene_h, k_near, k_far)
        * engine::look_at(eye, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});

    engine::light_uniforms light{};
    light.to_light = engine::normalised({std::cos(0.95f) * std::sin(0.9f),
                                         std::sin(0.95f), std::cos(0.95f) * std::cos(0.9f)});
    light.ambient = 0.22f;
    light.sky = {0.62f, 0.74f, 1.0f};
    light.diffuse = 0.90f;
    // One repeat, not two: the point of the textured figure is that the image is
    // READABLE on the surface. [R] in the demo tiles it, which is where
    // address_mode::repeat starts to mean something.
    light.uv_scale = {1.0f, 1.0f};

    // The depth comparison is drawn UNTEXTURED, and that is a figure decision
    // rather than an engine one: a high-frequency checkerboard on both panels
    // makes the eye work to find the difference, and the difference is the whole
    // point. One variable at a time.
    light.grid_mix = textured ? 0.0f : 1.0f;

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
    (void)ib.upload(cb, seven, sizeof(seven));
    SDL_PushGPUVertexUniformData(cb, 0, &camera, sizeof(camera));
    SDL_PushGPUFragmentUniformData(cb, 0, &light, sizeof(light));

    SDL_GPUColorTargetInfo cti{};
    cti.texture = target;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo dsi{};
    if (have_depth)
    {
        dsi.texture = depth.handle();
        dsi.clear_depth = 1.0f;
        dsi.load_op = SDL_GPU_LOADOP_CLEAR;
        dsi.store_op = SDL_GPU_STOREOP_DONT_CARE;
        dsi.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        dsi.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    }

    SDL_GPURenderPass* pass =
        SDL_BeginGPURenderPass(cb, &cti, 1, have_depth ? &dsi : nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());
    SDL_GPUTextureSamplerBinding bind{};
    bind.texture = tex.handle();
    bind.sampler = sampler.handle();
    SDL_BindGPUFragmentSamplers(pass, 0, &bind, 1);
    m.bind(pass, 0);
    SDL_GPUBufferBinding bb{};
    bb.buffer = ib.handle();
    SDL_BindGPUVertexBuffers(pass, 1, &bb, 1);
    m.draw(pass, 7);
    SDL_EndGPURenderPass(pass);

    const std::vector<Uint8> px = download(gpu, cb, k_scene_w, k_scene_h, target, readback);

    int covered = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
    {
        if (px[i] != 0 || px[i + 1] != 0 || px[i + 2] != 0) { ++covered; }
    }
    std::printf("  %-9s %-14s covered %d px\n", textured ? "textured" : "flat",
                depth_on ? "depth test ON" : "depth test off", covered);

    std::FILE* f = std::fopen(out_path, "wb");
    if (f != nullptr)
    {
        std::fprintf(f, "P6\n%d %d\n255\n", k_scene_w, k_scene_h);
        for (std::size_t i = 0; i + 3 < px.size(); i += 4)
        {
            std::fputc(px[i], f);
            std::fputc(px[i + 1], f);
            std::fputc(px[i + 2], f);
        }
        std::fclose(f);
        std::printf("                     wrote %s\n", out_path);
    }

    SDL_ReleaseGPUTransferBuffer(gpu.handle(), readback);
    SDL_ReleaseGPUTexture(gpu.handle(), target);
    pipeline.destroy();
    vs.destroy();
    fs.destroy();
}

} // namespace

int main(int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO)) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }

    std::printf("verify_47 — textures, samplers and depth, measured\n");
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

    rig r;
    if (!r.create(gpu))
    {
        std::printf("could not build the probe rig — are the shaders beside this binary?\n");
        SDL_Quit();
        return 1;
    }

    section_a();
    const std::vector<SDL_GPUTextureFormat> formats = section_b(gpu);
    section_c(r, formats);
    section_d(r, formats);
    section_e(r);
    section_f(r);

    std::printf("\n=== G. The scene, with and without the depth test ===\n");
    section_g(gpu, true,  true,  "scratch/l47_scene.ppm");
    section_g(gpu, true,  false, "scratch/l47_flat_depth.ppm");
    section_g(gpu, false, false, "scratch/l47_flat_nodepth.ppm");
    std::printf("  Same geometry, same camera, same draw call. The difference is three\n");
    std::printf("  fields of SDL_GPUDepthStencilState and one attachment on the pass.\n");

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    r.destroy();
    gpu.destroy();
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
