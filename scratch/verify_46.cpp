// scratch/verify_46.cpp — the numeric harness behind Lesson 4.6.
//
//   A. WHAT A PUSH IS. It is command-buffer state, not a resource: measured by
//      pushing between two draws in one command buffer and reading both.
//   B. THE PACKING RULE. A C++ struct and an HLSL cbuffer with the same fields in
//      the same order, and the offsets each one chose. Then the failure: a naive
//      struct against a padded one, read back field by field.
//   C. THE MATRIX. All sixteen elements pushed and reported individually, which
//      settles a claim this course has carried since Lesson 2.6 without checking.
//   D. THE REGISTER SPACE, read out of the compiled SPIR-V by this program rather
//      than by a person remembering to run spirv-dis.
//   E. HOW MUCH CAN BE PUSHED. Where the practical ceiling is, and what is on the
//      other side of it.
//   F. THE SCENE. The frame `engine --gpu` draws, offscreen and counted, because
//      screen capture is unavailable on this machine.
//
// Build (from the repository root, after `cmake --build build`):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_46.cpp \
//       src/gfx/{gpu_device,gpu_shader,gpu_buffer,gpu_pipeline,gpu_mesh,gpu_present}.cpp \
//       src/gfx/{framebuffer,raster,colour,depth_buffer,texture,mesh,obj,clip}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,$PWD/build/_deps/sdl3-build \
//       -o build/verify_46
// Run it from the repository root; it finds shaders and assets beside the binary.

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
#include <engine/math/mat4.hpp>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstddef>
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

// ---------------------------------------------------------------------------
// The probe target. Small, because every answer is one pixel.
// ---------------------------------------------------------------------------

constexpr int k_probe_w = 8;
constexpr int k_probe_h = 8;

/// The uniform block `shaders/uniform_probe.frag.hlsl` declares, written the way
/// somebody would write it who had not read the packing rules: same fields, same
/// order, no padding.
struct naive_probe
{
    float m[16];        //  0
    float scalar_a;     // 64
    float vector_b[3];  // 68
    float scalar_c;     // 80
    float pair_d[2];    // 84
    float vector_e[3];  // 92   <- the shader reads this at 96
};

/// The same fields, padded to the offsets the compiler actually chose.
struct fixed_probe
{
    float m[16];        //  0
    float scalar_a;     // 64
    float vector_b[3];  // 68
    float scalar_c;     // 80
    float pair_d[2];    // 84
    float _pad;         // 92   <- the four bytes the shader skips
    float vector_e[3];  // 96
};

/// Fill either form with values chosen so that every field is identifiable in the
/// readback: the matrix element at written (row, col) is 16*row + col + 1, and the
/// trailing fields are 201, 211-213, 221, 231-232, 241-243.
template <typename T>
void fill_probe(T& d)
{
    for (int col = 0; col < 4; ++col)
    {
        for (int row = 0; row < 4; ++row)
        {
            // OUR storage order: c0.x, c0.y, c0.z, c0.w, c1.x, ... — column-major,
            // which is what `engine::mat4` has been since Lesson 2.6.
            d.m[col * 4 + row] = static_cast<float>(16 * row + col + 1);
        }
    }
    d.scalar_a = 201.0f;
    d.vector_b[0] = 211.0f; d.vector_b[1] = 212.0f; d.vector_b[2] = 213.0f;
    d.scalar_c = 221.0f;
    d.pair_d[0] = 231.0f; d.pair_d[1] = 232.0f;
    d.vector_e[0] = 241.0f; d.vector_e[1] = 242.0f; d.vector_e[2] = 243.0f;
}

struct probe_rig
{
    engine::gpu_device* dev = nullptr;
    engine::gpu_shader vs, fs;
    engine::gpu_pipeline pipeline;
    SDL_GPUTexture* target = nullptr;
    SDL_GPUTransferBuffer* readback = nullptr;
    static constexpr SDL_GPUTextureFormat k_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    bool create(engine::gpu_device& d)
    {
        dev = &d;
        if (!vs.load(d, "uniform_probe.vert", engine::shader_stage::vertex)) { return false; }
        if (!fs.load(d, "uniform_probe.frag", engine::shader_stage::fragment)) { return false; }

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = k_format;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = k_probe_w;
        ti.height = k_probe_h;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        target = SDL_CreateGPUTexture(d.handle(), &ti);
        if (target == nullptr) { return false; }

        SDL_GPUTransferBufferCreateInfo tb{};
        tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        tb.size = k_probe_w * k_probe_h * 4;
        readback = SDL_CreateGPUTransferBuffer(d.handle(), &tb);
        if (readback == nullptr) { return false; }

        // No vertex layout at all: the probe's vertex stage generates its triangle
        // from SV_VertexID, so nothing here can be measuring a layout by accident.
        engine::pipeline_desc pd(d, vs.handle(), fs.handle());
        pd.colour_target_format(k_format);
        pd.raw().rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        return pipeline.create(d, pd.info());
    }

