// scratch/verify_42.cpp — the numeric harness behind Lesson 4.2.
//
//   A. WHAT THE DEVICE ACTUALLY IS. Drivers present, driver chosen, shader
//      formats asked for against shader formats granted.
//   B. A FLOAT CLEAR BECOMES BYTES. What SDL_FColor{0.5, ...} lands as in an
//      R8G8B8A8_UNORM target, and in an _UNORM_SRGB one. The gamma question,
//      settled by measurement three modules before Module 6 argues it.
//   C. RECORDING IS NOT EXECUTING. Time to record, time to submit, time for the
//      work to actually finish. The whole lesson is this ratio.
//   D. THE FENCE IS THE CONTRACT. Read the downloaded bytes before waiting on the
//      fence and count how often they are wrong.
//   E. STALL AGAINST PIPELINE. The same work, submitted N times, waiting on every
//      fence versus waiting on the last one.
//   F. YOUR FRAMEBUFFER AS A GPU TEXTURE. Upload -> blit -> download, checked
//      byte for byte against the source, and timed.
//   G. THE OBJECT MODEL, COUNTED. Enumerator parity between the types Module 3
//      built and the SDL_GPU types they were shaped after.
//
// Build (SDL3 headers and library come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_42.cpp src/gfx/{colour,framebuffer,raster,texture,depth_buffer}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_42

#include "gfx/colour.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/gpu_present.hpp"
#include "gfx/raster.hpp"
#include "gfx/texture.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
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

// ---- Timing ----------------------------------------------------------------
// SDL_GetPerformanceCounter is the same clock core/clock.cpp uses. Lesson 3.10
// measured its resolution on this machine at 41.667 ns per tick, which is three
// orders of magnitude finer than anything measured here.

double now_ms()
{
    static const double period =
        1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    return static_cast<double>(SDL_GetPerformanceCounter()) * period;
}

// ---- Small SDL_GPU helpers used by several sections ------------------------

SDL_GPUTexture* make_texture(SDL_GPUDevice* dev, SDL_GPUTextureFormat fmt,
                             SDL_GPUTextureUsageFlags usage, Uint32 w, Uint32 h)
{
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = fmt;
    info.usage = usage;
    info.width = w;
    info.height = h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture* t = SDL_CreateGPUTexture(dev, &info);
    if (t == nullptr) { std::printf("    SDL_CreateGPUTexture: %s\n", SDL_GetError()); }
    return t;
}

SDL_GPUTransferBuffer* make_transfer(SDL_GPUDevice* dev,
                                     SDL_GPUTransferBufferUsage usage, Uint32 size)
{
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = usage;
    info.size = size;
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &info);
    if (tb == nullptr) { std::printf("    SDL_CreateGPUTransferBuffer: %s\n", SDL_GetError()); }
    return tb;
}

/// Clear `tex` to `c` in its own render pass. No shader, no pipeline, no draw —
/// a load op is a real GPU operation and it is all §B needs.
void record_clear(SDL_GPUCommandBuffer* cb, SDL_GPUTexture* tex, SDL_FColor c)
{
    SDL_GPUColorTargetInfo cti{};
    cti.texture = tex;
    cti.clear_color = c;
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
    SDL_EndGPURenderPass(pass);
}

void record_download(SDL_GPUCommandBuffer* cb, SDL_GPUTexture* tex,
                     SDL_GPUTransferBuffer* tb, Uint32 w, Uint32 h)
{
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = tex;
    src.w = w;
    src.h = h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = tb;
    dst.pixels_per_row = w;
    dst.rows_per_layer = h;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
}

/// Submit and block until the GPU says it is finished. Returns false on failure.
bool submit_and_wait(SDL_GPUDevice* dev, SDL_GPUCommandBuffer* cb)
{
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr)
    {
        std::printf("    submit: %s\n", SDL_GetError());
        return false;
    }
    const bool ok = SDL_WaitForGPUFences(dev, true, &fence, 1);
    SDL_ReleaseGPUFence(dev, fence);
    return ok;
}

// ============================================================================
// A. WHAT THE DEVICE ACTUALLY IS
// ============================================================================

const char* fmt_name(SDL_GPUShaderFormat f)
{
    switch (f)
    {
    case SDL_GPU_SHADERFORMAT_PRIVATE:  return "PRIVATE";
    case SDL_GPU_SHADERFORMAT_SPIRV:    return "SPIRV";
    case SDL_GPU_SHADERFORMAT_DXBC:     return "DXBC";
    case SDL_GPU_SHADERFORMAT_DXIL:     return "DXIL";
    case SDL_GPU_SHADERFORMAT_MSL:      return "MSL";
    case SDL_GPU_SHADERFORMAT_METALLIB: return "METALLIB";
    default:                            return "?";
    }
}

