// scratch/verify_45.cpp — the numeric harness behind Lesson 4.5.
//
//   A. THE TWO HALVES OF THE VERTEX DECLARATION. The C++ layout and the shader's
//      reflected inputs, printed side by side, and then six deliberately broken
//      layouts put past `check_layout` AND past SDL's pipeline creation — because
//      the interesting question is which of the two notices.
//   B. INTERLEAVED VS SEPARATE, IN CACHE LINES. Not an opinion: the byte addresses
//      a vertex fetch touches under each layout, counted into 64-byte lines.
//   C. WHAT A WRONG PITCH ACTUALLY DOES. The torus drawn at pitch 32, 28 and 36,
//      rendered offscreen and counted. Also dumps a coverage patch for Figure 3.
//   D. WHAT A WRONG OFFSET DOES. Position fetched from the normal's bytes.
//   E. INDEXED VS EXPANDED. Byte counts, invocation bounds, and a pixel-for-pixel
//      proof that the two pictures are the same picture.
//   F. WIDENING. `FLOAT3` supplied to a `float4` input: what does the hardware put
//      in w? Read as coverage, because the missing component IS the scale.
//   G. FOUR FLOATS VS FOUR BYTES. Lesson 4.4's triangle drawn both ways and
//      compared per pixel — 28 bytes a vertex against 16.
//   H. THE COMPOSITION. The engine's actual frame, offscreen, counted, because a
//      window cannot be screenshotted on this machine.
//
// Build (from the repository root, after `cmake --build build`):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_45.cpp \
//       src/gfx/{gpu_device,gpu_shader,gpu_buffer,gpu_pipeline,gpu_mesh,gpu_present}.cpp \
//       src/gfx/{framebuffer,raster,colour,depth_buffer,texture,mesh,obj,clip}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,$PWD/build/_deps/sdl3-build \
//       -o build/verify_45
// Run it from the repository root; it finds shaders and assets beside the binary.

#include <engine/gfx/framebuffer.hpp>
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
#include <engine/gfx/raster.hpp>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

constexpr int k_w = 512;   // 16:9, because mesh.vert bakes that aspect in
constexpr int k_h = 288;

/// The per-instance record, byte for byte as src/main.cpp declares it.
struct gpu_instance
{
    float ox, oy, oz;
    float scale;
    float spin_c;
    float spin_s;
    Uint8 r, g, b, a;
};
static_assert(sizeof(gpu_instance) == 28, "must match src/main.cpp");

/// Lesson 4.4's triangle vertex, the FLOAT4 form (28 bytes).
struct vertex_f4
{
    float x, y, z;
    float r, g, b, a;
};

/// The same thing with the colour as four bytes (16 bytes) — Lesson 4.5's form.
struct vertex_u4
{
    float x, y, z;
    Uint8 r, g, b, a;
};

// ---------------------------------------------------------------------------
// The offscreen rig
// ---------------------------------------------------------------------------

struct rig
{
    engine::gpu_device* dev = nullptr;
    engine::gpu_shader mesh_vs, mesh_fs, tri_vs, tri_fs;
    SDL_GPUTexture* target = nullptr;
    SDL_GPUTransferBuffer* readback = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    engine::mesh_data torus;

    // ---- Lesson 4.7 arrived after this lesson shipped too -------------------
    //
    // `mesh.frag.hlsl` now samples an albedo, so the pipeline has a sampler slot
    // and a draw with nothing bound to it draws nothing. This harness supplies a
    // 1x1 WHITE texture, which multiplies the tint by one and leaves every pixel
    // count in Lesson 4.5 exactly as that lesson published it. A white texel is
    // the identity of a texture read, and reaching for it here keeps the
    // experiment about vertex layouts rather than about images.
    engine::gpu_texture white;
    engine::gpu_sampler sampler;

    bool create(engine::gpu_device& d)
    {
        dev = &d;
        if (!mesh_vs.load(d, "mesh.vert", engine::shader_stage::vertex)) { return false; }
        if (!mesh_fs.load(d, "mesh.frag", engine::shader_stage::fragment)) { return false; }
        if (!tri_vs.load(d, "triangle.vert", engine::shader_stage::vertex)) { return false; }
        if (!tri_fs.load(d, "triangle.frag", engine::shader_stage::fragment)) { return false; }

        const std::string path = engine::asset_path("torus.obj");
        const engine::obj_report rep = engine::load_obj(path.c_str(), torus);
        if (!rep.ok())
        {
            std::printf("could not load %s: %s\n", path.c_str(), engine::name_of(rep.status));
            return false;
        }
        engine::flip_uv_v(torus);

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = format;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = k_w;
        ti.height = k_h;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        target = SDL_CreateGPUTexture(d.handle(), &ti);
        if (target == nullptr) { return false; }

        SDL_GPUTransferBufferCreateInfo tb{};
        tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        tb.size = k_w * k_h * 4;
        readback = SDL_CreateGPUTransferBuffer(d.handle(), &tb);
        if (readback == nullptr) { return false; }

        engine::image_data one_texel;
        one_texel.width = 1;
        one_texel.height = 1;
        one_texel.source_channels = 4;
        one_texel.pixels = {255, 255, 255, 255};

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(d.handle());
        if (!white.create_sampled(d, cb, one_texel, false, "white")
            || !SDL_SubmitGPUCommandBuffer(cb))
        {
            return false;
        }
        return sampler.create(d, engine::filter::nearest, engine::address_mode::repeat);
    }