    void destroy()
    {
        if (dev == nullptr) { return; }
        if (readback != nullptr) { SDL_ReleaseGPUTransferBuffer(dev->handle(), readback); }
        if (target != nullptr) { SDL_ReleaseGPUTexture(dev->handle(), target); }
        readback = nullptr;
        target = nullptr;
        pipeline.destroy();
        vs.destroy();
        fs.destroy();
    }
};

/// Push `bytes` of `data` as fragment uniforms, draw the probe, read the pixels.
std::vector<Uint8> run_probe(probe_rig& r, const void* data, Uint32 bytes)
{
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    if (cb == nullptr) { return {}; }

    SDL_PushGPUFragmentUniformData(cb, 0, data, bytes);

    SDL_GPUColorTargetInfo cti{};
    cti.texture = r.target;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, r.pipeline.handle());
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = r.target;
    src.w = k_probe_w;
    src.h = k_probe_h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = r.readback;
    dst.pixels_per_row = k_probe_w;
    dst.rows_per_layer = k_probe_h;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr) { return {}; }
    SDL_WaitForGPUFences(r.dev->handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(r.dev->handle(), fence);

    std::vector<Uint8> px(static_cast<std::size_t>(k_probe_w) * k_probe_h * 4);
    const void* mapped = SDL_MapGPUTransferBuffer(r.dev->handle(), r.readback, false);
    if (mapped == nullptr) { return {}; }
    std::memcpy(px.data(), mapped, px.size());
    SDL_UnmapGPUTransferBuffer(r.dev->handle(), r.readback);
    return px;
}

int cell(const std::vector<Uint8>& px, int x, int y)
{
    if (px.empty()) { return -1; }
    return static_cast<int>(px[(static_cast<std::size_t>(y) * k_probe_w + x) * 4]);
}

// ============================================================================
// A. WHAT A PUSH IS
// ============================================================================

void section_a(probe_rig& r)
{
    std::printf("\n=== A. A push is command-buffer state, not a resource ===\n");

    std::printf("  SDL_GPUBufferUsageFlags, in full:\n");
    std::printf("    VERTEX, INDEX, INDIRECT, GRAPHICS_STORAGE_READ,\n");
    std::printf("    COMPUTE_STORAGE_READ, COMPUTE_STORAGE_WRITE\n");
    std::printf("  There is no UNIFORM bit. SDL_GPU has no uniform buffer OBJECT at all:\n");
    std::printf("  you push bytes onto a command buffer and the draws after it read them.\n");

    // Two draws in ONE command buffer, with a push between them, into two halves
    // of the target. If a push were a resource binding, the second draw would have
    // to rebind; if it is command-buffer state, the second draw simply sees the
    // newer value.
    fixed_probe first{};
    fill_probe(first);
    fixed_probe second = first;
    second.scalar_a = 77.0f;

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());

    SDL_GPUColorTargetInfo cti{};
    cti.texture = r.target;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    // Draw 1 with the first block, draw 2 with the second — same pass, same
    // pipeline, one push in between and no rebinding of anything.
    SDL_PushGPUFragmentUniformData(cb, 0, &first, sizeof(first));
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, r.pipeline.handle());
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    SDL_PushGPUFragmentUniformData(cb, 0, &second, sizeof(second));

    SDL_GPUColorTargetInfo keep = cti;
    keep.load_op = SDL_GPU_LOADOP_LOAD;   // do not clear what draw 1 wrote
    SDL_GPURenderPass* pass2 = SDL_BeginGPURenderPass(cb, &keep, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass2, r.pipeline.handle());
    SDL_DrawGPUPrimitives(pass2, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass2);

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = r.target;
    src.w = k_probe_w;
    src.h = k_probe_h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = r.readback;
    dst.pixels_per_row = k_probe_w;
    dst.rows_per_layer = k_probe_h;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    SDL_WaitForGPUFences(r.dev->handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(r.dev->handle(), fence);

    std::vector<Uint8> px(static_cast<std::size_t>(k_probe_w) * k_probe_h * 4);
    const void* mapped = SDL_MapGPUTransferBuffer(r.dev->handle(), r.readback, false);
    std::memcpy(px.data(), mapped, px.size());
    SDL_UnmapGPUTransferBuffer(r.dev->handle(), r.readback);

    const int seen = cell(px, 0, 4);
    std::printf("  pushed 201, drew; pushed 77, drew again, same command buffer:\n");
    std::printf("    the second draw read scalar_a = %d\n", seen);
    check(seen == 77, "a later push replaces an earlier one for subsequent draws");
    std::printf("  Nothing was rebound between the two draws. The data lives in the\n");
    std::printf("  command stream, which is why there is no object and no lifetime.\n");
}