void print_formats(SDL_GPUShaderFormat mask)
{
    bool first = true;
    for (Uint32 bit = 1; bit <= SDL_GPU_SHADERFORMAT_METALLIB; bit <<= 1)
    {
        if ((mask & bit) != 0u)
        {
            std::printf("%s%s", first ? "" : " | ", fmt_name(bit));
            first = false;
        }
    }
    if (first) { std::printf("(none)"); }
}

void section_a(SDL_GPUDevice* dev, SDL_GPUShaderFormat asked)
{
    std::printf("\n=== A. What the device actually is ===\n");

    const int n = SDL_GetNumGPUDrivers();
    std::printf("  compiled-in GPU drivers: %d\n", n);
    for (int i = 0; i < n; ++i)
    {
        std::printf("    [%d] %s\n", i, SDL_GetGPUDriver(i));
    }

    std::printf("  driver chosen           : %s\n", SDL_GetGPUDeviceDriver(dev));

    const SDL_GPUShaderFormat granted = SDL_GetGPUShaderFormats(dev);
    std::printf("  shader formats asked for: 0x%02x  ", static_cast<unsigned>(asked));
    print_formats(asked);
    std::printf("\n  shader formats granted  : 0x%02x  ", static_cast<unsigned>(granted));
    print_formats(granted);
    std::printf("\n");

    check(granted != 0, "the device grants at least one shader format");
    check((granted & asked) != 0,
          "the granted set overlaps what we asked for (otherwise no shader could load)");
    std::printf("  note: granted is what the DEVICE supports, not the mask we passed —\n"
                "        the two differ whenever the backend supports a format we did not name.\n");
}

// ============================================================================
// B. A FLOAT CLEAR BECOMES BYTES
// ============================================================================

/// Clear a 1x1 target of `fmt` to `c`, download it, return the four bytes.
bool clear_to_bytes(SDL_GPUDevice* dev, SDL_GPUTextureFormat fmt, SDL_FColor c,
                    Uint8 out[4])
{
    SDL_GPUTexture* tex = make_texture(dev, fmt, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1, 1);
    if (tex == nullptr) { return false; }
    SDL_GPUTransferBuffer* tb = make_transfer(dev, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, 4);
    if (tb == nullptr) { SDL_ReleaseGPUTexture(dev, tex); return false; }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
    record_clear(cb, tex, c);
    record_download(cb, tex, tb, 1, 1);
    const bool ok = submit_and_wait(dev, cb);

    if (ok)
    {
        const Uint8* p = static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(dev, tb, false));
        std::memcpy(out, p, 4);
        SDL_UnmapGPUTransferBuffer(dev, tb);
    }

    SDL_ReleaseGPUTransferBuffer(dev, tb);
    SDL_ReleaseGPUTexture(dev, tex);
    return ok;
}