    void destroy()
    {
        if (dev == nullptr) { return; }
        if (readback != nullptr) { SDL_ReleaseGPUTransferBuffer(dev->handle(), readback); }
        if (target != nullptr) { SDL_ReleaseGPUTexture(dev->handle(), target); }
        readback = nullptr;
        target = nullptr;
        white.destroy();
        sampler.destroy();
        mesh_vs.destroy();
        mesh_fs.destroy();
        tri_vs.destroy();
        tri_fs.destroy();
    }

    /// A mesh pipeline with the given slot-0 pitch and attribute offsets.
    engine::pipeline_desc describe_mesh(Uint32 pitch,
                                        Uint32 pos_off, Uint32 nrm_off, Uint32 uv_off,
                                        SDL_GPUVertexElementFormat placement_format
                                            = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4)
    {
        engine::pipeline_desc d(*dev, mesh_vs.handle(), mesh_fs.handle());
        d.colour_target_format(format)
         .vertex_buffer(0, pitch)
         .attribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, pos_off)
         .attribute(1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, nrm_off)
         .attribute(2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, uv_off);
        d.instance_buffer(1, sizeof(gpu_instance))
         .attribute(3, 1, placement_format, offsetof(gpu_instance, ox))
         .attribute(4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(gpu_instance, spin_c))
         .attribute(5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(gpu_instance, r));
        return d;
    }
};

std::vector<Uint8> read_target(rig& r, SDL_GPUCommandBuffer* cb)
{
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = r.target;
    src.w = k_w;
    src.h = k_h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = r.readback;
    dst.pixels_per_row = k_w;
    dst.rows_per_layer = k_h;
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr) { return {}; }
    SDL_WaitForGPUFences(r.dev->handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(r.dev->handle(), fence);

    std::vector<Uint8> out(static_cast<std::size_t>(k_w) * k_h * 4);
    const void* mapped = SDL_MapGPUTransferBuffer(r.dev->handle(), r.readback, false);
    if (mapped == nullptr) { return {}; }
    std::memcpy(out.data(), mapped, out.size());
    SDL_UnmapGPUTransferBuffer(r.dev->handle(), r.readback);
    return out;
}

/// Draw the torus with `pipeline` and `instances`, read the pixels back.
std::vector<Uint8> draw_mesh(rig& r, engine::gpu_pipeline& pipeline,
                             const engine::gpu_mesh& m,
                             const gpu_instance* instances, int count)
{
    engine::gpu_buffer ib;
    const Uint32 bytes = static_cast<Uint32>(sizeof(gpu_instance)) * static_cast<Uint32>(count);
    if (!ib.create(*r.dev, SDL_GPU_BUFFERUSAGE_VERTEX, bytes, "instances")) { return {}; }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    if (!ib.upload(cb, instances, bytes)) { return {}; }

    // ---- Lesson 4.6 arrived after this lesson shipped -----------------------
    //
    // `mesh.vert.hlsl` had its camera welded in as `static const` floats when
    // Lesson 4.5 was written; Lesson 4.6 replaced them with a uniform block. This
    // harness therefore has to supply one, and it supplies EXACTLY THE CAMERA THE
    // CONSTANTS ENCODED — eye (0, 2.3, 5.0) looking at (0, -0.8, 0), 55 degrees
    // vertical, 16:9, near 0.3, far 100 — so that every pixel count in Lesson 4.5
    // is still the number this program prints. A harness that stops reproducing
    // its own lesson's figures has quietly become a different experiment.
    engine::camera_uniforms camera{};
    camera.clip_from_world =
        engine::perspective(55.0f * 3.14159265358979f / 180.0f,
                            static_cast<float>(k_w) / static_cast<float>(k_h), 0.3f, 100.0f)
        * engine::look_at({0.0f, 2.3f, 5.0f}, {0.0f, -0.8f, 0.0f}, {0.0f, 1.0f, 0.0f});
    SDL_PushGPUVertexUniformData(cb, 0, &camera, sizeof(camera));

    // Likewise the lighting, matching the constants mesh.frag.hlsl used to carry.
    engine::light_uniforms light{};
    light.to_light = engine::normalised({0.3931975f, 0.8060550f, 0.4423472f});
    light.ambient = 0.22f;
    light.sky = {1.0f, 1.0f, 1.0f};   // Lesson 4.5's ambient was untinted
    light.diffuse = 0.90f;
    light.uv_scale = {1.0f, 1.0f};
    light.grid_mix = 1.0f;            // the diagnostic grid, as Lesson 4.5 drew it
    SDL_PushGPUFragmentUniformData(cb, 0, &light, sizeof(light));

    SDL_GPUColorTargetInfo cti{};
    cti.texture = r.target;
    cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipeline.handle());

    SDL_GPUTextureSamplerBinding tex_bind{};
    tex_bind.texture = r.white.handle();
    tex_bind.sampler = r.sampler.handle();
    SDL_BindGPUFragmentSamplers(pass, 0, &tex_bind, 1);

    m.bind(pass, 0);

    SDL_GPUBufferBinding bb{};
    bb.buffer = ib.handle();
    bb.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 1, &bb, 1);

    m.draw(pass, static_cast<Uint32>(count));
    SDL_EndGPURenderPass(pass);

    return read_target(r, cb);
}