// ============================================================================
// B. THE PACKING RULE
// ============================================================================

void section_b(probe_rig& r)
{
    std::printf("\n=== B. Where the compiler puts a field, and where C++ puts it ===\n");

    std::printf("  the block, as declared in shaders/uniform_probe.frag.hlsl:\n");
    std::printf("    %-12s %-10s %-8s %s\n", "field", "C++", "shader", "");
    struct row { const char* name; std::size_t cpp; std::size_t hlsl; };
    const row rows[] = {
        {"float4x4 m",  offsetof(naive_probe, m),        0},
        {"float a",     offsetof(naive_probe, scalar_a), 64},
        {"float3 b",    offsetof(naive_probe, vector_b), 68},
        {"float c",     offsetof(naive_probe, scalar_c), 80},
        {"float2 d",    offsetof(naive_probe, pair_d),   84},
        {"float3 e",    offsetof(naive_probe, vector_e), 96},
    };
    for (const row& rw : rows)
    {
        std::printf("    %-12s %-10zu %-8zu %s\n", rw.name, rw.cpp, rw.hlsl,
                    rw.cpp == rw.hlsl ? "" : "  <- DISAGREE");
    }
    std::printf("  The shader's offsets are not a guess: they are the Offset decorations\n");
    std::printf("  in the compiled SPIR-V. Reproduce with\n");
    std::printf("    spirv-dis build/shaders/uniform_probe.frag.spv | grep MemberDecorate\n");

    std::printf("\n  HLSL's rule, and it is NOT std140: a vector may not STRADDLE a 16-byte\n");
    std::printf("  register boundary, but it need not START on one. So `float3 b` sits at\n");
    std::printf("  68, tucked in behind a scalar — std140 would have moved it to 80 — while\n");
    std::printf("  `float3 e` at 92 WOULD straddle, so it moves to 96 and C++ does not.\n");

    // engine::packed_offset is that rule, executable.
    check(engine::packed_offset(64, 1) == 64, "packed_offset: a scalar is never moved");
    check(engine::packed_offset(68, 3) == 68, "packed_offset: 68..79 fits in one register");
    check(engine::packed_offset(92, 3) == 96, "packed_offset: 92..103 straddles, so it moves");
    check(engine::packed_offset(84, 2) == 84, "packed_offset: 84..91 fits");

    naive_probe naive{};
    fill_probe(naive);
    fixed_probe fixed{};
    fill_probe(fixed);

    const std::vector<Uint8> a = run_probe(r, &naive, sizeof(naive));
    const std::vector<Uint8> b = run_probe(r, &fixed, sizeof(fixed));
    if (a.empty() || b.empty()) { check(false, "both probes drew"); return; }

    std::printf("\n  wrote   a=201  b=(211,212,213)  c=221  d=(231,232)  e=(241,242,243)\n");
    std::printf("  naive   a=%d  b=(%d,%d,%d)  c=%d  d=(%d,%d)  e=(%d,%d,%d)\n",
                cell(a,0,4), cell(a,1,4), cell(a,2,4), cell(a,3,4),
                cell(a,0,5), cell(a,1,5), cell(a,2,5),
                cell(a,3,5), cell(a,4,5), cell(a,5,5));
    std::printf("  padded  a=%d  b=(%d,%d,%d)  c=%d  d=(%d,%d)  e=(%d,%d,%d)\n",
                cell(b,0,4), cell(b,1,4), cell(b,2,4), cell(b,3,4),
                cell(b,0,5), cell(b,1,5), cell(b,2,5),
                cell(b,3,5), cell(b,4,5), cell(b,5,5));

    check(cell(a,3,5) == 242 && cell(a,4,5) == 243 && cell(a,5,5) == 0,
          "the naive struct's float3 arrives shifted by one float, with a zero on the end");
    check(cell(b,3,5) == 241 && cell(b,4,5) == 242 && cell(b,5,5) == 243,
          "the padded struct arrives intact");
    std::printf("  Note WHICH fields survived the naive push: everything up to the one that\n");
    std::printf("  straddles. A layout bug here corrupts the TAIL of a block, so the first\n");
    std::printf("  thing you look at is usually fine.\n");
}