void section_b(SDL_GPUDevice* dev)
{
    std::printf("\n=== B. A float clear becomes bytes ===\n");

    const float values[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};

    std::printf("\n  R8G8B8A8_UNORM — no transfer function anywhere\n");
    std::printf("    %-8s %-8s %-8s %-8s\n", "float", "byte", "v*255", "srgb(v)");
    int unorm_matches_linear = 0;
    for (float v : values)
    {
        Uint8 px[4] = {0, 0, 0, 0};
        if (!clear_to_bytes(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                            SDL_FColor{v, v, v, 1.0f}, px))
        {
            return;
        }
        const int naive = static_cast<int>(std::lround(v * 255.0f));
        const int srgb = engine::linear_to_srgb_u8(v);
        std::printf("    %-8.4f %-8u %-8d %-8d\n", v, px[0], naive, srgb);
        if (px[0] == naive) { ++unorm_matches_linear; }
    }
    check(unorm_matches_linear == 5,
          "every UNORM clear byte equals round(v * 255) — the float is written as-is");

    // The same clears into an sRGB-encoded target. If the format is supported,
    // the hardware applies the ENCODE on write, so the same float lands elsewhere.
    const bool srgb_ok = SDL_GPUTextureSupportsFormat(
        dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
        SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    std::printf("\n  R8G8B8A8_UNORM_SRGB supported as a colour target: %s\n",
                srgb_ok ? "yes" : "no");

    if (srgb_ok)
    {
        std::printf("    %-8s %-8s %-8s %-8s %-8s\n",
                    "float", "byte", "v*255", "srgb(v)", "verdict");
        int srgb_matches = 0;
        for (float v : values)
        {
            Uint8 px[4] = {0, 0, 0, 0};
            if (!clear_to_bytes(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
                                SDL_FColor{v, v, v, 1.0f}, px))
            {
                return;
            }
            const int naive = static_cast<int>(std::lround(v * 255.0f));
            const int srgb = engine::linear_to_srgb_u8(v);
            const bool is_srgb = std::abs(static_cast<int>(px[0]) - srgb) <= 1;
            std::printf("    %-8.4f %-8u %-8d %-8d %s\n", v, px[0], naive, srgb,
                        is_srgb ? "encoded" : (px[0] == naive ? "raw" : "neither"));
            if (is_srgb) { ++srgb_matches; }
        }
        check(srgb_matches == 5,
              "every _UNORM_SRGB clear byte matches engine::linear_to_srgb_u8 to within 1 code");
    }

    // ALPHA. The sRGB formats are named "_UNORM_SRGB" without qualification, so it
    // is worth checking whether the encode reaches the alpha channel too. It
    // should not — alpha is a coverage fraction, not a colour — but "should not"
    // is not a measurement.
    if (srgb_ok)
    {
        std::printf("\n  Does the sRGB encode reach ALPHA?\n");
        Uint8 px[4] = {0, 0, 0, 0};
        if (clear_to_bytes(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
                           SDL_FColor{0.5f, 0.5f, 0.5f, 0.5f}, px))
        {
            std::printf("    clear (0.5, 0.5, 0.5, 0.5) -> R %u  A %u"
                        "   (linear would be 128, encoded 188)\n", px[0], px[3]);
            check(px[0] == 188 && px[3] == 128,
                  "the encode applies to RGB only; alpha stays linear");
        }
    }

    // Out of range. UNORM cannot store anything outside [0,1]; the question is
    // whether the value is clamped or wraps.
    std::printf("\n  Out of range, into R8G8B8A8_UNORM\n");
    const float wild[] = {-0.5f, 1.5f};
    for (float v : wild)
    {
        Uint8 px[4] = {0, 0, 0, 0};
        if (!clear_to_bytes(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                            SDL_FColor{v, v, v, 1.0f}, px))
        {
            return;
        }
        std::printf("    %-8.4f -> %u\n", v, px[0]);
        check(px[0] == (v < 0.0f ? 0u : 255u), "clamped, not wrapped");
    }
}

// ============================================================================
// C. RECORDING IS NOT EXECUTING
// ============================================================================

/// A workload big enough to take milliseconds: `blits` full-size copies of a
/// 2048x2048 texture. Every blit reads 16 MB and writes 16 MB.
struct workload
{
    SDL_GPUTexture* src = nullptr;   ///< SAMPLER — a blit reads it
    SDL_GPUTexture* dst = nullptr;   ///< COLOR_TARGET — a blit writes it
    Uint32 side = 2048;

    bool create(SDL_GPUDevice* dev)
    {
        src = make_texture(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                           SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                           side, side);
        dst = make_texture(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                           SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
                           side, side);
        return src != nullptr && dst != nullptr;
    }

    void destroy(SDL_GPUDevice* dev)
    {
        SDL_ReleaseGPUTexture(dev, src);
        SDL_ReleaseGPUTexture(dev, dst);
    }

    /// Fill both textures with NOISE rather than a flat clear.
    ///
    /// This is not decoration. Apple, AMD and NVIDIA all store render targets in a
    /// losslessly compressed form, and a texture cleared to one colour compresses
    /// to almost nothing — so copying it moves almost no bytes, and the "bandwidth"
    /// computed from its nominal size is fiction. Noise cannot be compressed, so
    /// the copy has to move every byte it claims to.
    bool fill_with_noise(SDL_GPUDevice* dev)
    {
        const Uint32 bytes = side * side * 4;
        SDL_GPUTransferBuffer* tb = make_transfer(dev, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes);
        if (tb == nullptr) { return false; }

        Uint32* p = static_cast<Uint32*>(SDL_MapGPUTransferBuffer(dev, tb, false));
        Uint32 state = 0x9E3779B9u;
        for (Uint32 i = 0; i < side * side; ++i)
        {
            // xorshift32 — cheap, and its output has no exploitable structure.
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            p[i] = state | 0xFF000000u;
        }
        SDL_UnmapGPUTransferBuffer(dev, tb);

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
        for (SDL_GPUTexture* t : {src, dst})
        {
            SDL_GPUTextureTransferInfo source{};
            source.transfer_buffer = tb;
            source.pixels_per_row = side;
            source.rows_per_layer = side;
            SDL_GPUTextureRegion region{};
            region.texture = t;
            region.w = side;
            region.h = side;
            region.d = 1;
            SDL_UploadToGPUTexture(copy, &source, &region, false);
        }
        SDL_EndGPUCopyPass(copy);
        const bool ok = submit_and_wait(dev, cb);

        SDL_ReleaseGPUTransferBuffer(dev, tb);
        return ok;
    }

    /// PING-PONG, and the reason matters. Blitting the same source to the same
    /// destination N times in a row is N copies of one answer, and a driver is
    /// entitled to notice. Alternating direction makes blit i+1 depend on the
    /// result of blit i, so the chain cannot be shortened, reordered or elided —
    /// the first version of this harness measured 763 GB/s on a machine whose
    /// memory bus tops out at 273, which is how the elision was caught.
    void record(SDL_GPUCommandBuffer* cb, int blits) const
    {
        for (int i = 0; i < blits; ++i)
        {
            SDL_GPUBlitInfo info{};
            info.source.texture = (i % 2 == 0) ? src : dst;
            info.source.w = side;
            info.source.h = side;
            info.destination.texture = (i % 2 == 0) ? dst : src;
            info.destination.w = side;
            info.destination.h = side;
            info.load_op = SDL_GPU_LOADOP_DONT_CARE;
            info.filter = SDL_GPU_FILTER_NEAREST;
            SDL_BlitGPUTexture(cb, &info);
        }
    }

    double megabytes(int blits) const
    {
        // Read + write, per blit.
        return 2.0 * static_cast<double>(side) * side * 4.0 * blits / (1024.0 * 1024.0);
    }
};

void section_c(SDL_GPUDevice* dev)
{
    std::printf("\n=== C. Recording is not executing ===\n");

    workload w;
    if (!w.create(dev)) { return; }
    if (!w.fill_with_noise(dev)) { return; }

    const int blits = 48;

    // Warm up: the first submission on a fresh device pays for pipeline and
    // allocator creation inside SDL, which is not what this section measures.
    for (int i = 0; i < 3; ++i)
    {
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        w.record(cb, blits);
        submit_and_wait(dev, cb);
    }

    const int trials = 10;
    double t_acquire = 0.0, t_record = 0.0, t_submit = 0.0, t_wait = 0.0;

    for (int i = 0; i < trials; ++i)
    {
        const double t0 = now_ms();
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        const double t1 = now_ms();
        w.record(cb, blits);
        const double t2 = now_ms();
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
        const double t3 = now_ms();
        SDL_WaitForGPUFences(dev, true, &fence, 1);
        const double t4 = now_ms();
        SDL_ReleaseGPUFence(dev, fence);

        t_acquire += t1 - t0;
        t_record  += t2 - t1;
        t_submit  += t3 - t2;
        t_wait    += t4 - t3;
    }

    t_acquire /= trials;
    t_record  /= trials;
    t_submit  /= trials;
    t_wait    /= trials;

    const double cpu = t_acquire + t_record + t_submit;
    std::printf("  workload: %d blits of %ux%u (%.0f MB of traffic)\n",
                blits, w.side, w.side, w.megabytes(blits));
    std::printf("    SDL_AcquireGPUCommandBuffer   %8.4f ms\n", t_acquire);
    std::printf("    %2d x SDL_BlitGPUTexture       %8.4f ms   (%.4f ms each)\n",
                blits, t_record, t_record / blits);
    std::printf("    SDL_SubmitGPUCommandBuffer..  %8.4f ms\n", t_submit);
    std::printf("    ------------------------------------------\n");
    std::printf("    all CPU-side calls            %8.4f ms\n", cpu);
    std::printf("    SDL_WaitForGPUFences          %8.4f ms   <- when the work happened\n",
                t_wait);
    std::printf("    ratio wait : cpu              %8.2fx\n", t_wait / cpu);
    std::printf("    effective bandwidth           %8.1f GB/s\n",
                w.megabytes(blits) / 1024.0 / (t_wait / 1000.0));

    check(t_wait > cpu,
          "the wait dominates every CPU-side call put together");
    check(t_record / blits < 0.05,
          "recording one blit costs well under 50 us — it is a memcpy into a list");

    w.destroy(dev);

    // ---- Is the number believable? -----------------------------------------
    // A bandwidth figure above the machine's memory bus is a measurement bug, not
    // a fast machine. Two things were wrong with the first version of this test,
    // and the sweep below is what found the second one:
    //
    //   1. Blitting src -> dst N times is N copies of one answer. Fixed by
    //      ping-ponging, so blit i+1 depends on blit i.
    //   2. Both textures were CLEARED TO A FLAT COLOUR, and a flat texture
    //      compresses to nearly nothing in the GPU's lossless render-target
    //      compression. The copy was real; the bytes were not. Fixed by filling
    //      with noise — and both variants are reported here, because the gap
    //      between them is the measurement.
    std::printf("\n  Same test at four sizes, flat colour against noise\n");
    std::printf("    %-10s %-12s %-14s %-14s %-8s\n",
                "size", "MB/texture", "flat GB/s", "noise GB/s", "ratio");
    for (Uint32 side : {512u, 1024u, 2048u, 4096u})
    {
        workload s;
        s.side = side;
        if (!s.create(dev)) { continue; }

        // Keep the total traffic roughly constant across sizes, so every row is
        // the same number of bytes moved and only the footprint changes.
        const int n = static_cast<int>(3072ull * 1024 * 1024 / (2ull * side * side * 4));

        // `content` 0 = flat clear, 1 = noise. Same code path, same byte count,
        // and the only difference is whether the bytes are compressible.
        double gbs[2] = {0.0, 0.0};
        for (int content = 0; content < 2; ++content)
        {
            if (content == 0)
            {
                SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
                record_clear(cb, s.src, SDL_FColor{0.2f, 0.4f, 0.6f, 1.0f});
                record_clear(cb, s.dst, SDL_FColor{0.6f, 0.4f, 0.2f, 1.0f});
                submit_and_wait(dev, cb);
            }
            else if (!s.fill_with_noise(dev))
            {
                continue;
            }

            for (int warm = 0; warm < 2; ++warm)
            {
                SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
                s.record(cb, n);
                submit_and_wait(dev, cb);
            }

            double best = 1e30;
            for (int i = 0; i < 5; ++i)
            {
                SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
                s.record(cb, n);
                const double t0 = now_ms();
                SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
                SDL_WaitForGPUFences(dev, true, &f, 1);
                SDL_ReleaseGPUFence(dev, f);
                best = std::min(best, now_ms() - t0);
            }
            gbs[content] = s.megabytes(n) / 1024.0 / (best / 1000.0);
        }

        const double per_tex = static_cast<double>(side) * side * 4.0 / (1024.0 * 1024.0);
        std::printf("    %4ux%-5u %-12.2f %-14.1f %-14.1f %-8.2fx\n",
                    side, side, per_tex, gbs[0], gbs[1],
                    gbs[1] > 0.0 ? gbs[0] / gbs[1] : 0.0);
        s.destroy(dev);
    }
}

// ============================================================================
// D. THE FENCE IS THE CONTRACT
// ============================================================================

void section_d(SDL_GPUDevice* dev)
{
    std::printf("\n=== D. The fence is the contract ===\n");

    const Uint32 side = 256;
    const Uint32 bytes = side * side * 4;

    SDL_GPUTexture* tex = make_texture(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                       SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, side, side);
    SDL_GPUTransferBuffer* tb = make_transfer(dev, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes);
    if (tex == nullptr || tb == nullptr) { return; }

    const int trials = 64;
    int early_wrong = 0;
    int late_wrong = 0;

    for (int i = 0; i < trials; ++i)
    {
        // A different colour every trial, so "stale" is detectable: the byte we
        // expect this time never equals the byte the last trial left behind.
        const Uint8 want = static_cast<Uint8>(1 + (i * 3) % 250);
        const float v = static_cast<float>(want) / 255.0f;

        // Poison the transfer buffer, so "not written yet" is visible as 0xAB
        // rather than as whatever happened to be there.
        {
            void* p = SDL_MapGPUTransferBuffer(dev, tb, false);
            std::memset(p, 0xAB, bytes);
            SDL_UnmapGPUTransferBuffer(dev, tb);
        }

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        record_clear(cb, tex, SDL_FColor{v, v, v, 1.0f});
        record_download(cb, tex, tb, side, side);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
        if (fence == nullptr) { break; }

        // *** DELIBERATELY WRONG ***  Read before the fence says the copy happened.
        {
            const Uint8* p = static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(dev, tb, false));
            if (p[0] != want) { ++early_wrong; }
            SDL_UnmapGPUTransferBuffer(dev, tb);
        }

        SDL_WaitForGPUFences(dev, true, &fence, 1);
        SDL_ReleaseGPUFence(dev, fence);

        // Correct: after the fence.
        {
            const Uint8* p = static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(dev, tb, false));
            if (p[0] != want) { ++late_wrong; }
            SDL_UnmapGPUTransferBuffer(dev, tb);
        }
    }

    std::printf("  %d trials, each clearing a %ux%u target to a known value\n",
                trials, side, side);
    std::printf("    read BEFORE the fence: wrong %d / %d  (%.0f%%)\n",
                early_wrong, trials, 100.0 * early_wrong / trials);
    std::printf("    read AFTER  the fence: wrong %d / %d  (%.0f%%)\n",
                late_wrong, trials, 100.0 * late_wrong / trials);

    check(late_wrong == 0, "after the fence, the data is there — every time");
    if (early_wrong == 0)
    {
        std::printf("    NOTE: the early read happened to be correct on this machine and this\n"
                    "          run. It is still a race: nothing in the API promised it.\n");
    }

    SDL_ReleaseGPUTransferBuffer(dev, tb);
    SDL_ReleaseGPUTexture(dev, tex);
}