int count_covered(const std::vector<Uint8>& px)
{
    int n = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
    {
        if (px[i] != 0 || px[i + 1] != 0 || px[i + 2] != 0) { ++n; }
    }
    return n;
}

/// Bounding box of the covered pixels — the number that tells a smear from a shape.
void covered_bounds(const std::vector<Uint8>& px, int& x0, int& y0, int& x1, int& y1)
{
    x0 = k_w; y0 = k_h; x1 = -1; y1 = -1;
    for (int y = 0; y < k_h; ++y)
    {
        for (int x = 0; x < k_w; ++x)
        {
            const std::size_t i = (static_cast<std::size_t>(y) * k_w + x) * 4;
            if (px[i] != 0 || px[i + 1] != 0 || px[i + 2] != 0)
            {
                if (x < x0) { x0 = x; }
                if (x > x1) { x1 = x; }
                if (y < y0) { y0 = y; }
                if (y > y1) { y1 = y; }
            }
        }
    }
}

/// One instance, centred, unrotated, at the scale main.cpp uses.
gpu_instance still_instance(float scale = 0.62f)
{
    gpu_instance g{};
    g.ox = 0.0f; g.oy = 0.0f; g.oz = 0.0f;
    g.scale = scale;
    g.spin_c = 1.0f; g.spin_s = 0.0f;
    g.r = 236; g.g = 176; g.b = 86; g.a = 255;
    return g;
}

/// Write an 8-bit-per-channel PPM, so a figure can be drawn from real pixels.
void write_ppm(const char* path, const std::vector<Uint8>& px)
{
    std::FILE* f = std::fopen(path, "wb");
    if (f == nullptr) { return; }
    std::fprintf(f, "P6\n%d %d\n255\n", k_w, k_h);
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
    {
        std::fputc(px[i], f);
        std::fputc(px[i + 1], f);
        std::fputc(px[i + 2], f);
    }
    std::fclose(f);
    std::printf("       wrote %s\n", path);
}

// ============================================================================
// A. THE TWO HALVES OF THE VERTEX DECLARATION
// ============================================================================