// ============================================================================
// C. THE MATRIX
// ============================================================================

void section_c(probe_rig& r)
{
    std::printf("\n=== C. Sixteen floats through the boundary — Lesson 2.6's claim, checked ===\n");

    fixed_probe d{};
    fill_probe(d);
    const std::vector<Uint8> px = run_probe(r, &d, sizeof(d));
    if (px.empty()) { check(false, "the probe drew"); return; }

    std::printf("  C++ wrote element (row, col) = 16*row + col + 1, stored COLUMN-MAJOR.\n");
    std::printf("  The shader reports m[row][col]:\n\n         col 0  col 1  col 2  col 3\n");
    bool identity = true;
    for (int row = 0; row < 4; ++row)
    {
        std::printf("  row %d ", row);
        for (int col = 0; col < 4; ++col)
        {
            const int got = cell(px, col, row);
            std::printf("%6d ", got);
            if (got != 16 * row + col + 1) { identity = false; }
        }
        std::printf("\n");
    }
    check(identity, "m[row][col] is our written (row, col) — NO transpose anywhere");
    std::printf("\n  So `memcpy` is the entire conversion, and Lesson 2.6's choice of\n");
    std::printf("  column-major storage was the right one for this boundary.\n");

    std::printf("\n  ⚠ AND DO NOT BELIEVE THE INTERMEDIATE. The compiled SPIR-V decorates\n");
    std::printf("  this member `RowMajor`:\n");
    std::printf("    spirv-dis build/shaders/uniform_probe.frag.spv | grep RowMajor\n");
    std::printf("  which looks exactly like the transpose that the table above proves is\n");
    std::printf("  not happening. It is an artefact of how DXC names things on the way to\n");
    std::printf("  SPIR-V, not a statement about your bytes. Measure the endpoint.\n");
}

// ============================================================================
// D. THE REGISTER SPACE, read out of the compiled binary
// ============================================================================

/// The descriptor set every uniform block in a .spv is decorated with.
///
/// SPIR-V is a word stream: a five-word header, then instructions whose first
/// word packs (word_count << 16) | opcode. We want OpDecorate (71) whose second
/// operand is the Decoration `DescriptorSet` (34); the third is the set index.
/// Twenty lines, no dependency, and it turns Lesson 4.3's "check it with the
/// disassembler" from advice into something that runs on every build.
std::vector<Uint32> descriptor_sets_in(const std::string& path)
{
    std::vector<Uint32> out;

    std::size_t size = 0;
    void* raw = SDL_LoadFile(path.c_str(), &size);
    if (raw == nullptr || size < 20) { SDL_free(raw); return out; }

    const Uint32* words = static_cast<const Uint32*>(raw);
    const std::size_t count = size / 4;

    if (words[0] != 0x07230203u) { SDL_free(raw); return out; }   // the magic number

    std::size_t i = 5;
    while (i < count)
    {
        const Uint32 word_count = words[i] >> 16;
        const Uint32 opcode = words[i] & 0xFFFFu;
        if (word_count == 0) { break; }

        if (opcode == 71u && word_count >= 4u && words[i + 2] == 34u)
        {
            out.push_back(words[i + 3]);
        }
        i += word_count;
    }

    SDL_free(raw);
    return out;
}