// ============================================================================
// E. STALL AGAINST PIPELINE
// ============================================================================

void section_e(SDL_GPUDevice* dev)
{
    std::printf("\n=== E. Stall against pipeline ===\n");

    workload w;
    w.side = 1024;
    if (!w.create(dev)) { return; }
    if (!w.fill_with_noise(dev)) { return; }

    const int frames = 32;
    const int blits = 8;

    // Warm up.
    for (int i = 0; i < 4; ++i)
    {
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        w.record(cb, blits);
        submit_and_wait(dev, cb);
    }

    // Stalled: wait on every fence, like a readback every frame does.
    const double s0 = now_ms();
    for (int i = 0; i < frames; ++i)
    {
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        w.record(cb, blits);
        submit_and_wait(dev, cb);
    }
    const double stalled = now_ms() - s0;

    // Pipelined: submit everything, wait once at the end.
    const double p0 = now_ms();
    std::vector<SDL_GPUFence*> fences;
    fences.reserve(frames);
    for (int i = 0; i < frames; ++i)
    {
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        w.record(cb, blits);
        SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
        if (f != nullptr) { fences.push_back(f); }
    }
    SDL_WaitForGPUFences(dev, true, fences.data(), static_cast<Uint32>(fences.size()));
    for (SDL_GPUFence* f : fences) { SDL_ReleaseGPUFence(dev, f); }
    const double pipelined = now_ms() - p0;

    std::printf("  %d submissions of %d blits at %ux%u\n", frames, blits, w.side, w.side);
    std::printf("    wait on every fence : %8.3f ms  (%.3f ms per submission)\n",
                stalled, stalled / frames);
    std::printf("    wait on the last one: %8.3f ms  (%.3f ms per submission)\n",
                pipelined, pipelined / frames);
    std::printf("    speedup             : %8.2fx\n", stalled / pipelined);

    check(pipelined < stalled, "not waiting is faster than waiting — the CPU and GPU overlap");

    w.destroy(dev);
}