void section_a(rig& r)
{
    std::printf("\n=== A. The layout, and the only thing that checks it ===\n");

    std::printf("  the shader's half, from shaders/mesh.vert.json:\n");
    for (const engine::shader_input& in : r.mesh_vs.inputs())
    {
        std::printf("    location %u  %-8s %s\n", in.location, in.type.c_str(), in.name.c_str());
    }
    check(r.mesh_vs.inputs().size() == 6, "the reflection lists six vertex inputs");

    std::printf("  our half, from gpu_mesh::describe + describe_instances:\n");
    std::printf("    slot 0 pitch %2zu   loc 0 FLOAT3 @%2zu   loc 1 FLOAT3 @%2zu   loc 2 FLOAT2 @%2zu\n",
                sizeof(engine::gpu_vertex_pnu),
                offsetof(engine::gpu_vertex_pnu, px),
                offsetof(engine::gpu_vertex_pnu, nx),
                offsetof(engine::gpu_vertex_pnu, u));
    std::printf("    slot 1 pitch %2zu   loc 3 FLOAT4 @%2zu   loc 4 FLOAT2 @%2zu   loc 5 UBYTE4_NORM @%2zu\n",
                sizeof(gpu_instance),
                offsetof(gpu_instance, ox), offsetof(gpu_instance, spin_c),
                offsetof(gpu_instance, r));

    // UBYTE4_NORM is FOUR BYTES of storage and a float4 in the shader. That gap is
    // the whole point of `shader_type_of` being a different function from `size_of`.
    check(engine::size_of(SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM) == 4,
          "UBYTE4_NORM occupies 4 bytes in the buffer");
    check(std::strcmp(engine::shader_type_of(SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM),
                      "float4") == 0,
          "UBYTE4_NORM arrives in the shader as a float4");

    const Uint32 right = static_cast<Uint32>(sizeof(engine::gpu_vertex_pnu));
    const Uint32 pos = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, px));
    const Uint32 nrm = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, nx));
    const Uint32 uv  = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, u));

    struct trial
    {
        const char* what;
        Uint32 pitch, pos_off, nrm_off, uv_off;
        bool drop_uv;
        bool extra;
    };
    const trial trials[] = {
        {"correct",                         right,     pos, nrm, uv,  false, false},
        {"pitch four bytes SHORT",          right - 4, pos, nrm, uv,  false, false},
        {"pitch four bytes LONG",           right + 4, pos, nrm, uv,  false, false},
        {"position and normal offsets SWAPPED", right, nrm, pos, uv,  false, false},
        {"the uv attribute MISSING",        right,     pos, nrm, uv,  true,  false},
        {"an attribute the shader never declares", right, pos, nrm, uv, false, true},
    };

    std::printf("\n  %-40s %-14s %s\n", "layout", "check_layout", "SDL_CreateGPUGraphicsPipeline");
    for (const trial& t : trials)
    {
        engine::pipeline_desc d(*r.dev, r.mesh_vs.handle(), r.mesh_fs.handle());
        d.colour_target_format(r.format)
         .vertex_buffer(0, t.pitch)
         .attribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, t.pos_off)
         .attribute(1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, t.nrm_off);
        if (!t.drop_uv)
        {
            d.attribute(2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, t.uv_off);
        }
        d.instance_buffer(1, sizeof(gpu_instance))
         .attribute(3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(gpu_instance, ox))
         .attribute(4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(gpu_instance, spin_c))
         .attribute(5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(gpu_instance, r));
        if (t.extra)
        {
            d.attribute(6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, 0);
        }

        // Silence the checker's own logging for the table; we want the tally.
        const SDL_LogPriority saved = SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION);
        SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_CRITICAL);
        const engine::layout_report lr = d.check_layout(r.mesh_vs.inputs(), t.what);
        SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, saved);

        engine::gpu_pipeline p;
        const bool created = p.create(*r.dev, d.info());
        p.destroy();

        std::printf("  %-40s %-14s %s\n", t.what,
                    lr.ok() ? "silent" : (lr.problems() == 1 ? "1 problem" : "problems"),
                    created ? "CREATED" : "refused");
    }

    std::printf("\n  Read the table, not the summary: the only layout SDL refuses is the one\n"
                "  with an input nothing supplies. Every other mistake here creates cleanly\n"
                "  and draws something wrong.\n");
}

// ============================================================================
// B. INTERLEAVED VS SEPARATE, IN CACHE LINES
// ============================================================================

void section_b(rig& r)
{
    std::printf("\n=== B. Interleaved vs separate — counted, not asserted ===\n");

    const std::size_t n = r.torus.vertices.size();
    const std::size_t line = 64;   // the cache line Lesson 4.1 measured

    // Interleaved: one array of 32-byte records.
    // Separate: three arrays — 12-byte positions, 12-byte normals, 8-byte uvs —
    // each contiguous in its own region of memory.
    const std::size_t inter_stride = sizeof(engine::gpu_vertex_pnu);

    // Base addresses far enough apart that the three arrays share no line.
    const std::size_t base_p = 0;
    const std::size_t base_n = ((n * 12 + line - 1) / line) * line;
    const std::size_t base_u = base_n + ((n * 12 + line - 1) / line) * line;

    std::set<std::size_t> lines_inter;
    std::set<std::size_t> lines_sep;
    for (std::size_t i = 0; i < n; ++i)
    {
        // Every byte a vertex fetch reads, in each layout, mapped to its line.
        const std::size_t a = i * inter_stride;
        for (std::size_t b = a; b < a + inter_stride; ++b) { lines_inter.insert(b / line); }

        for (std::size_t b = base_p + i * 12; b < base_p + i * 12 + 12; ++b)
        {
            lines_sep.insert(b / line);
        }
        for (std::size_t b = base_n + i * 12; b < base_n + i * 12 + 12; ++b)
        {
            lines_sep.insert(b / line);
        }
        for (std::size_t b = base_u + i * 8; b < base_u + i * 8 + 8; ++b)
        {
            lines_sep.insert(b / line);
        }
    }

    std::printf("  %zu vertices, 64-byte lines\n", n);
    std::printf("    interleaved : %zu bytes in %zu lines\n", n * inter_stride, lines_inter.size());
    std::printf("    separate    : %zu bytes in %zu lines\n", n * 32, lines_sep.size());

    // The number that matters is not the total — a full sweep touches every line
    // either way — but how many DISTINCT lines ONE vertex needs. Counted, not
    // asserted: with a 32-byte record and a 64-byte line the answer could be 1 or
    // 2 depending on alignment, and guessing which is exactly the habit this
    // harness exists to break.
    std::size_t inter_max = 0;
    std::size_t inter_total = 0;
    std::size_t sep_max = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        std::set<std::size_t> a;
        const std::size_t at = i * inter_stride;
        for (std::size_t b = at; b < at + inter_stride; ++b) { a.insert(b / line); }
        inter_max = SDL_max(inter_max, a.size());
        inter_total += a.size();

        std::set<std::size_t> c;
        for (std::size_t b = base_p + i * 12; b < base_p + i * 12 + 12; ++b) { c.insert(b / line); }
        for (std::size_t b = base_n + i * 12; b < base_n + i * 12 + 12; ++b) { c.insert(b / line); }
        for (std::size_t b = base_u + i * 8; b < base_u + i * 8 + 8; ++b) { c.insert(b / line); }
        sep_max = SDL_max(sep_max, c.size());
    }
    std::printf("  lines touched to fetch ONE vertex:\n");
    std::printf("    interleaved : %.2f on average, %zu at worst\n",
                static_cast<double>(inter_total) / static_cast<double>(n), inter_max);
    std::printf("    separate    : %zu at worst (three arrays, three addresses)\n", sep_max);
    check(inter_max <= 2, "an interleaved vertex never needs more than two lines");
    check(sep_max >= 3, "a separate-array vertex always needs at least three");

    // And the count that decides the trade in the other direction: a pass that
    // reads ONE attribute.
    std::printf("  lines touched to read every POSITION and nothing else:\n");
    std::printf("    interleaved : %zu  (12 useful bytes in every 32)\n",
                (n * inter_stride + line - 1) / line);
    std::printf("    separate    : %zu  (12 useful bytes in every 12)\n",
                (n * 12 + line - 1) / line);
    std::printf("  That second table is why the answer is not simply \"interleave\":\n"
                "  a shadow pass reads positions only, and separate wins it by %.1fx.\n",
                static_cast<double>((n * inter_stride + line - 1) / line)
                    / static_cast<double>((n * 12 + line - 1) / line));
}