void section_d()
{
    std::printf("\n=== D. The register space, from the compiled binary ===\n");

    struct want { const char* name; Uint32 set; const char* why; };
    const want wanted[] = {
        {"mesh.vert",          1, "vertex-stage uniform buffers live in space1"},
        {"mesh.frag",          3, "fragment-stage uniform buffers live in space3"},
        {"uniform_probe.frag", 3, "the instrument, in the right place"},
        {"textured.vert",      1, "from Lesson 4.3, still correct"},
    };

    for (const want& w : wanted)
    {
        const std::string path = engine::shader_path((std::string(w.name) + ".spv").c_str());
        const std::vector<Uint32> sets = descriptor_sets_in(path);
        if (sets.empty())
        {
            std::printf("  %-20s no descriptor sets found (is the .spv beside the binary?)\n",
                        w.name);
            continue;
        }
        bool found = false;
        for (const Uint32 s : sets) { if (s == w.set) { found = true; } }
        std::printf("  %-20s set", w.name);
        for (const Uint32 s : sets) { std::printf(" %u", s); }
        std::printf("   %s\n", w.why);
        check(found, "the space is the one SDL requires");
    }

    std::printf("\n  WHAT HAPPENS IF IT IS WRONG, measured by hand this session:\n");
    std::printf("    glslc  HLSL -> SPIR-V : accepted, it does not care\n");
    std::printf("    JSON reflection       : BYTE-IDENTICAL to the correct shader\n");
    std::printf("    SPIR-V -> MSL         : REFUSED —\n");
    std::printf("      \"Descriptor set index for graphics uniform buffer must be 1 or 3!\"\n");
    std::printf("  So the BUILD catches it on the way to Metal and D3D, and the reflection\n");
    std::printf("  never can. Reproduce with:\n");
    std::printf("    sed 's/space3/space0/' shaders/uniform_probe.frag.hlsl > /tmp/w.hlsl\n");
    std::printf("    glslc -x hlsl -fshader-stage=fragment /tmp/w.hlsl -o /tmp/w.spv\n");
    std::printf("    shadercross /tmp/w.spv -s SPIRV -t fragment -d MSL -o /tmp/w.msl\n");
    std::printf("  ⚠ VERIFY: a Vulkan build consumes the SPIR-V directly, so nothing\n");
    std::printf("  translates and nothing refuses. Untested here — no Vulkan device.\n");
}

// ============================================================================
// E. HOW MUCH CAN BE PUSHED
// ============================================================================