// ============================================================================
// F. YOUR FRAMEBUFFER AS A GPU TEXTURE
// ============================================================================

/// Draw something recognisable with the Module 3 rasterizer, so the round trip
/// has real pixels to preserve rather than a flat fill.
void draw_test_image(engine::framebuffer& fb)
{
    fb.clear(engine::pack_argb(12, 14, 20));

    for (int y = 0; y < fb.height(); y += 32)
    {
        for (int x = 0; x < fb.width(); x += 32)
        {
            const bool odd = ((x / 32) + (y / 32)) % 2 == 1;
            fb.fill_rect(x, y, 32, 32,
                         odd ? engine::pack_argb(40, 44, 56) : engine::pack_argb(22, 24, 32));
        }
    }

    engine::vertex a{};
    engine::vertex b{};
    engine::vertex c{};
    a.x = 120; a.y = 90;  a.z = 0.5f; a.colour = engine::pack_argb(235, 90, 80);
    b.x = 980; b.y = 160; b.z = 0.5f; b.colour = engine::pack_argb(90, 200, 120);
    c.x = 480; c.y = 620; c.z = 0.5f; c.colour = engine::pack_argb(90, 150, 235);

    engine::fill_style style;
    style.shade = engine::shading::vertex_colour;
    engine::fill_triangle(fb, a, b, c, style);
}