// ============================================================================
// C. WHAT A WRONG PITCH ACTUALLY DOES
// ============================================================================

void section_c(rig& r)
{
    std::printf("\n=== C. A wrong pitch, measured ===\n");

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    engine::gpu_mesh m;
    if (!m.create(*r.dev, up, r.torus.view(), engine::index_mode::indexed, "torus"))
    {
        check(false, "torus uploaded");
        return;
    }
    if (!SDL_SubmitGPUCommandBuffer(up)) { check(false, "upload submitted"); return; }

    const Uint32 right = static_cast<Uint32>(sizeof(engine::gpu_vertex_pnu));
    const Uint32 pos = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, px));
    const Uint32 nrm = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, nx));
    const Uint32 uv  = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, u));

    const gpu_instance one = still_instance();

    struct row { const char* what; Uint32 pitch; };
    const row rows[] = {
        {"32 — correct",      right},
        {"28 — four short",   right - 4},
        {"36 — four long",    right + 4},
    };

    int correct_cover = 0;
    for (const row& rw : rows)
    {
        engine::pipeline_desc d = r.describe_mesh(rw.pitch, pos, nrm, uv);
        engine::gpu_pipeline p;
        if (!p.create(*r.dev, d.info()))
        {
            std::printf("  %-16s pipeline REFUSED\n", rw.what);
            continue;
        }

        const std::vector<Uint8> px = draw_mesh(r, p, m, &one, 1);
        if (px.empty()) { check(false, "draw"); p.destroy(); continue; }

        const int cover = count_covered(px);
        int x0, y0, x1, y1;
        covered_bounds(px, x0, y0, x1, y1);

        std::printf("  %-16s %6d px covered (%5.2f%% of the target),"
                    " bounding box %dx%d at (%d,%d)\n",
                    rw.what, cover,
                    100.0 * cover / (k_w * k_h), x1 - x0 + 1, y1 - y0 + 1, x0, y0);

        if (rw.pitch == right)
        {
            correct_cover = cover;
            write_ppm("scratch/l45_pitch32.ppm", px);
        }
        else if (rw.pitch == right - 4)
        {
            write_ppm("scratch/l45_pitch28.ppm", px);
        }
        else
        {
            write_ppm("scratch/l45_pitch36.ppm", px);
        }
        p.destroy();
    }

    check(correct_cover > 0, "the correct pitch draws a torus");
    std::printf("  A wrong pitch is not an error and not a blank screen. Every vertex\n"
                "  after the first is read from the wrong address, and the wrongness\n"
                "  ACCUMULATES: vertex i is off by i*(pitch error) bytes.\n");
}

// ============================================================================
// D. WHAT A WRONG OFFSET DOES
// ============================================================================