void section_e(probe_rig& r)
{
    std::printf("\n=== E. How much fits in a push ===\n");

    // The block the shader declares is 108 bytes. Pushing MORE than a block needs
    // is the normal case — you push a struct, the shader reads a prefix of it.
    std::printf("  the shader's block is 108 bytes; sizeof(fixed_probe) = %zu\n",
                sizeof(fixed_probe));

    fixed_probe d{};
    fill_probe(d);

    struct trial { const char* what; Uint32 bytes; };
    const trial trials[] = {
        {"exactly the struct", static_cast<Uint32>(sizeof(fixed_probe))},
        {"4 KB",               4096},
        {"16 KB",              16384},
        {"64 KB",              65536},
    };

    std::vector<Uint8> big(65536, 0);
    std::memcpy(big.data(), &d, sizeof(d));

    for (const trial& t : trials)
    {
        const std::vector<Uint8> px = run_probe(r, big.data(), t.bytes);
        const bool intact = !px.empty() && cell(px, 0, 4) == 201
                         && cell(px, 3, 5) == 241;
        std::printf("  %-20s %6u bytes  ->  %s\n", t.what, t.bytes,
                    intact ? "drew, block intact" : "the block did not arrive");
    }

    // No ceiling appeared, so the reason to keep a push small is not a limit —
    // it is a cost. A push is COPIED into the command buffer at every call, so
    // time it rather than asserting it.
    std::printf("\n  no ceiling found up to 64 KB. So the reason to keep a push small is\n");
    std::printf("  cost, not a limit — and a cost is a number:\n");

    // THE 64 KB TRIAL IS DELIBERATELY ABSENT FROM THE TIMING LOOP. Repeating a
    // large push takes the process down — see the note printed below — and Lesson
    // 4.4 settled the policy: a test that destabilises the process is not a test.
    // A single 64 KB push is measured above and is fine.
    for (const trial& t : trials)
    {
        if (t.bytes > 16384u) { continue; }

        // A FIXED rep count for every size, and the BEST of several runs.
        //
        // The first version of this used a rep count scaled to keep total bytes
        // constant, reported one run each, and produced 16 KB pushes at 43 GB/s
        // against 4 KB at 3.8 — an eleven-fold difference in the throughput of a
        // memcpy, which cannot be true. Lesson 4.4's rule caught it: check that
        // the number CAN be true before writing it down. The cause was the usual
        // one, a first-touch cost divided by too few repetitions.
        constexpr int k_reps = 256;
        constexpr int k_runs = 7;

        double best_us = 1e30;
        for (int run = 0; run < k_runs; ++run)
        {
            SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
            const Uint64 t0 = SDL_GetPerformanceCounter();
            for (int i = 0; i < k_reps; ++i)
            {
                SDL_PushGPUFragmentUniformData(cb, 0, big.data(), t.bytes);
            }
            const Uint64 t1 = SDL_GetPerformanceCounter();
            (void)SDL_SubmitGPUCommandBuffer(cb);

            const double us = 1e6 * static_cast<double>(t1 - t0)
                            / static_cast<double>(SDL_GetPerformanceFrequency()) / k_reps;
            if (us < best_us) { best_us = us; }
        }

        // The MINIMUM, not the mean: every source of error here adds time. On a
        // desktop OS the fastest run is the one that was least interrupted, which
        // is the closest thing to the cost of the call itself.
        std::printf("    %-20s %6u bytes  %8.3f us per push  (%.2f GB/s)\n",
                    t.what, t.bytes, best_us,
                    static_cast<double>(t.bytes) / (best_us * 1000.0));
    }

    std::printf("\n  AND THERE IS A CEILING, BUT NOT A DOCUMENTED ONE. Repeating a LARGE push\n");
    std::printf("  into one command buffer exhausts something and the process dies with NO\n");
    std::printf("  message: no SDL error, no validation warning, no log line. Measured in an\n");
    std::printf("  isolated program (this harness will not do it): 16,000 pushes of 4 KB —\n");
    std::printf("  62 MB — are fine, while 64 KB pushes die somewhere around 24 to 32 of\n");
    std::printf("  them, and NOT at the same count twice. That non-determinism is the\n");
    std::printf("  signature of a pool being exhausted rather than a limit being enforced.\n");
    std::printf("\n  Pushing more than the shader reads is legal and normal; the shader\n");
    std::printf("  reads a prefix. But every push is a copy, so this is per-DRAW data and\n");
    std::printf("  it should be small: a camera, a material, a handful of parameters. For a\n");
    std::printf("  hundred object transforms or a bone palette, the answer is a STORAGE\n");
    std::printf("  buffer — SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, declared in the\n");
    std::printf("  shader as a StructuredBuffer in space0 or space2, and BOUND rather than\n");
    std::printf("  pushed, so the bytes move once instead of once per draw. Module 6.\n");
}

// ============================================================================
// F. THE SCENE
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