void section_f(SDL_GPUDevice* dev, int fb_w, int fb_h)
{
    std::printf("\n=== F. Your framebuffer as a GPU texture (%dx%d) ===\n", fb_w, fb_h);

    engine::framebuffer fb(fb_w, fb_h);
    draw_test_image(fb);

    const Uint32 w = static_cast<Uint32>(fb.width());
    const Uint32 h = static_cast<Uint32>(fb.height());
    const Uint32 bytes = w * h * 4;

    // What SDL says our framebuffer's pixel format is, in GPU terms. Asked, not
    // assumed: ARGB8888 is a PACKED 32-bit format, so its byte order depends on
    // endianness and the answer is SDL's to give.
    const SDL_GPUTextureFormat mapped =
        SDL_GetGPUTextureFormatFromPixelFormat(SDL_PIXELFORMAT_ARGB8888);
    std::printf("  SDL_PIXELFORMAT_ARGB8888 maps to GPU format enum %d\n",
                static_cast<int>(mapped));
    std::printf("    B8G8R8A8_UNORM is %d, R8G8B8A8_UNORM is %d\n",
                static_cast<int>(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM),
                static_cast<int>(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM));
    check(mapped == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,
          "our ARGB8888 framebuffer is a B8G8R8A8_UNORM texture, byte for byte");

    SDL_GPUTexture* src = make_texture(dev, mapped,
                                       SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    SDL_GPUTexture* dst = make_texture(dev, mapped,
                                       SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, w, h);
    SDL_GPUTransferBuffer* up = make_transfer(dev, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes);
    SDL_GPUTransferBuffer* down = make_transfer(dev, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes);
    if (src == nullptr || dst == nullptr || up == nullptr || down == nullptr) { return; }

    // ---- one round trip, checked byte for byte ----------------------------
    {
        void* p = SDL_MapGPUTransferBuffer(dev, up, false);
        std::memcpy(p, fb.data(), bytes);
        SDL_UnmapGPUTransferBuffer(dev, up);

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);

        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
        SDL_GPUTextureTransferInfo source{};
        source.transfer_buffer = up;
        source.pixels_per_row = w;
        source.rows_per_layer = h;
        SDL_GPUTextureRegion region{};
        region.texture = src;
        region.w = w;
        region.h = h;
        region.d = 1;
        SDL_UploadToGPUTexture(copy, &source, &region, false);
        SDL_EndGPUCopyPass(copy);

        SDL_GPUBlitInfo blit{};
        blit.source.texture = src;
        blit.source.w = w;
        blit.source.h = h;
        blit.destination.texture = dst;
        blit.destination.w = w;
        blit.destination.h = h;
        blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
        blit.filter = SDL_GPU_FILTER_NEAREST;
        SDL_BlitGPUTexture(cb, &blit);

        record_download(cb, dst, down, w, h);
        if (!submit_and_wait(dev, cb)) { return; }

        const Uint8* got = static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(dev, down, false));
        const int differing = std::memcmp(got, fb.data(), bytes) == 0 ? 0 : 1;
        SDL_UnmapGPUTransferBuffer(dev, down);

        std::printf("  %ux%u round trip: CPU -> transfer buffer -> texture -> blit -> texture"
                    " -> transfer buffer -> CPU\n", w, h);
        check(differing == 0,
              "the image comes back bit-identical: upload and 1:1 nearest blit are lossless");
    }

    // ---- what it costs -----------------------------------------------------
    const int trials = 60;

    double t_memcpy = 0.0;
    for (int i = 0; i < trials; ++i)
    {
        const double t0 = now_ms();
        void* p = SDL_MapGPUTransferBuffer(dev, up, true);
        std::memcpy(p, fb.data(), bytes);
        SDL_UnmapGPUTransferBuffer(dev, up);
        t_memcpy += now_ms() - t0;
    }
    t_memcpy /= trials;

    double t_frame = 0.0;
    for (int i = 0; i < trials; ++i)
    {
        const double t0 = now_ms();

        void* p = SDL_MapGPUTransferBuffer(dev, up, true);
        std::memcpy(p, fb.data(), bytes);
        SDL_UnmapGPUTransferBuffer(dev, up);

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
        SDL_GPUTextureTransferInfo source{};
        source.transfer_buffer = up;
        source.pixels_per_row = w;
        source.rows_per_layer = h;
        SDL_GPUTextureRegion region{};
        region.texture = src;
        region.w = w;
        region.h = h;
        region.d = 1;
        SDL_UploadToGPUTexture(copy, &source, &region, true);
        SDL_EndGPUCopyPass(copy);

        SDL_GPUBlitInfo blit{};
        blit.source.texture = src;
        blit.source.w = w;
        blit.source.h = h;
        blit.destination.texture = dst;
        blit.destination.w = w;
        blit.destination.h = h;
        blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
        blit.filter = SDL_GPU_FILTER_NEAREST;
        SDL_BlitGPUTexture(cb, &blit);

        submit_and_wait(dev, cb);
        t_frame += now_ms() - t0;
    }
    t_frame /= trials;

    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    std::printf("    memcpy into the mapped transfer buffer : %7.4f ms  (%.1f GB/s)\n",
                t_memcpy, mb / 1024.0 / (t_memcpy / 1000.0));
    std::printf("    whole upload + blit, fence waited      : %7.4f ms\n", t_frame);
    std::printf("    frame budget at 60 Hz is 16.667 ms; this is %.1f%% of it\n",
                100.0 * t_frame / 16.667);

    std::printf("  ");
    std::printf("(the fence wait above is the harness's, not a frame's — a real frame"
                " never blocks here)\n");
    check(t_frame < 16.667,
          "presenting this framebuffer through SDL_GPU fits inside a 60 Hz frame");

    SDL_ReleaseGPUTransferBuffer(dev, down);
    SDL_ReleaseGPUTransferBuffer(dev, up);
    SDL_ReleaseGPUTexture(dev, dst);
    SDL_ReleaseGPUTexture(dev, src);
}