void section_d(rig& r)
{
    std::printf("\n=== D. A wrong offset, measured ===\n");

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    engine::gpu_mesh m;
    if (!m.create(*r.dev, up, r.torus.view(), engine::index_mode::indexed, "torus")) { return; }
    if (!SDL_SubmitGPUCommandBuffer(up)) { return; }

    const Uint32 right = static_cast<Uint32>(sizeof(engine::gpu_vertex_pnu));
    const Uint32 pos = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, px));
    const Uint32 nrm = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, nx));
    const Uint32 uv  = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, u));
    const gpu_instance one = still_instance();

    struct row { const char* what; Uint32 p, n, u; };
    const row rows[] = {
        {"correct",                    pos, nrm, uv},
        {"position reads the NORMAL",  nrm, pos, uv},
        {"position off by 4 bytes",    pos + 4, nrm, uv},
    };

    for (const row& rw : rows)
    {
        engine::pipeline_desc d = r.describe_mesh(right, rw.p, rw.n, rw.u);
        engine::gpu_pipeline p;
        if (!p.create(*r.dev, d.info()))
        {
            std::printf("  %-28s pipeline REFUSED\n", rw.what);
            continue;
        }
        const std::vector<Uint8> px = draw_mesh(r, p, m, &one, 1);
        if (!px.empty())
        {
            int x0, y0, x1, y1;
            covered_bounds(px, x0, y0, x1, y1);
            std::printf("  %-28s %6d px, bounding box %dx%d\n",
                        rw.what, count_covered(px), x1 - x0 + 1, y1 - y0 + 1);
            if (rw.p == nrm) { write_ppm("scratch/l45_offset_swapped.ppm", px); }
        }
        p.destroy();
    }
    std::printf("  A normal is a UNIT vector, so reading it as a position collapses the\n"
                "  whole mesh onto a sphere of radius 1 — recognisable, and nothing like\n"
                "  the smear a wrong pitch makes. The symptom names the mistake.\n");
}

// ============================================================================
// E. INDEXED VS EXPANDED
// ============================================================================

void section_e(rig& r)
{
    std::printf("\n=== E. Indexed vs expanded ===\n");

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    engine::gpu_mesh a, b;
    const bool ok_a = a.create(*r.dev, up, r.torus.view(), engine::index_mode::indexed, "indexed");
    const bool ok_b = b.create(*r.dev, up, r.torus.view(), engine::index_mode::expanded, "expanded");
    if (!ok_a || !ok_b || !SDL_SubmitGPUCommandBuffer(up))
    {
        check(false, "both forms uploaded");
        return;
    }

    std::printf("  %-10s %8s %8s %10s %10s %s\n",
                "form", "verts", "indices", "vtx bytes", "idx bytes", "total");
    std::printf("  %-10s %8u %8u %10u %10u %u\n", "indexed",
                a.vertex_count(), a.index_count(), a.vertex_bytes(), a.index_bytes(),
                a.total_bytes());
    std::printf("  %-10s %8u %8u %10u %10u %u\n", "expanded",
                b.vertex_count(), b.index_count(), b.vertex_bytes(), b.index_bytes(),
                b.total_bytes());
    std::printf("  ratio      %.2fx smaller with indices\n",
                static_cast<double>(b.total_bytes()) / static_cast<double>(a.total_bytes()));

    std::printf("  vertex-shader invocations: indexed %u..%u, expanded %u (exactly)\n",
                a.best_case_invocations(), a.worst_case_invocations(),
                b.best_case_invocations());
    std::printf("    best case is %.2fx fewer than the expanded form has no choice about\n",
                static_cast<double>(b.best_case_invocations())
                    / static_cast<double>(a.best_case_invocations()));

    check(a.index_count() == b.vertex_count(),
          "the expanded form has exactly one vertex per index");

    // The claim that actually needs testing: SAME PICTURE.
    const Uint32 right = static_cast<Uint32>(sizeof(engine::gpu_vertex_pnu));
    engine::pipeline_desc d = r.describe_mesh(
        right,
        static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, px)),
        static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, nx)),
        static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, u)));
    engine::gpu_pipeline p;
    if (!p.create(*r.dev, d.info())) { check(false, "pipeline"); return; }

    const gpu_instance one = still_instance();
    const std::vector<Uint8> pa = draw_mesh(r, p, a, &one, 1);
    const std::vector<Uint8> pb = draw_mesh(r, p, b, &one, 1);

    int differing = 0;
    int max_delta = 0;
    for (std::size_t i = 0; i + 3 < pa.size(); i += 4)
    {
        int d3 = 0;
        for (int c = 0; c < 3; ++c)
        {
            d3 = SDL_max(d3, SDL_abs(static_cast<int>(pa[i + static_cast<std::size_t>(c)])
                                   - static_cast<int>(pb[i + static_cast<std::size_t>(c)])));
        }
        if (d3 != 0) { ++differing; }
        max_delta = SDL_max(max_delta, d3);
    }
    std::printf("  same pipeline, both meshes: %d differing pixels, max channel delta %d\n",
                differing, max_delta);
    check(differing == 0, "indexed and expanded draw the identical picture");
    write_ppm("scratch/l45_torus.ppm", pa);
    p.destroy();
}

// ============================================================================
// F. WIDENING — what fills the components you did not supply
// ============================================================================