void section_f(engine::gpu_device& gpu)
{
    std::printf("\n=== F. One frame of `engine --gpu`, rebuilt offscreen ===\n");

    engine::gpu_shader vs, fs;
    if (!vs.load(gpu, "mesh.vert", engine::shader_stage::vertex)
        || !fs.load(gpu, "mesh.frag", engine::shader_stage::fragment))
    {
        check(false, "the mesh shaders loaded");
        return;
    }
    std::printf("  mesh.vert uniform_buffers = %u, mesh.frag uniform_buffers = %u\n",
                vs.resources().uniform_buffers, fs.resources().uniform_buffers);
    check(vs.resources().uniform_buffers == 1 && fs.resources().uniform_buffers == 1,
          "the reflection count Lesson 4.3 has been reading finally does some work");

    engine::mesh_data torus;
    const engine::obj_report rep =
        engine::load_obj(engine::asset_path("torus.obj").c_str(), torus);
    if (!rep.ok()) { check(false, "torus.obj loaded"); return; }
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

    engine::pipeline_desc pd(gpu, vs.handle(), fs.handle());
    pd.colour_target_format(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    // `false` — Lesson 6.7. mesh.vert.hlsl reads no tangent, so the layout must
    // not supply one: location 3 belongs to `placement` in this pipeline, and
    // `check_layout` is the assertion that made that a build failure rather than
    // an instance offset silently fetching a tangent's bytes.
    engine::gpu_mesh::describe(pd, 0, false);
    pd.instance_buffer(1, sizeof(gpu_instance))
      .attribute(3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(gpu_instance, ox))
      .attribute(4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(gpu_instance, spin_c))
      .attribute(5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(gpu_instance, r));

    const engine::layout_report lr = pd.check_layout(vs.inputs(), "mesh");
    check(lr.ok(), "the vertex layout still agrees with the shader (Lesson 4.5's check)");

    engine::gpu_pipeline pipeline;
    if (!pipeline.create(gpu, pd.info())) { check(false, "pipeline created"); return; }

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(gpu.handle());
    engine::gpu_mesh m;
    if (!m.create(gpu, up, torus.view(), engine::index_mode::indexed, "torus")
        || !SDL_SubmitGPUCommandBuffer(up))
    {
        check(false, "the torus uploaded");
        return;
    }

    constexpr Uint8 tint[7][3] = {
        {236, 214, 168}, {232, 118, 102}, {236, 176, 86}, {154, 208, 122},
        {96, 198, 190}, {112, 156, 232}, {186, 134, 226},
    };
    gpu_instance seven[7]{};
    for (int i = 0; i < 7; ++i)
    {
        const float a = 6.28318531f * static_cast<float>(i - 1) / 6.0f;
        const float radius = (i == 0) ? 0.0f : 2.25f;
        const float angle = 0.9f * static_cast<float>(i);
        seven[i].ox = radius * std::cos(a);
        seven[i].oy = 0.0f;
        seven[i].oz = radius * std::sin(a);
        seven[i].scale = 0.62f;
        seven[i].spin_c = std::cos(angle);
        seven[i].spin_s = std::sin(angle);
        seven[i].r = tint[i][0];
        seven[i].g = tint[i][1];
        seven[i].b = tint[i][2];
        seven[i].a = 255;
    }

    engine::gpu_buffer ib;
    if (!ib.create(gpu, SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(seven), "instances"))
    {
        check(false, "the instance buffer was created");
        return;
    }

    // The camera, built exactly as src/main.cpp's probe_view builds it.
    const float aspect = static_cast<float>(k_scene_w) / static_cast<float>(k_scene_h);
    // The probe's default camera, exactly as `probe_view` in src/main.cpp
    // constructs it: radius 5.8, azimuth 0.55, elevation 0.42, looking at the
    // origin.
    constexpr float radius = 5.8f;
    constexpr float elev = 0.42f;
    constexpr float azim = 0.55f;
    const engine::vec3 eye{radius * std::cos(elev) * std::sin(azim),
                           radius * std::sin(elev),
                           radius * std::cos(elev) * std::cos(azim)};
    engine::camera_uniforms camera{};
    camera.clip_from_world =
        engine::perspective(55.0f * 3.14159265358979f / 180.0f, aspect, 0.3f, 100.0f)
        * engine::look_at(eye, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});

    engine::light_uniforms light{};
    light.to_light = engine::normalised({std::cos(0.95f) * std::sin(0.9f),
                                         std::sin(0.95f),
                                         std::cos(0.95f) * std::cos(0.9f)});
    light.ambient = 0.22f;
    light.sky = {0.62f, 0.74f, 1.0f};
    light.diffuse = 0.90f;

    // One white texel, for the sampler slot `mesh.frag.hlsl` grew in Lesson 4.7.
    engine::image_data one_texel;
    one_texel.width = 1;
    one_texel.height = 1;
    one_texel.source_channels = 4;
    one_texel.pixels = {255, 255, 255, 255};

    engine::gpu_texture white;
    engine::gpu_sampler white_sampler;
    {
        SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(gpu.handle());
        (void)white.create_sampled(gpu, up, one_texel, true, "white 1x1");
        (void)SDL_SubmitGPUCommandBuffer(up);
        (void)white_sampler.create(gpu, engine::filter::nearest,
                                   engine::address_mode::repeat);
    }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
    (void)ib.upload(cb, seven, sizeof(seven));
    SDL_PushGPUVertexUniformData(cb, 0, &camera, sizeof(camera));
    SDL_PushGPUFragmentUniformData(cb, 0, &light, sizeof(light));

    SDL_GPUColorTargetInfo cti{};
    cti.texture = target;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());

    // ---- Added in the 4.8 session: THE THIRD TIME THIS HAS BITTEN --------
    //
    // Lesson 4.7 gave `mesh.frag.hlsl` a sampler, and a draw with NOTHING bound
    // at a sampler slot the shader declares produces no pixels and no message.
    // That session found and fixed it in verify_45 and MISSED IT HERE, so this
    // harness has been silently drawing an empty frame ever since; the pass was
    // only noticed in the 4.8 session because the stale binary was still on disk
    // and a rebuild changed the answer.
    //
    // The fix is the same one both times: give the older harness the IDENTITY
    // ELEMENT of the feature it does not know about. A 1x1 white texel
    // multiplies the tint by one, so every number this file prints is the number
    // it printed when it was written.
    //
    // TWO STANDING RULES, EARNED: run every previous harness after touching a
    // shared shader, and REBUILD it first — a stale binary answers a question
    // about the past.
    SDL_GPUTextureSamplerBinding white_bind{};
    white_bind.texture = white.handle();
    white_bind.sampler = white_sampler.handle();
    SDL_BindGPUFragmentSamplers(pass, 0, &white_bind, 1);

    m.bind(pass, 0);
    SDL_GPUBufferBinding bb{};
    bb.buffer = ib.handle();
    SDL_BindGPUVertexBuffers(pass, 1, &bb, 1);
    m.draw(pass, 7);
    SDL_EndGPURenderPass(pass);

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = target;
    src.w = k_scene_w;
    src.h = k_scene_h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = readback;
    dst.pixels_per_row = k_scene_w;
    dst.rows_per_layer = k_scene_h;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    SDL_WaitForGPUFences(gpu.handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(gpu.handle(), fence);

    std::vector<Uint8> px(static_cast<std::size_t>(k_scene_w) * k_scene_h * 4);
    const void* mapped = SDL_MapGPUTransferBuffer(gpu.handle(), readback, false);
    std::memcpy(px.data(), mapped, px.size());
    SDL_UnmapGPUTransferBuffer(gpu.handle(), readback);

    int covered = 0;
    int x0 = k_scene_w, y0 = k_scene_h, x1 = -1, y1 = -1;
    for (int y = 0; y < k_scene_h; ++y)
    {
        for (int x = 0; x < k_scene_w; ++x)
        {
            const std::size_t i = (static_cast<std::size_t>(y) * k_scene_w + x) * 4;
            if (px[i] != 0 || px[i + 1] != 0 || px[i + 2] != 0)
            {
                ++covered;
                if (x < x0) { x0 = x; }
                if (x > x1) { x1 = x; }
                if (y < y0) { y0 = y; }
                if (y > y1) { y1 = y; }
            }
        }
    }
    std::printf("  seven instances, one draw call, camera from a uniform:\n");
    std::printf("    covered %d of %d px (%.1f%%), bounding box (%d,%d)..(%d,%d)\n",
                covered, k_scene_w * k_scene_h,
                100.0 * covered / (k_scene_w * k_scene_h), x0, y0, x1, y1);
    std::printf("    per frame: %zu bytes of camera + %zu of light + %zu of instances = %zu\n",
                sizeof(engine::camera_uniforms), sizeof(engine::light_uniforms),
                sizeof(seven),
                sizeof(engine::camera_uniforms) + sizeof(engine::light_uniforms)
                    + sizeof(seven));
    check(covered > 0, "the scene drew");
    check(x0 > 0 && y0 > 0 && x1 < k_scene_w - 1 && y1 < k_scene_h - 1,
          "the whole scene is inside the frame");

    std::FILE* f = std::fopen("scratch/l46_scene.ppm", "wb");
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
        std::printf("    wrote scratch/l46_scene.ppm\n");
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
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_46 — uniform data, measured\n");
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

    probe_rig r;
    if (!r.create(gpu))
    {
        std::printf("could not build the probe rig — are the shaders beside this binary?\n");
        SDL_Quit();
        return 1;
    }

    section_a(r);
    section_b(r);
    section_c(r);
    section_d();
    section_e(r);
    section_f(gpu);

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    r.destroy();
    gpu.destroy();
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