// ============================================================================
// G. THE OBJECT MODEL, COUNTED
// ============================================================================

void section_g()
{
    std::printf("\n=== G. The object model, counted ===\n");

    // Lesson 3.9 wrote these enums to match SDL's, enumerator for enumerator, so
    // that Module 4 would be a rename. This is that claim, checked rather than
    // remembered — and it is a regression test worth keeping: if SDL ever inserts
    // an enumerator, this fails here instead of failing as a wrong picture.
    check(static_cast<int>(engine::filter::nearest) == SDL_GPU_FILTER_NEAREST,
          "engine::filter::nearest == SDL_GPU_FILTER_NEAREST");
    check(static_cast<int>(engine::filter::linear) == SDL_GPU_FILTER_LINEAR,
          "engine::filter::linear == SDL_GPU_FILTER_LINEAR");

    check(static_cast<int>(engine::address_mode::repeat) == SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
          "engine::address_mode::repeat == SDL_GPU_SAMPLERADDRESSMODE_REPEAT");
    check(static_cast<int>(engine::address_mode::mirrored_repeat)
              == SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT,
          "engine::address_mode::mirrored_repeat == SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT");
    check(static_cast<int>(engine::address_mode::clamp_to_edge)
              == SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
          "engine::address_mode::clamp_to_edge == SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE");

    check(static_cast<int>(engine::cull_mode::none) == SDL_GPU_CULLMODE_NONE,
          "engine::cull_mode::none == SDL_GPU_CULLMODE_NONE");
    check(static_cast<int>(engine::cull_mode::front) == SDL_GPU_CULLMODE_FRONT,
          "engine::cull_mode::front == SDL_GPU_CULLMODE_FRONT");
    check(static_cast<int>(engine::cull_mode::back) == SDL_GPU_CULLMODE_BACK,
          "engine::cull_mode::back == SDL_GPU_CULLMODE_BACK");

    // Sizes, for the "these are the same object" argument in §3.
    std::printf("  sizeof(engine::sampler)              = %zu bytes\n",
                sizeof(engine::sampler));
    std::printf("  sizeof(SDL_GPUSamplerCreateInfo)     = %zu bytes\n",
                sizeof(SDL_GPUSamplerCreateInfo));
    std::printf("  sizeof(SDL_GPUColorTargetInfo)       = %zu bytes\n",
                sizeof(SDL_GPUColorTargetInfo));
    std::printf("  sizeof(SDL_GPUDepthStencilTargetInfo)= %zu bytes\n",
                sizeof(SDL_GPUDepthStencilTargetInfo));
    std::printf("  sizeof(SDL_GPUTextureCreateInfo)     = %zu bytes\n",
                sizeof(SDL_GPUTextureCreateInfo));
}