void section_f(rig& r)
{
    std::printf("\n=== F. FLOAT3 into a float4: what does the hardware put in w? ===\n");

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    engine::gpu_mesh m;
    if (!m.create(*r.dev, up, r.torus.view(), engine::index_mode::indexed, "torus")) { return; }
    if (!SDL_SubmitGPUCommandBuffer(up)) { return; }

    const Uint32 right = static_cast<Uint32>(sizeof(engine::gpu_vertex_pnu));
    const Uint32 pos = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, px));
    const Uint32 nrm = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, nx));
    const Uint32 uv  = static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, u));

    // `placement` is (ox, oy, oz, scale). Supply only the first three and the
    // shader's `.w` — the SCALE — is whatever the hardware fills in. Coverage
    // reads the answer off the screen: 0 fills mean an invisible mesh, 1 fills
    // mean a mesh at scale 1.0.
    gpu_instance one = still_instance(0.62f);

    engine::pipeline_desc d4 = r.describe_mesh(right, pos, nrm, uv,
                                               SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4);
    engine::pipeline_desc d3 = r.describe_mesh(right, pos, nrm, uv,
                                               SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3);
    engine::gpu_pipeline p4, p3;
    if (!p4.create(*r.dev, d4.info()) || !p3.create(*r.dev, d3.info()))
    {
        check(false, "both pipelines created");
        return;
    }

    const std::vector<Uint8> a = draw_mesh(r, p4, m, &one, 1);
    const std::vector<Uint8> b = draw_mesh(r, p3, m, &one, 1);

    gpu_instance ref = still_instance(1.0f);
    const std::vector<Uint8> c = draw_mesh(r, p4, m, &ref, 1);

    const int ca = count_covered(a);
    const int cb = count_covered(b);
    const int cc = count_covered(c);
    std::printf("  FLOAT4, scale 0.62 supplied : %6d px\n", ca);
    std::printf("  FLOAT3, w filled by hardware: %6d px\n", cb);
    std::printf("  FLOAT4, scale 1.00 supplied : %6d px   <- what w = 1 would look like\n", cc);

    if (cb == 0)
    {
        std::printf("  => the hardware filled w with 0. The mesh collapsed to a point.\n");
    }
    else if (SDL_abs(cb - cc) < cc / 20)
    {
        std::printf("  => the hardware filled w with 1. This matches the Vulkan and D3D12\n"
                    "     rule (missing components are 0, 0, 0, 1), measured on Metal here.\n");
    }
    else
    {
        std::printf("  => neither 0 nor 1 — investigate before relying on this.\n");
    }
    check(cb == 0 || SDL_abs(cb - cc) < cc / 20, "w is filled with a defined value");

    // The layout report should have flagged this as `widening`, not as a problem.
    const SDL_LogPriority saved = SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_CRITICAL);
    const engine::layout_report lr = d3.check_layout(r.mesh_vs.inputs(), "float3 into float4");
    SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, saved);
    std::printf("  check_layout: %d widening note(s), %d problem(s)\n", lr.widening, lr.problems());
    check(lr.widening == 1 && lr.problems() == 0,
          "check_layout reports widening as a note, not an error");

    p4.destroy();
    p3.destroy();
}

// ============================================================================
// G. FOUR FLOATS VS FOUR BYTES
// ============================================================================