// ============================================================================
// H. THE LETTERBOX, BY HAND
// ============================================================================

void expect_rect(engine::blit_rect got, Uint32 x, Uint32 y, Uint32 w, Uint32 h,
                 const char* what)
{
    const bool ok = got.x == x && got.y == y && got.w == w && got.h == h;
    std::printf("  %s %-46s -> %4u,%-4u %4ux%-4u\n", ok ? "ok  " : "FAIL", what,
                got.x, got.y, got.w, got.h);
    if (!ok)
    {
        std::printf("       expected %u,%u %ux%u\n", x, y, w, h);
        ++failures;
    }
}

void section_h()
{
    std::printf("\n=== H. The letterbox, by hand ===\n");

    // Same aspect: the fit is the whole target, and nothing is wasted.
    expect_rect(engine::fit_centred(320, 180, 1280, 720), 0, 0, 1280, 720,
                "320x180 into 1280x720 (same 16:9)");

    // Target too tall: fill the width, bars above and below.
    //   h = 1280 * 180 / 320 = 720; y = (1000 - 720) / 2 = 140.
    expect_rect(engine::fit_centred(320, 180, 1280, 1000), 0, 140, 1280, 720,
                "320x180 into 1280x1000 (target taller)");

    // Target too wide: fill the height, bars left and right.
    //   w = 720 * 320 / 180 = 1280; x = (1600 - 1280) / 2 = 160.
    expect_rect(engine::fit_centred(320, 180, 1600, 720), 160, 0, 1280, 720,
                "320x180 into 1600x720 (target wider)");

    // A 4:3 target, the classic case: 320x180 into 1024x768.
    //   1024/768 = 1.333 < 320/180 = 1.778, so the source is wider: fill width.
    //   h = 1024 * 180 / 320 = 576; y = (768 - 576) / 2 = 96.
    expect_rect(engine::fit_centred(320, 180, 1024, 768), 0, 96, 1024, 576,
                "320x180 into 1024x768 (4:3 target)");

    // Degenerate input must not divide by zero or return nonsense.
    expect_rect(engine::fit_centred(320, 180, 0, 720), 0, 0, 0, 0,
                "a zero-width target");
    expect_rect(engine::fit_centred(0, 0, 1280, 720), 0, 0, 0, 0,
                "a zero-size source");
}

} // namespace

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_42 — the SDL_GPU mental model, measured\n");
    std::printf("SDL %d.%d.%d\n",
                SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MICRO(SDL_GetVersion()));

    const SDL_GPUShaderFormat asked = SDL_GPU_SHADERFORMAT_SPIRV
                                    | SDL_GPU_SHADERFORMAT_DXIL
                                    | SDL_GPU_SHADERFORMAT_MSL;

    // debug_mode false: validation layers change the timings in §C and §E, which
    // is exactly the sort of measurement error Lesson 3.10 spent a section on.
    SDL_GPUDevice* dev = SDL_CreateGPUDevice(asked, false, nullptr);
    if (dev == nullptr)
    {
        std::printf("SDL_CreateGPUDevice: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    section_a(dev, asked);
    section_b(dev);
    section_c(dev);
    section_d(dev);
    section_e(dev);
    section_f(dev, 320, 180);    // what the engine's demo actually presents
    section_f(dev, 1280, 720);   // and the same technique at a real resolution
    section_g();
    section_h();

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    SDL_DestroyGPUDevice(dev);
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