void section_g(rig& r)
{
    std::printf("\n=== G. The triangle's colour: 28 bytes a vertex, or 16 ===\n");

    // Lesson 4.4's ACTUAL literals, not their byte-exact equivalents. The
    // comparison is only worth making against the picture that lesson drew: pick
    // floats that happen to be k/255 and the quantisation is exact by
    // construction, which proves nothing about quantisation.
    const vertex_f4 f4[3] = {
        { -0.8f, -0.8f, 0.0f,  0.92f, 0.35f, 0.31f, 1.0f },
        {  0.8f, -0.8f, 0.0f,  0.35f, 0.82f, 0.47f, 1.0f },
        {  0.0f,  0.8f, 0.0f,  0.37f, 0.59f, 0.92f, 1.0f },
    };
    const vertex_u4 u4[3] = {
        { -0.8f, -0.8f, 0.0f,  235,  89,  79, 255 },
        {  0.8f, -0.8f, 0.0f,   89, 209, 120, 255 },
        {  0.0f,  0.8f, 0.0f,   94, 150, 235, 255 },
    };

    std::printf("  sizeof(vertex with float4 colour) = %zu bytes\n", sizeof(vertex_f4));
    std::printf("  sizeof(vertex with UBYTE4 colour) = %zu bytes   (%.0f%% smaller)\n",
                sizeof(vertex_u4),
                100.0 * (1.0 - static_cast<double>(sizeof(vertex_u4))
                                 / static_cast<double>(sizeof(vertex_f4))));

    auto draw = [&](const void* data, std::size_t stride,
                    SDL_GPUVertexElementFormat colour_format,
                    std::size_t colour_offset) -> std::vector<Uint8>
    {
        engine::pipeline_desc d(*r.dev, r.tri_vs.handle(), r.tri_fs.handle());
        d.colour_target_format(r.format)
         .vertex_buffer(0, static_cast<Uint32>(stride))
         .attribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0)
         .attribute(1, 0, colour_format, static_cast<Uint32>(colour_offset));

        engine::gpu_pipeline p;
        if (!p.create(*r.dev, d.info())) { return {}; }

        engine::gpu_buffer vb;
        const Uint32 bytes = static_cast<Uint32>(stride * 3);
        if (!vb.create(*r.dev, SDL_GPU_BUFFERUSAGE_VERTEX, bytes)) { return {}; }

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(r.dev->handle());
        if (!vb.upload(cb, data, bytes)) { return {}; }

        SDL_GPUColorTargetInfo cti{};
        cti.texture = r.target;
        cti.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
        cti.load_op = SDL_GPU_LOADOP_CLEAR;
        cti.store_op = SDL_GPU_STOREOP_STORE;

        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, p.handle());
        SDL_GPUBufferBinding bb{};
        bb.buffer = vb.handle();
        SDL_BindGPUVertexBuffers(pass, 0, &bb, 1);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);

        std::vector<Uint8> out = read_target(r, cb);
        p.destroy();
        return out;
    };

    const std::vector<Uint8> a = draw(f4, sizeof(vertex_f4),
                                      SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                                      offsetof(vertex_f4, r));
    const std::vector<Uint8> b = draw(u4, sizeof(vertex_u4),
                                      SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
                                      offsetof(vertex_u4, r));
    if (a.empty() || b.empty()) { check(false, "both triangles drew"); return; }

    int differing = 0;
    int max_delta = 0;
    for (std::size_t i = 0; i + 3 < a.size(); i += 4)
    {
        int d3 = 0;
        for (int c = 0; c < 3; ++c)
        {
            d3 = SDL_max(d3, SDL_abs(static_cast<int>(a[i + static_cast<std::size_t>(c)])
                                   - static_cast<int>(b[i + static_cast<std::size_t>(c)])));
        }
        if (d3 != 0) { ++differing; }
        max_delta = SDL_max(max_delta, d3);
    }
    std::printf("  coverage: %d px vs %d px\n", count_covered(a), count_covered(b));
    std::printf("  %d of %d pixels differ, by at most %d code out of 255\n",
                differing, k_w * k_h, max_delta);
    check(count_covered(a) == count_covered(b), "both cover the same pixels");
    check(max_delta <= 2, "the two pictures agree to within a code or two");
}

// ============================================================================
// H. THE COMPOSITION
// ============================================================================

void section_h(rig& r)
{
    std::printf("\n=== H. One frame of `engine --gpu`, rebuilt offscreen ===\n");

    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(r.dev->handle());
    engine::gpu_mesh m;
    if (!m.create(*r.dev, up, r.torus.view(), engine::index_mode::indexed, "torus")) { return; }
    if (!SDL_SubmitGPUCommandBuffer(up)) { return; }

    const Uint32 right = static_cast<Uint32>(sizeof(engine::gpu_vertex_pnu));
    engine::pipeline_desc d = r.describe_mesh(
        right,
        static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, px)),
        static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, nx)),
        static_cast<Uint32>(offsetof(engine::gpu_vertex_pnu, u)));
    engine::gpu_pipeline p;
    if (!p.create(*r.dev, d.info())) { return; }

    // The seven placements src/main.cpp uses, frozen at t = 0.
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

    const std::vector<Uint8> px = draw_mesh(r, p, m, seven, 7);
    if (px.empty()) { check(false, "the scene drew"); p.destroy(); return; }

    int x0, y0, x1, y1;
    covered_bounds(px, x0, y0, x1, y1);
    const int cover = count_covered(px);
    std::printf("  seven instances, one vertex buffer, one index buffer, one draw call\n");
    std::printf("  covered %d of %d px (%.1f%%), bounding box (%d,%d)..(%d,%d)\n",
                cover, k_w * k_h, 100.0 * cover / (k_w * k_h), x0, y0, x1, y1);
    std::printf("  per-frame bytes: %zu (instances) against %u on the device (geometry)"
                " = %.3f%%\n",
                sizeof(gpu_instance) * 7, m.total_bytes(),
                100.0 * static_cast<double>(sizeof(gpu_instance) * 7)
                    / static_cast<double>(m.total_bytes()));

    check(cover > 0, "the seven-instance scene covers pixels");
    check(x0 > 0 && y0 > 0 && x1 < k_w - 1 && y1 < k_h - 1,
          "the whole scene is inside the target — nothing is clipped by the frame");
    write_ppm("scratch/l45_scene.ppm", px);
    p.destroy();
}

} // namespace

int main(int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_45 — vertex buffers and layouts, measured\n");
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
        std::printf("could not build the offscreen rig — are the shaders and assets"
                    " beside this binary?\n");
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
    section_h(r);

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    r.destroy();
    gpu.destroy();
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
