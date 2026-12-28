// scratch/verify_48.cpp — the numeric harness behind Lesson 4.8.
//
//   A. THE CONVENTIONS THE PORT STANDS ON. Every promise Modules 2 and 3 made
//      about handedness, depth range, winding and packing, asserted against SDL's
//      own enumerators. If this section is green, the port is an API change.
//   B. WHAT ACTUALLY HAD TO CHANGE. The list, and the measurement behind the one
//      item on it that is not bookkeeping: three of the four built-in meshes carry
//      no normals, and a vertex shader cannot invent them.
//   C. A 3x3 THROUGH A CONSTANT BUFFER. `float3x3` against three explicit
//      columns, from the same 48 bytes, measured — because a silently transposed
//      normal matrix is a lighting bug that looks like a modelling bug.
//   D. THE SAME SCENE, BOTH RASTERIZERS, PER PIXEL. Coverage first, then colour,
//      because they fail for different reasons and a single number would hide it.
//   E. WHAT THE MATERIAL CHEAT COST. Draw calls, pipeline binds, and what sorting
//      the list is worth.
//   F. THE SHADING EQUATION, BOTH SIDES. `engine::shade()` against
//      `scene.frag.hlsl` over 4,096 view directions at once, into a float target,
//      so the comparison is against the exact number.
//   G. THE PICTURES, for the lesson's figures.
//
// Build (from the repository root, after `cmake --build build`):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       -I build/_deps/stb-src scratch/verify_48.cpp \
//       src/gfx/{gpu_device,gpu_shader,gpu_buffer,gpu_pipeline,gpu_mesh}.cpp \
//       src/gfx/{gpu_present,gpu_texture,gpu_scene,image,framebuffer,raster}.cpp \
//       src/gfx/{colour,depth_buffer,texture,mesh,obj,clip}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,$PWD/build/_deps/sdl3-build \
//       -o build/verify_48
//
// Run it from `build/`, so that `SDL_GetBasePath()` finds `shaders/` and `assets/`.

#include <engine/gfx/clip.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_mesh.hpp>
#include <engine/gfx/gpu_pipeline.hpp>
#include <engine/gfx/gpu_scene.hpp>
#include <engine/gfx/gpu_shader.hpp>
#include <engine/gfx/gpu_texture.hpp>
#include <engine/gfx/gpu_uniform.hpp>
#include <engine/gfx/image.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/obj.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/gfx/texture.hpp>
#include <engine/gfx/viewport.hpp>
#include <engine/math/mat3.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/transform.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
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

// The scene camera, identical to the demo's and to Module 3's, so every number
// here is comparable with a picture somebody can actually put on screen.
constexpr float k_fovy = 55.0f * 3.14159265358979f / 180.0f;
constexpr float k_near = 0.3f;
constexpr float k_far = 100.0f;

constexpr int k_scene_w = 320;   // the framebuffer Modules 1-3 have always used
constexpr int k_scene_h = 180;

constexpr int k_probe_w = 64;    // the shading grid: 4,096 view directions
constexpr int k_probe_h = 64;

// ---------------------------------------------------------------------------
// The scene, described once
// ---------------------------------------------------------------------------
//
// A copy of three of `build_scene`'s objects, because `build_scene` lives in the
// demo's anonymous namespace and this harness cannot link to it. The duplication
// is real and it is the same duplication `verify_47` had for `gpu_instance` — and
// it is the fourth harness in a row to want a piece of the demo it cannot have.
// Module 5's engine/demo split is where a scene stops being a private detail of
// `main.cpp`; until then, the numbers below are transcribed and the transcription
// is checked by eye.

struct probe_object
{
    engine::transform xform;
    engine::mesh_data geometry;   ///< AFTER normal generation — what BOTH paths draw
    Uint32 tint = 0xFFFFFFFFu;
    engine::material mat{};   // Lesson 6.5: was a bare microsurface
    bool closed = true;
    bool textured = false;
};

/// Module 3's `solids` scene: the icosahedron, the slab and the plinth.
///
/// `t` is the animation time; passing a fixed value makes every measurement here
/// reproducible, which is why nothing in this file animates.
std::vector<probe_object> build_solids(float t)
{
    std::vector<probe_object> out;
    const engine::mat3 spinning = engine::rotation_y(t);

    constexpr Uint32 k_amber = 0xFFE0A83Cu;
    constexpr Uint32 k_teal = 0xFF3CB8A8u;
    constexpr Uint32 k_violet = 0xFFA070D8u;

    {
        probe_object o;
        o.xform.scale = {0.9f, 0.9f, 0.9f};
        o.xform.position = {0.0f, 1.0f, 0.0f};
        o.xform.rotation = spinning * engine::rotation_x(0.5f);
        o.geometry = engine::with_normals(engine::icosahedron_mesh(),
                                          engine::normal_style::flat);
        o.mat.tint = k_amber;
        o.mat.surface = {.roughness = 0.49f};   // 6.4: dielectric
        o.closed = true;
        out.push_back(std::move(o));
    }
    {
        probe_object o;
        o.xform.scale = {1.8f, 0.35f, 0.9f};
        o.xform.position = {-1.6f, 0.5f, 0.4f};
        o.xform.rotation = spinning;
        o.geometry = engine::with_normals(engine::cube_mesh(), engine::normal_style::flat);
        o.mat.tint = k_teal;
        o.mat.surface = {.roughness = 0.49f, .metallic = 1.0f};   // 6.4: a metal
        o.closed = true;
        out.push_back(std::move(o));
    }
    {
        probe_object o;
        o.xform.scale = {1.2f, 0.25f, 1.2f};
        o.xform.position = {1.4f, 0.125f, 0.9f};
        o.geometry = engine::with_normals(engine::cube_mesh(), engine::normal_style::flat);
        o.mat.tint = k_violet;
        o.mat.surface = {};   // the control: no highlight at all
        o.closed = true;
        out.push_back(std::move(o));
    }
    return out;
}

/// Lesson 3.2's ground plane, one quad, with the checker on it.
std::vector<probe_object> build_floor_scene()
{
    constexpr float k_x = 9.0f;
    constexpr float k_near_z = 6.0f;
    constexpr float k_far_z = -30.0f;
    constexpr float k_cell = 3.0f;

    engine::mesh_data plane;
    plane.vertices = {{-k_x, 0.0f, k_near_z}, {-k_x, 0.0f, k_far_z},
                      {k_x, 0.0f, k_far_z},   {k_x, 0.0f, k_near_z}};
    plane.uvs = {{-k_x / k_cell, k_near_z / k_cell}, {-k_x / k_cell, k_far_z / k_cell},
                 {k_x / k_cell, k_far_z / k_cell},   {k_x / k_cell, k_near_z / k_cell}};
    plane.indices = {0, 1, 2, 0, 2, 3};

    probe_object o;
    o.geometry = engine::with_normals(plane.view(), engine::normal_style::flat);
    o.mat.tint = 0xFFE0A83Cu;
    o.closed = false;
    o.textured = true;

    std::vector<probe_object> out;
    out.push_back(std::move(o));
    return out;
}

// ---------------------------------------------------------------------------
// The software renderer, in forty lines
// ---------------------------------------------------------------------------
//
// The demo's `collect_triangles` plus `draw_triangles`, reduced to what this
// comparison needs and calling exactly the same `engine::fill_triangle` the demo
// does. It has no near-plane clipping, and §D asserts that no triangle in the
// test scene crosses the near plane rather than assuming it — an assumption that
// silently stops holding is how a harness starts lying.

struct software_result
{
    int clipped_triangles = 0;   ///< triangles the near plane actually cut
    int dropped_triangles = 0;   ///< …and triangles it removed entirely
};

software_result render_software(engine::framebuffer& fb, engine::depth_buffer& depth,
                                const std::vector<probe_object>& objects,
                                const engine::mat4& view_from_world,
                                const engine::mat4& proj, const engine::viewport& vp,
                                const engine::lighting& lights, engine::vec3 eye,
                                engine::specular_model model,
                                const engine::texture* checker, bool correct_normals)
{
    software_result result;

    for (const probe_object& obj : objects)
    {
        const engine::mat4 world_from_model = engine::parent_from_local(obj.xform);
        const engine::mat3 to_world_normal = correct_normals
            ? engine::normal_matrix(world_from_model)
            : engine::linear_of(world_from_model);

        const engine::mesh m = obj.geometry.view();

        // CLIP space, not screen space — the clipper's arithmetic is only valid
        // before the divide, which is why `clip_vertex` and `vertex` are two types
        // (Lesson 3.3 §4.1).
        std::vector<engine::clip_vertex> clipped(m.vertices.size());
        for (std::size_t i = 0; i < m.vertices.size(); ++i)
        {
            const engine::vec3 world = engine::xyz(world_from_model
                                                 * engine::point(m.vertices[i]));
            const engine::vec3 view = engine::xyz(view_from_world * engine::point(world));

            engine::clip_vertex& cv = clipped[i];
            cv.position = proj * engine::point(view);
            cv.uv = m.uv_at(i);
            cv.colour = obj.mat.tint;
            cv.normal = to_world_normal * m.normal_at(i);
            cv.world = world;
        }

        engine::fill_style style;
        style.interp = engine::interpolation::perspective;
        style.shade = engine::shading::lit;
        style.lights = &lights;
        style.model = model;
        style.eye = eye;
        style.surface = obj.mat.surface;
        style.cull = obj.closed ? engine::cull_mode::back : engine::cull_mode::none;
        if (obj.textured && checker != nullptr)
        {
            style.albedo.image = checker;
            style.albedo.samp.texel_filter = engine::filter::linear;
        }

        // The divide and the viewport, in one place, so the clipped corners take
        // exactly the same route the original ones do.
        auto to_screen = [&](const engine::clip_vertex& cv) {
            const float inv_w = (cv.position.w != 0.0f) ? 1.0f / cv.position.w : 0.0f;
            const engine::vec3 ndc{cv.position.x * inv_w, cv.position.y * inv_w,
                                   cv.position.z * inv_w};
            const engine::vec3 px = vp.to_screen(ndc);
            engine::vertex v;
            v.x = static_cast<int>(std::lround(px.x));
            v.y = static_cast<int>(std::lround(px.y));
            v.z = px.z;
            v.inv_w = inv_w;
            v.u = cv.uv.x;
            v.v = cv.uv.y;
            v.colour = cv.colour;
            v.normal = cv.normal;
            v.world = cv.world;
            return v;
        };

        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3)
        {
            const engine::clip_vertex tri[3] = {clipped[m.indices[t + 0]],
                                                clipped[m.indices[t + 1]],
                                                clipped[m.indices[t + 2]]};
            engine::clip_vertex poly[engine::k_clip_max_vertices];
            const std::size_t n = engine::clip_polygon_near(tri, poly);

            if (n == 0) { ++result.dropped_triangles; continue; }
            if (n > 3) { ++result.clipped_triangles; }

            // Fan from the first corner: (0, k-1, k). A convex polygon cut by one
            // plane has at most four corners, so this is at most two triangles.
            const engine::vertex a = to_screen(poly[0]);
            for (std::size_t k = 2; k < n; ++k)
            {
                engine::fill_triangle(fb, &depth, a, to_screen(poly[k - 1]),
                                      to_screen(poly[k]), style);
            }
        }
    }

    return result;
}

// ---------------------------------------------------------------------------
// Device-side plumbing
// ---------------------------------------------------------------------------

/// A colour target and the transfer buffer that reads it back.
struct target
{
    engine::gpu_device* dev = nullptr;
    SDL_GPUTexture* colour = nullptr;
    SDL_GPUTransferBuffer* readback = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    int w = 0;
    int h = 0;
    int bytes_per_texel = 4;

    bool create(engine::gpu_device& d, int width, int height, SDL_GPUTextureFormat fmt,
                int bpt)
    {
        dev = &d;
        w = width;
        h = height;
        format = fmt;
        bytes_per_texel = bpt;

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = fmt;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = static_cast<Uint32>(width);
        ti.height = static_cast<Uint32>(height);
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        colour = SDL_CreateGPUTexture(d.handle(), &ti);
        if (colour == nullptr) { return false; }

        SDL_GPUTransferBufferCreateInfo tb{};
        tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        tb.size = static_cast<Uint32>(width * height * bpt);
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
    }
};

/// Submit `cb`, wait for the GPU to finish, and bring the target's pixels back.
///
/// The fence is what makes this a MEASUREMENT rather than a race: without it the
/// map below reads whatever was in the transfer buffer before the copy landed.
std::vector<Uint8> download(target& t, SDL_GPUCommandBuffer* cb)
{
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = t.colour;
    src.w = static_cast<Uint32>(t.w);
    src.h = static_cast<Uint32>(t.h);
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = t.readback;
    dst.pixels_per_row = static_cast<Uint32>(t.w);
    dst.rows_per_layer = static_cast<Uint32>(t.h);
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (fence == nullptr) { return {}; }
    SDL_WaitForGPUFences(t.dev->handle(), true, &fence, 1);
    SDL_ReleaseGPUFence(t.dev->handle(), fence);

    std::vector<Uint8> px(static_cast<std::size_t>(t.w) * static_cast<std::size_t>(t.h)
                          * static_cast<std::size_t>(t.bytes_per_texel));
    const void* mapped = SDL_MapGPUTransferBuffer(t.dev->handle(), t.readback, false);
    if (mapped == nullptr) { return {}; }
    std::memcpy(px.data(), mapped, px.size());
    SDL_UnmapGPUTransferBuffer(t.dev->handle(), t.readback);
    return px;
}

void write_ppm(const char* path, const Uint8* rgba, int w, int h)
{
    SDL_IOStream* io = SDL_IOFromFile(path, "wb");
    if (io == nullptr) { return; }
    char header[64];
    const int n = SDL_snprintf(header, sizeof(header), "P6\n%d %d\n255\n", w, h);
    SDL_WriteIO(io, header, static_cast<std::size_t>(n));
    std::vector<Uint8> rgb(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 3u);
    for (std::size_t i = 0, o = 0; o < rgb.size(); i += 4, o += 3)
    {
        rgb[o + 0] = rgba[i + 0];
        rgb[o + 1] = rgba[i + 1];
        rgb[o + 2] = rgba[i + 2];
    }
    SDL_WriteIO(io, rgb.data(), rgb.size());
    SDL_CloseIO(io);
}

// ============================================================================
// A. THE CONVENTIONS THE PORT STANDS ON
// ============================================================================

void section_a()
{
    std::printf("\n=== A. The conventions Modules 2 and 3 fixed on purpose ===\n");

    // Winding. Lesson 3.4's `is_front_facing` calls a triangle front-facing when
    // its signed area is positive, i.e. counter-clockwise on a +y-down screen with
    // the y flip already applied; `pipeline_desc` sets COUNTER_CLOCKWISE. The two
    // were chosen to agree and §D is what proves they do.
    engine::gpu_device probe_only;   // not created; we only need the enum values
    (void)probe_only;
    check(SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE != SDL_GPU_FRONTFACE_CLOCKWISE,
          "SDL distinguishes the two windings (sanity)");

    // Depth. Lesson 2.11's viewport maps NDC z in [0,1] to [min_depth, max_depth],
    // and SDL_GPU's NDC puts 0 at the near plane — so LESS is nearer on both sides.
    const engine::viewport vp{0.0f, 0.0f, 320.0f, 180.0f, 0.0f, 1.0f};
    const engine::vec3 at_near = vp.to_screen({0.0f, 0.0f, 0.0f});
    const engine::vec3 at_far = vp.to_screen({0.0f, 0.0f, 1.0f});
    check(at_near.z == 0.0f && at_far.z == 1.0f,
          "device depth runs 0 at near to 1 at far, both sides");

    // The y flip. NDC +y is up; a framebuffer's row 0 is the top. Lesson 2.11 put
    // that single sign in `to_screen`, and SDL_GPU applies the identical flip to
    // its own NDC when it writes to a texture, which is why the port did not need
    // a second one.
    const engine::vec3 top = vp.to_screen({0.0f, 1.0f, 0.0f});
    const engine::vec3 bottom = vp.to_screen({0.0f, -1.0f, 0.0f});
    check(top.y < bottom.y, "NDC +y lands on the TOP row (the one flip, in one place)");

    // The matrix. Lesson 4.6 measured that our column-major `mat4` crosses a
    // constant buffer untouched; the port depends on it for both matrices now
    // rather than one.
    check(sizeof(engine::mat4) == 64 && sizeof(engine::camera_uniforms) == 64,
          "mat4 is sixteen floats and the camera block is exactly that");
    check(sizeof(engine::object_uniforms) == 112,
          "object block = mat4 (64) + three padded columns (48)");
    // REPAIRED BY LESSON 6.8, AND THE REPAIR IS THE POINT. This used to read
    // `== 64 && == 32`, which is not what the message claims and not what 4.8
    // cared about: the invariant is that a constant buffer occupies a whole
    // number of 16-byte REGISTERS, and pinning the light block's size to 64
    // meant that growing it — which 6.8 does, to 176, to carry the light's
    // matrix — failed a test about register packing for a reason that has
    // nothing to do with register packing. An assertion that is stricter than
    // its own message fails correct code.
    check(sizeof(engine::scene_light_uniforms) % 16 == 0
              && sizeof(engine::material_uniforms) % 16 == 0,
          "the two fragment blocks fill whole registers");
    check(sizeof(engine::scene_light_uniforms) == 176
              && sizeof(engine::material_uniforms) == 32,
          "…and are 176 and 32 bytes as of Lesson 6.8 (the light block carries "
          "the light's clip matrix and eleven shadow parameters; the material "
          "block has not moved since 6.4)");

    // The sampler enums, cast rather than translated — Lesson 3.9 wrote them to
    // match, Lesson 4.7 collected, and the ported scene collects again.
    check(static_cast<int>(engine::filter::linear) == SDL_GPU_FILTER_LINEAR
              && static_cast<int>(engine::address_mode::repeat)
                     == SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
          "filter and address_mode are still casts");

    std::printf("  Six promises, made between Lessons 2.5 and 3.9, all still standing.\n");
    std::printf("  That is what makes the rest of this file a port rather than a rewrite.\n");
}

// ============================================================================
// B. WHAT ACTUALLY HAD TO CHANGE
// ============================================================================

void section_b()
{
    std::printf("\n=== B. What the port had to change ===\n");

    struct row { const char* what; const char* verdict; };
    const row rows[] = {
        {"the projection matrix",        "unchanged - engine::perspective, both sides"},
        {"the view matrix",              "unchanged - engine::look_at, both sides"},
        {"T*R*S composition",            "unchanged - parent_from_local, both sides"},
        {"the normal matrix",            "unchanged - normal_matrix, both sides"},
        {"the shading equation",         "TRANSLATED to HLSL - see F, which measures it"},
        {"view -> clip as two hops",     "FOLDED into one CPU multiply per frame"},
        {"the material, per triangle",   "GONE - it is per DRAW now; see E"},
        {"the cull mode, per object",    "GONE - it is a PIPELINE now; see E"},
        {"the face-normal fallback",     "MOVED into the geometry; measured below"},
        {"flat vs smooth, on a key",     "MOVED into the vertex buffer; measured below"},
    };
    for (const row& r : rows) { std::printf("  %-28s %s\n", r.what, r.verdict); }

    std::printf("\n  The normals, counted:\n");
    struct mesh_row { const char* name; engine::mesh m; };
    const mesh_row meshes[] = {
        {"cube",         engine::cube_mesh()},
        {"quad",         engine::quad_mesh()},
        {"icosahedron",  engine::icosahedron_mesh()},
    };

    for (const mesh_row& mr : meshes)
    {
        const engine::mesh_data flat = engine::with_normals(mr.m, engine::normal_style::flat);
        const engine::mesh_data smooth =
            engine::with_normals(mr.m, engine::normal_style::smooth);
        std::printf("    %-12s authored normals: %-3s   positions %3zu"
                    "  ->  flat %3zu vertices, smooth %3zu\n",
                    mr.name, mr.m.normals.empty() ? "NO" : "yes",
                    mr.m.vertices.size(), flat.vertices.size(), smooth.vertices.size());
        check(flat.normals.size() == flat.vertices.size(), "flat: one normal per vertex");
        check(smooth.normals.size() == smooth.vertices.size(), "smooth: one normal per vertex");
    }

    // The cube is the case worth stating: 8 positions, 24 flat vertices — exactly
    // the number Lesson 3.5 measured in a loaded OBJ cube, arrived at from the
    // generating side.
    const engine::mesh_data cube_flat =
        engine::with_normals(engine::cube_mesh(), engine::normal_style::flat);
    check(cube_flat.vertices.size() == 36,
          "a cube's 12 triangles become 36 unshared vertices under FLAT");
    check(engine::with_normals(engine::cube_mesh(),
                               engine::normal_style::smooth).vertices.size() == 8,
          "…and stay 8 under SMOOTH, where the sharing survives");

    // Area weighting, checked on a shape whose answer is known: a unit cube's
    // smooth normal at a corner is the corner direction, because three equal-area
    // faces meet there.
    const engine::mesh_data cube_smooth =
        engine::with_normals(engine::cube_mesh(), engine::normal_style::smooth);
    const engine::vec3 n0 = cube_smooth.normals[0];
    const engine::vec3 want = engine::normalised(engine::vec3{-1.0f, -1.0f, -1.0f});
    const float dot0 = engine::dot(n0, want);
    std::printf("    smooth cube corner normal . (-1,-1,-1)/sqrt3 = %.6f\n",
                static_cast<double>(dot0));
    check(dot0 > 0.9999f, "the averaged corner normal points along the corner");

    // A file's normals are authorship and must survive untouched.
    engine::mesh_data torus;
    if (engine::load_obj(engine::asset_path("torus.obj").c_str(), torus).ok())
    {
        const engine::mesh_data kept =
            engine::with_normals(torus.view(), engine::normal_style::flat);
        bool identical = kept.normals.size() == torus.normals.size();
        for (std::size_t i = 0; identical && i < kept.normals.size(); ++i)
        {
            identical = kept.normals[i].x == torus.normals[i].x
                     && kept.normals[i].y == torus.normals[i].y
                     && kept.normals[i].z == torus.normals[i].z;
        }
        check(identical, "torus.obj's authored normals pass through bit for bit");
    }
}

// ============================================================================
// C. A 3x3 THROUGH A CONSTANT BUFFER
// ============================================================================

struct probe_params { float d, a, near_z, reversed; };

void section_c(engine::gpu_device& gpu)
{
    std::printf("\n=== C. float3x3 against three explicit columns ===\n");

    engine::gpu_shader vs, fs;
    if (!vs.load(gpu, "depth_probe.vert", engine::shader_stage::vertex)
        || !fs.load(gpu, "matrix_probe.frag", engine::shader_stage::fragment))
    {
        std::printf("  (probe shaders missing — skipped)\n");
        return;
    }

    // A float target, so the answer is the number and not a rounded byte.
    const SDL_GPUTextureFormat fmt = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    if (!SDL_GPUTextureSupportsFormat(gpu.handle(), fmt, SDL_GPU_TEXTURETYPE_2D,
                                      SDL_GPU_TEXTUREUSAGE_COLOR_TARGET))
    {
        std::printf("  (no float colour target on this device — skipped)\n");
        vs.destroy();
        fs.destroy();
        return;
    }

    target t;
    if (!t.create(gpu, 8, 8, fmt, 16)) { return; }

    engine::pipeline_desc pd(gpu, vs.handle(), fs.handle());
    pd.colour_target_format(fmt);
    engine::gpu_pipeline pipe;
    if (!pipe.create(gpu, pd.info())) { t.destroy(); return; }

    // A matrix whose transpose is unmistakably different — no symmetry anywhere,
    // and entries far enough apart that a mix-up cannot hide in rounding.
    const engine::mat3 m{engine::vec3{1.0f, 2.0f, 3.0f},     // column 0
                         engine::vec3{40.0f, 50.0f, 60.0f},  // column 1
                         engine::vec3{700.0f, 800.0f, 900.0f}};
    const engine::vec3 v{1.0f, 0.1f, 0.01f};
    const engine::vec3 want = m * v;

    struct columns { engine::vec4 c0, c1, c2; };
    const columns cols{{m.c0.x, m.c0.y, m.c0.z, 0.0f},
                       {m.c1.x, m.c1.y, m.c1.z, 0.0f},
                       {m.c2.x, m.c2.y, m.c2.z, 0.0f}};

    auto run = [&](float mode) -> engine::vec3 {
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
        if (cb == nullptr) { return {}; }

        SDL_GPUColorTargetInfo cti{};
        cti.texture = t.colour;
        cti.load_op = SDL_GPU_LOADOP_CLEAR;
        cti.store_op = SDL_GPU_STOREOP_STORE;

        const probe_params geom{1.0f, 0.0f, 0.0f, 0.0f};   // a full-target surface
        SDL_PushGPUVertexUniformData(cb, 0, &geom, sizeof(geom));

        struct probe_block { engine::vec4 c0, c1, c2, v; } block{cols.c0, cols.c1, cols.c2,
                                                                 {v.x, v.y, v.z, mode}};
        SDL_PushGPUFragmentUniformData(cb, 0, &block, sizeof(block));
        SDL_PushGPUFragmentUniformData(cb, 1, &cols, sizeof(cols));

        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, pipe.handle());
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);

        const std::vector<Uint8> px = download(t, cb);
        if (px.empty()) { return {}; }
        float f[4];
        std::memcpy(f, px.data(), sizeof(f));
        return engine::vec3{f[0], f[1], f[2]};
    };

    const engine::vec3 by_matrix = run(0.0f);
    const engine::vec3 by_columns = run(1.0f);
    const engine::vec3 transposed = engine::transpose(m) * v;

    std::printf("  CPU  m * v                 = (%9.3f, %9.3f, %9.3f)\n",
                static_cast<double>(want.x), static_cast<double>(want.y),
                static_cast<double>(want.z));
    std::printf("  CPU  transpose(m) * v      = (%9.3f, %9.3f, %9.3f)\n",
                static_cast<double>(transposed.x), static_cast<double>(transposed.y),
                static_cast<double>(transposed.z));
    std::printf("  GPU  mul(float3x3, v)      = (%9.3f, %9.3f, %9.3f)\n",
                static_cast<double>(by_matrix.x), static_cast<double>(by_matrix.y),
                static_cast<double>(by_matrix.z));
    std::printf("  GPU  c0*x + c1*y + c2*z    = (%9.3f, %9.3f, %9.3f)\n",
                static_cast<double>(by_columns.x), static_cast<double>(by_columns.y),
                static_cast<double>(by_columns.z));

    auto close_to = [](engine::vec3 a, engine::vec3 b) {
        return std::fabs(a.x - b.x) < 1e-3f && std::fabs(a.y - b.y) < 1e-3f
            && std::fabs(a.z - b.z) < 1e-3f;
    };

    check(close_to(by_columns, want),
          "three explicit columns reproduce m * v exactly (what the engine ships)");

    if (close_to(by_matrix, want))
    {
        std::printf("  float3x3 agrees: this toolchain packs constant-buffer matrices\n");
        std::printf("  COLUMN-MAJOR, which is DXC's default and what our storage assumes.\n");
        std::printf("  It is still not what we ship, because the default is a default.\n");
    }
    else if (close_to(by_matrix, transposed))
    {
        std::printf("  float3x3 gives the TRANSPOSE. The spelling the engine avoided is\n");
        std::printf("  the one that would have lit every scene from the wrong direction.\n");
    }
    else
    {
        std::printf("  float3x3 gives neither — which is the strongest possible argument\n");
        std::printf("  for not depending on it.\n");
    }

    pipe.destroy();
    t.destroy();
    vs.destroy();
    fs.destroy();
}

// ============================================================================
// D and G. THE SAME SCENE, BOTH RASTERIZERS
// ============================================================================

struct gpu_scene_output
{
    std::vector<Uint8> pixels;    ///< RGBA8, sRGB-encoded by the hardware
    engine::draw_stats stats;
    bool ok = false;
};

gpu_scene_output render_gpu(engine::gpu_device& gpu, engine::gpu_scene_renderer& renderer,
                            const std::vector<probe_object>& objects,
                            const std::vector<const engine::gpu_mesh*>& meshes,
                            const engine::mat4& clip_from_world,
                            const engine::lighting& lights, engine::vec3 eye,
                            engine::specular_model model, SDL_GPUSampler* sampler,
                            SDL_GPUTexture* checker, target& t, bool correct_normals,
                            bool sorted)
{
    gpu_scene_output out;

    std::vector<engine::gpu_draw_item> items;
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        engine::gpu_draw_item item;
        item.mesh = meshes[i];
        item.world_from_model = engine::parent_from_local(objects[i].xform);
        item.normal_from_model = correct_normals
            ? engine::normal_matrix(item.world_from_model)
            : engine::linear_of(item.world_from_model);

        const engine::linear_rgb albedo = engine::to_linear(objects[i].mat.tint);
        item.material.albedo = engine::vec3{albedo.r, albedo.g, albedo.b};
        item.material.roughness = objects[i].mat.surface.roughness;   // Lesson 6.4
        item.material.metallic  = objects[i].mat.surface.metallic;
        item.material.f0        = objects[i].mat.surface.f0;
        item.material.textured = (objects[i].textured && checker != nullptr) ? 1.0f : 0.0f;
        item.texture = objects[i].textured ? checker : nullptr;
        item.style = objects[i].closed ? engine::surface_style::solid
                                       : engine::surface_style::two_sided;
        items.push_back(item);
    }

    if (sorted)
    {
        std::stable_sort(items.begin(), items.end(),
                         [](const engine::gpu_draw_item& a, const engine::gpu_draw_item& b) {
                             return static_cast<int>(a.style) < static_cast<int>(b.style);
                         });
    }

    if (!renderer.ensure_depth(gpu, static_cast<Uint32>(t.w), static_cast<Uint32>(t.h)))
    {
        return out;
    }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
    if (cb == nullptr) { return out; }

    SDL_GPUColorTargetInfo cti{};
    cti.texture = t.colour;
    // The SAME background the software path clears to, so a pixel that differs
    // differs because of geometry or shading and never because of the sky.
    cti.clear_color = SDL_FColor{engine::srgb_to_linear_u8(18),
                                 engine::srgb_to_linear_u8(20),
                                 engine::srgb_to_linear_u8(28), 1.0f};
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo dsi = renderer.depth_target_info();
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, &dsi);

    engine::camera_uniforms camera{clip_from_world};
    engine::scene_light_uniforms light{};
    light.to_light = lights.key.to_light();
    light.key = engine::vec3{lights.key.colour.r * lights.key.irradiance,
                             lights.key.colour.g * lights.key.irradiance,
                             lights.key.colour.b * lights.key.irradiance};
    light.ambient = engine::vec3{lights.ambient.r, lights.ambient.g, lights.ambient.b};
    light.eye_world = eye;
    light.spec_model = (model == engine::specular_model::none) ? 0.0f
        : ((model == engine::specular_model::phong) ? 1.0f : 2.0f);

    out.stats = renderer.render(cb, pass, items.data(), static_cast<int>(items.size()),
                                camera, light, sampler);
    SDL_EndGPURenderPass(pass);

    out.pixels = download(t, cb);
    out.ok = !out.pixels.empty();
    return out;
}

struct comparison
{
    int covered_both = 0;
    int covered_cpu_only = 0;
    int covered_gpu_only = 0;
    int background_both = 0;
    long long sum_abs = 0;
    int max_abs = 0;
    int hist[6] = {};    ///< pixels differing by 0, 1, 2, 3-4, 5-16, >16 codes
};

/// Compare a software framebuffer (ARGB8888 packed) against a GPU readback (RGBA8).
comparison compare(const engine::framebuffer& fb, const std::vector<Uint8>& gpu_px,
                   Uint32 background, std::vector<Uint8>* diff_image)
{
    comparison c;
    const Uint8 bg_r = static_cast<Uint8>((background >> 16) & 0xFFu);
    const Uint8 bg_g = static_cast<Uint8>((background >> 8) & 0xFFu);
    const Uint8 bg_b = static_cast<Uint8>(background & 0xFFu);

    if (diff_image != nullptr)
    {
        diff_image->assign(static_cast<std::size_t>(fb.width())
                           * static_cast<std::size_t>(fb.height()) * 4u, 255);
    }

    for (int y = 0; y < fb.height(); ++y)
    {
        for (int x = 0; x < fb.width(); ++x)
        {
            const Uint32 cpu = fb.pixel_at(x, y);
            const Uint8 cr = static_cast<Uint8>((cpu >> 16) & 0xFFu);
            const Uint8 cg = static_cast<Uint8>((cpu >> 8) & 0xFFu);
            const Uint8 cbv = static_cast<Uint8>(cpu & 0xFFu);

            const std::size_t o = (static_cast<std::size_t>(y)
                                   * static_cast<std::size_t>(fb.width())
                                 + static_cast<std::size_t>(x)) * 4u;
            const Uint8 gr = gpu_px[o + 0];
            const Uint8 gg = gpu_px[o + 1];
            const Uint8 gb = gpu_px[o + 2];

            // "Background" is a tolerance rather than an equality, because the
            // hardware's sRGB encode of the clear colour and ours can land one
            // code apart — which is a finding, not a licence to be sloppy.
            auto near_bg = [&](Uint8 r, Uint8 g, Uint8 b) {
                return std::abs(r - bg_r) <= 1 && std::abs(g - bg_g) <= 1
                    && std::abs(b - bg_b) <= 1;
            };
            const bool cpu_bg = near_bg(cr, cg, cbv);
            const bool gpu_bg = near_bg(gr, gg, gb);

            if (cpu_bg && gpu_bg) { ++c.background_both; continue; }
            if (cpu_bg) { ++c.covered_gpu_only; }
            else if (gpu_bg) { ++c.covered_cpu_only; }
            else { ++c.covered_both; }

            const int dr = std::abs(static_cast<int>(cr) - static_cast<int>(gr));
            const int dg = std::abs(static_cast<int>(cg) - static_cast<int>(gg));
            const int db = std::abs(static_cast<int>(cbv) - static_cast<int>(gb));
            const int d = std::max(dr, std::max(dg, db));

            if (!cpu_bg && !gpu_bg)
            {
                c.sum_abs += d;
                c.max_abs = std::max(c.max_abs, d);
                const int bucket = (d == 0) ? 0 : (d == 1) ? 1 : (d == 2) ? 2
                                 : (d <= 4) ? 3 : (d <= 16) ? 4 : 5;
                ++c.hist[bucket];
            }

            if (diff_image != nullptr)
            {
                // A difference image people can read: white where the two agree,
                // and a hotter colour the further apart they are. Coverage
                // disagreements are drawn in a distinct hue, because "one of us
                // drew nothing here" is a different failure from "we disagree
                // about the shade".
                Uint8* p = diff_image->data() + o;
                if (cpu_bg != gpu_bg)
                {
                    p[0] = 40; p[1] = 120; p[2] = 220;   // blue: coverage
                }
                else
                {
                    // A ramp that starts VISIBLE. A one-code difference scaled
                    // linearly to 255 is a pixel nobody can see, and this image
                    // exists to be looked at — so one code is already a clear
                    // pink and the scale saturates by sixteen.
                    const int s = (d == 0) ? 0 : std::min(255, 90 + d * 22);
                    p[0] = 255;
                    p[1] = static_cast<Uint8>(255 - s);
                    p[2] = static_cast<Uint8>(255 - s);
                }
                p[3] = 255;
            }
        }
    }
    return c;
}

void report(const char* label, const comparison& c)
{
    const int covered = c.covered_both + c.covered_cpu_only + c.covered_gpu_only;
    std::printf("  %s\n", label);
    std::printf("    covered by both        %6d px\n", c.covered_both);
    std::printf("    covered by the CPU only %5d px   (%.3f%% of covered)\n",
                c.covered_cpu_only,
                covered > 0 ? 100.0 * c.covered_cpu_only / covered : 0.0);
    std::printf("    covered by the GPU only %5d px   (%.3f%% of covered)\n",
                c.covered_gpu_only,
                covered > 0 ? 100.0 * c.covered_gpu_only / covered : 0.0);
    if (c.covered_both > 0)
    {
        std::printf("    of the pixels both drew: mean |diff| %.4f codes, max %d\n",
                    static_cast<double>(c.sum_abs) / c.covered_both, c.max_abs);
        const char* names[6] = {"exact", "1 code", "2 codes", "3-4", "5-16", ">16"};
        for (int i = 0; i < 6; ++i)
        {
            if (c.hist[i] == 0) { continue; }
            std::printf("      %-8s %6d px  %6.2f%%\n", names[i], c.hist[i],
                        100.0 * c.hist[i] / c.covered_both);
        }
    }
}

} // namespace

int main(int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO)) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }

    std::printf("verify_48 — Module 3's scene, ported and counted\n");
    std::printf("SDL %d.%d.%d\n",
                SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MICRO(SDL_GetVersion()));

    bool debug = false;
    for (int i = 1; i < argc; ++i)
    {
        if (SDL_strcmp(argv[i], "--debug") == 0) { debug = true; }
    }

    section_a();
    section_b();

    engine::gpu_device gpu;
    if (!gpu.create(nullptr, debug).ok())
    {
        std::printf("no GPU device\n");
        SDL_Quit();
        return 1;
    }

    section_c(gpu);

    // ---- The shared setup for D, E, F and G ---------------------------------
    engine::gpu_shader scene_vs, scene_fs;
    if (!scene_vs.load(gpu, "scene.vert", engine::shader_stage::vertex)
        || !scene_fs.load(gpu, "scene.frag", engine::shader_stage::fragment))
    {
        std::printf("scene.vert / scene.frag did not load — run from build/\n");
        gpu.destroy();
        SDL_Quit();
        return 1;
    }

    constexpr SDL_GPUTextureFormat k_scene_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;

    engine::gpu_scene_renderer renderer;
    if (!renderer.create(gpu, scene_vs.handle(), scene_fs.handle(),
                         SDL_GPU_TEXTUREFORMAT_D32_FLOAT, k_scene_format))
    {
        std::printf("the scene pipelines were not created\n");
        gpu.destroy();
        SDL_Quit();
        return 1;
    }

    target scene_target;
    if (!scene_target.create(gpu, k_scene_w, k_scene_h, k_scene_format, 4))
    {
        std::printf("no colour target\n");
        gpu.destroy();
        SDL_Quit();
        return 1;
    }

    // The checker, built once and given to both paths — the other half of what
    // makes the comparison honest (the first half is sharing the geometry).
    engine::texture cpu_checker = engine::make_checker(64, 8, 0xFFE8E2D6u, 0xFF3A4058u);
    engine::image_data checker_image;
    checker_image.width = 64;
    checker_image.height = 64;
    checker_image.source_channels = 4;
    checker_image.pixels.resize(64u * 64u * 4u);
    for (int y = 0; y < 64; ++y)
    {
        for (int x = 0; x < 64; ++x)
        {
            const Uint32 t = cpu_checker.texel(x, y);
            const std::size_t o = (static_cast<std::size_t>(y) * 64u
                                 + static_cast<std::size_t>(x)) * 4u;
            checker_image.pixels[o + 0] = static_cast<Uint8>((t >> 16) & 0xFFu);
            checker_image.pixels[o + 1] = static_cast<Uint8>((t >> 8) & 0xFFu);
            checker_image.pixels[o + 2] = static_cast<Uint8>(t & 0xFFu);
            checker_image.pixels[o + 3] = 255;
        }
    }

    engine::gpu_texture gpu_checker;
    engine::gpu_sampler sampler;
    {
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
        (void)gpu_checker.create_sampled(gpu, cb, checker_image, true, "checker");
        (void)SDL_SubmitGPUCommandBuffer(cb);
        (void)sampler.create(gpu, engine::filter::linear, engine::address_mode::repeat);
    }

    // ---- The camera and the light, fixed -----------------------------------
    const engine::vec3 target_point{0.0f, 0.6f, 0.0f};
    const float azimuth = 0.6f;
    const float elevation = 0.35f;
    const float radius = 7.0f;
    const engine::vec3 eye = target_point
        + engine::vec3{radius * std::cos(elevation) * std::sin(azimuth),
                       radius * std::sin(elevation),
                       radius * std::cos(elevation) * std::cos(azimuth)};

    const engine::mat4 view_from_world = engine::look_at(eye, target_point, {0.0f, 1.0f, 0.0f});
    const engine::mat4 proj = engine::perspective(k_fovy, 16.0f / 9.0f, k_near, k_far);
    const engine::mat4 clip_from_world = proj * view_from_world;
    const engine::viewport vp{0.0f, 0.0f, static_cast<float>(k_scene_w),
                              static_cast<float>(k_scene_h), 0.0f, 1.0f};

    engine::lighting lights;
    lights.ambient = {0.06f, 0.07f, 0.10f};
    {
        constexpr float light_elevation = 0.70f;
        constexpr float light_azimuth = 0.85f;
        const float ce = std::cos(light_elevation);
        const engine::vec3 to_light = engine::normalised(
            engine::vec3{ce * std::sin(light_azimuth), std::sin(light_elevation),
                         ce * std::cos(light_azimuth)});
        lights.key.direction = -to_light;
        lights.key.colour = {1.0f, 0.97f, 0.90f};
        lights.key.irradiance = engine::k_reference_irradiance;   // Lesson 6.2
    }

    constexpr Uint32 k_background = 0xFF12141Cu;   // (18, 20, 28)

    // ---- D. Both rasterizers, per pixel ------------------------------------
    std::printf("\n=== D. The same scene, both rasterizers, per pixel ===\n");

    struct scene_case { const char* name; std::vector<probe_object> objects; const char* slug; };
    std::vector<scene_case> cases;
    cases.push_back({"solids (icosahedron, slab, plinth)", build_solids(0.6f), "solids"});
    cases.push_back({"floor (one quad, textured, 37:1 depth)", build_floor_scene(), "floor"});

    // THE CONTROL, and it is the difference between a measurement and an anecdote.
    // The same quad with the sampler switched off, so whatever separates the two
    // rows is the TEXTURE LOOKUP and cannot be anything else.
    {
        scene_case plain{"floor, same quad, NO texture (the control)", build_floor_scene(),
                         "floor_plain"};
        plain.objects[0].textured = false;
        cases.push_back(std::move(plain));
    }

    for (scene_case& sc : cases)
    {
        // Upload each object's geometry once. THE SAME `mesh_data` the software
        // path draws, which is the whole point.
        std::vector<engine::gpu_mesh> owned(sc.objects.size());
        std::vector<const engine::gpu_mesh*> meshes;
        {
            SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
            for (std::size_t i = 0; i < sc.objects.size(); ++i)
            {
                (void)owned[i].create(gpu, cb, sc.objects[i].geometry.view(),
                                      engine::index_mode::indexed, "probe mesh");
                meshes.push_back(&owned[i]);
            }
            (void)SDL_SubmitGPUCommandBuffer(cb);
        }

        engine::framebuffer fb(k_scene_w, k_scene_h);
        engine::depth_buffer depth(k_scene_w, k_scene_h);
        fb.clear(k_background);
        depth.clear();
        const software_result sw =
            render_software(fb, depth, sc.objects, view_from_world, proj, vp, lights, eye,
                            engine::specular_model::blinn, &cpu_checker, true);

        std::printf("  near plane: %d triangle(s) cut, %d removed entirely\n",
                    sw.clipped_triangles, sw.dropped_triangles);
        std::printf("  generated normal of the first face: (%.2f, %.2f, %.2f)\n",
                    static_cast<double>(sc.objects[0].geometry.normals[0].x),
                    static_cast<double>(sc.objects[0].geometry.normals[0].y),
                    static_cast<double>(sc.objects[0].geometry.normals[0].z));

        const gpu_scene_output g =
            render_gpu(gpu, renderer, sc.objects, meshes, clip_from_world, lights, eye,
                       engine::specular_model::blinn, sampler.handle(),
                       gpu_checker.handle(), scene_target, true, false);
        if (!g.ok) { std::printf("  (GPU render failed)\n"); continue; }

        std::vector<Uint8> diff;
        const comparison c = compare(fb, g.pixels, k_background, &diff);
        report(sc.name, c);

        // ---- WHERE DOES A ONE-CODE DIFFERENCE COME FROM? -------------------
        //
        // Worth chasing rather than shrugging at, because §F has already shown
        // the two evaluations of the shading equation agreeing to one float ULP.
        // If the maths agrees and the bytes do not, the disagreement is in the
        // last step — turning a linear float into an eight-bit sRGB code — and
        // that step is `engine::to_encoded` on one side and the render target's
        // `_SRGB` format on the other.
        {
            int higher[3] = {};    // GPU code above CPU code, per channel
            int lower[3] = {};
            int sample_x = -1;
            int sample_y = -1;
            for (int y = 0; y < k_scene_h; ++y)
            {
                for (int x = 0; x < k_scene_w; ++x)
                {
                    const Uint32 cpu = fb.pixel_at(x, y);
                    if (cpu == k_background) { continue; }
                    const std::size_t o = (static_cast<std::size_t>(y * k_scene_w + x)) * 4u;
                    const int cc[3] = {static_cast<int>((cpu >> 16) & 0xFFu),
                                       static_cast<int>((cpu >> 8) & 0xFFu),
                                       static_cast<int>(cpu & 0xFFu)};
                    const int gc[3] = {g.pixels[o], g.pixels[o + 1], g.pixels[o + 2]};
                    int worst = 0;
                    for (int k = 0; k < 3; ++k)
                    {
                        if (gc[k] > cc[k]) { ++higher[k]; }
                        else if (gc[k] < cc[k]) { ++lower[k]; }
                        worst = std::max(worst, std::abs(gc[k] - cc[k]));
                    }
                    if (sample_x < 0 && worst == 1) { sample_x = x; sample_y = y; }
                }
            }
            std::printf("    GPU code ABOVE the CPU's:  r %5d  g %5d  b %5d px\n",
                        higher[0], higher[1], higher[2]);
            std::printf("    GPU code BELOW the CPU's:  r %5d  g %5d  b %5d px\n",
                        lower[0], lower[1], lower[2]);
            // A FIXED pixel too, well inside every scene's geometry, so the two
            // rows of this table can be compared against each other and against
            // the float-target probe below rather than against whichever pixel
            // happened to be found first.
            {
                const int fx = 160;
                const int fy = 150;
                const Uint32 cpu = fb.pixel_at(fx, fy);
                const std::size_t o = (static_cast<std::size_t>(fy * k_scene_w + fx)) * 4u;
                std::printf("    at the fixed probe (%d,%d): CPU %3u,%3u,%3u"
                            "   GPU %3u,%3u,%3u\n", fx, fy,
                            (cpu >> 16) & 0xFFu, (cpu >> 8) & 0xFFu, cpu & 0xFFu,
                            g.pixels[o], g.pixels[o + 1], g.pixels[o + 2]);
            }

            if (sample_x >= 0)
            {
                const Uint32 cpu = fb.pixel_at(sample_x, sample_y);
                const std::size_t o =
                    (static_cast<std::size_t>(sample_y * k_scene_w + sample_x)) * 4u;
                const engine::linear_rgb lin = engine::to_linear(cpu);
                std::printf("    a one-code pixel, (%3d,%3d): CPU %3u,%3u,%3u"
                            "   GPU %3u,%3u,%3u\n",
                            sample_x, sample_y,
                            (cpu >> 16) & 0xFFu, (cpu >> 8) & 0xFFu, cpu & 0xFFu,
                            g.pixels[o], g.pixels[o + 1], g.pixels[o + 2]);
                std::printf("      the CPU's byte decodes to linear %.6f, %.6f, %.6f\n",
                            static_cast<double>(lin.r), static_cast<double>(lin.g),
                            static_cast<double>(lin.b));
            }
        }

        // The pictures for the figures.
        const std::string base = std::string("scratch/l48_") + sc.slug;
        write_ppm((base + "_gpu.ppm").c_str(), g.pixels.data(), k_scene_w, k_scene_h);
        {
            std::vector<Uint8> cpu_rgba(static_cast<std::size_t>(k_scene_w * k_scene_h) * 4u);
            for (int y = 0; y < k_scene_h; ++y)
            {
                for (int x = 0; x < k_scene_w; ++x)
                {
                    const Uint32 p = fb.pixel_at(x, y);
                    const std::size_t o = (static_cast<std::size_t>(y * k_scene_w + x)) * 4u;
                    cpu_rgba[o + 0] = static_cast<Uint8>((p >> 16) & 0xFFu);
                    cpu_rgba[o + 1] = static_cast<Uint8>((p >> 8) & 0xFFu);
                    cpu_rgba[o + 2] = static_cast<Uint8>(p & 0xFFu);
                    cpu_rgba[o + 3] = 255;
                }
            }
            write_ppm((base + "_cpu.ppm").c_str(), cpu_rgba.data(), k_scene_w, k_scene_h);
        }
        write_ppm((base + "_diff.ppm").c_str(), diff.data(), k_scene_w, k_scene_h);

        // ---- E. What the material cheat cost ------------------------------
        if (sc.objects.size() > 1)
        {
            std::printf("\n=== E. What a GPU cannot carry on a triangle ===\n");
            std::printf("  %d objects -> %d draws, %d pipeline binds, %d texture binds,"
                        " %u triangles\n",
                        g.stats.items, g.stats.draws, g.stats.pipeline_binds,
                        g.stats.texture_binds, g.stats.triangles);
            std::printf("  uniform bytes pushed this frame: %u"
                        "  (%zu per frame + %zu per draw)\n",
                        g.stats.uniform_bytes,
                        sizeof(engine::camera_uniforms) + sizeof(engine::scene_light_uniforms),
                        sizeof(engine::object_uniforms) + sizeof(engine::material_uniforms));
            check(g.stats.draws == static_cast<int>(sc.objects.size()),
                  "one draw per object — the material cannot ride on a triangle");

            // What a mixed scene costs, and what sorting recovers. Alternating
            // styles is the worst case and is exactly what a scene built in
            // authoring order looks like.
            std::vector<probe_object> mixed = sc.objects;
            mixed[1].closed = false;   // pretend the slab is a sheet
            std::vector<engine::gpu_mesh> mixed_owned(mixed.size());
            std::vector<const engine::gpu_mesh*> mixed_meshes;
            {
                SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
                for (std::size_t i = 0; i < mixed.size(); ++i)
                {
                    (void)mixed_owned[i].create(gpu, cb, mixed[i].geometry.view(),
                                                engine::index_mode::indexed, "mixed");
                    mixed_meshes.push_back(&mixed_owned[i]);
                }
                (void)SDL_SubmitGPUCommandBuffer(cb);
            }

            const gpu_scene_output un =
                render_gpu(gpu, renderer, mixed, mixed_meshes, clip_from_world, lights, eye,
                           engine::specular_model::blinn, sampler.handle(),
                           gpu_checker.handle(), scene_target, true, false);
            const gpu_scene_output so =
                render_gpu(gpu, renderer, mixed, mixed_meshes, clip_from_world, lights, eye,
                           engine::specular_model::blinn, sampler.handle(),
                           gpu_checker.handle(), scene_target, true, true);

            std::printf("  a scene with two surface styles, in authoring order:"
                        " %d pipeline binds\n", un.stats.pipeline_binds);
            std::printf("  the same scene, sorted by style:                   "
                        " %d pipeline binds (ideal %d)\n",
                        so.stats.pipeline_binds, so.stats.ideal_pipeline_binds);
            check(so.stats.pipeline_binds <= un.stats.pipeline_binds,
                  "sorting the draw list never costs binds");

            for (engine::gpu_mesh& mm : mixed_owned) { mm.destroy(); }
        }

        for (engine::gpu_mesh& m : owned) { m.destroy(); }
    }

    // ---- The normal matrix, on the GPU, with a picture ---------------------
    //
    // Lesson 3.6's [J], ported — and the port turns up something Lesson 3.6's own
    // scene could not have shown, because two of its three objects are BOXES.
    {
        std::printf("\n=== The naive normal matrix, on the GPU ([J] in the demo) ===\n");

        struct trial { const char* name; std::vector<probe_object> objects; };
        std::vector<trial> trials;
        trials.push_back({"boxes and a uniformly scaled icosahedron", build_solids(0.6f)});

        // A non-uniformly scaled ICOSAHEDRON. Its twenty face normals point in
        // twenty directions, none of them a model axis — which is precisely the
        // condition the boxes fail to meet.
        {
            std::vector<probe_object> squashed = build_solids(0.6f);
            squashed[0].xform.scale = {1.7f, 0.5f, 1.0f};
            trials.push_back({"...with the icosahedron squashed (1.7, 0.5, 1.0)",
                              std::move(squashed)});
        }

        bool first = true;
        for (trial& tr : trials)
        {
            std::vector<engine::gpu_mesh> owned(tr.objects.size());
            std::vector<const engine::gpu_mesh*> meshes;
            SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
            for (std::size_t i = 0; i < tr.objects.size(); ++i)
            {
                (void)owned[i].create(gpu, cb, tr.objects[i].geometry.view(),
                                      engine::index_mode::indexed, "probe mesh");
                meshes.push_back(&owned[i]);
            }
            (void)SDL_SubmitGPUCommandBuffer(cb);

            const gpu_scene_output good =
                render_gpu(gpu, renderer, tr.objects, meshes, clip_from_world, lights, eye,
                           engine::specular_model::blinn, sampler.handle(),
                           gpu_checker.handle(), scene_target, true, false);
            const std::vector<Uint8> good_px = good.pixels;

            const gpu_scene_output bad =
                render_gpu(gpu, renderer, tr.objects, meshes, clip_from_world, lights, eye,
                           engine::specular_model::blinn, sampler.handle(),
                           gpu_checker.handle(), scene_target, false, false);

            int differ = 0;
            int max_d = 0;
            for (std::size_t i = 0; i + 3 < good_px.size(); i += 4)
            {
                const int d = std::max({std::abs(good_px[i] - bad.pixels[i]),
                                        std::abs(good_px[i + 1] - bad.pixels[i + 1]),
                                        std::abs(good_px[i + 2] - bad.pixels[i + 2])});
                if (d > 0) { ++differ; }
                max_d = std::max(max_d, d);
            }
            std::printf("  %-46s %6d px change, by up to %3d codes\n",
                        tr.name, differ, max_d);

            if (first)
            {
                // ZERO, and it is not a broken experiment. A box's model-space
                // normals ARE its own axes, and a diagonal scale sends an axis to
                // a multiple of itself — so the naive matrix and the inverse
                // transpose differ only in the normal's LENGTH, which the
                // fragment's `normalize` then throws away. The bug is invisible on
                // boxes by construction, which is a sharper version of Lesson
                // 3.6's "two thirds of the scene looks perfect".
                check(differ == 0,
                      "on boxes the two matrices are indistinguishable (see the comment)");
                write_ppm("scratch/l48_naive_normals.ppm", bad.pixels.data(),
                          k_scene_w, k_scene_h);
            }
            else
            {
                check(differ > 0,
                      "on a squashed icosahedron the naive matrix is plainly wrong");
                write_ppm("scratch/l48_squashed_good.ppm", good_px.data(),
                          k_scene_w, k_scene_h);
                write_ppm("scratch/l48_squashed_naive.ppm", bad.pixels.data(),
                          k_scene_w, k_scene_h);
            }
            first = false;

            for (engine::gpu_mesh& m : owned) { m.destroy(); }
        }

        std::printf("  A diagonal scale sends each model AXIS to a multiple of itself, so a\n");
        std::printf("  box's normals only change LENGTH and the fragment's normalize undoes\n");
        std::printf("  it. Give the same scene one object whose normals are not axes and the\n");
        std::printf("  same bug is unmissable. Choose your test geometry accordingly.\n");
    }

    // ---- Where the untextured floor's one code actually comes from ---------
    //
    // The obvious suspect is the encode, and the block below rules it out. So
    // before that: read the GPU's answer as a FLOAT, before any encode happens at
    // all, and compare it with what `engine::shade()` computes for the same
    // fragment. That is the only way to tell a disagreement about the maths from a
    // disagreement about the last byte.
    {
        std::printf("\n=== The floor's one code: before the encode ===\n");

        const SDL_GPUTextureFormat fmt = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
        if (!SDL_GPUTextureSupportsFormat(gpu.handle(), fmt, SDL_GPU_TEXTURETYPE_2D,
                                          SDL_GPU_TEXTUREUSAGE_COLOR_TARGET))
        {
            std::printf("  (no float colour target — skipped)\n");
        }
        else
        {
            target ft;
            engine::gpu_scene_renderer fr;
            if (ft.create(gpu, k_scene_w, k_scene_h, fmt, 16)
                && fr.create(gpu, scene_vs.handle(), scene_fs.handle(),
                             SDL_GPU_TEXTUREFORMAT_D32_FLOAT, fmt))
            {
                std::vector<probe_object> objects = build_floor_scene();
                objects[0].textured = false;

                std::vector<engine::gpu_mesh> owned(1);
                std::vector<const engine::gpu_mesh*> meshes;
                SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
                (void)owned[0].create(gpu, cb, objects[0].geometry.view(),
                                      engine::index_mode::indexed, "floor");
                meshes.push_back(&owned[0]);
                (void)SDL_SubmitGPUCommandBuffer(cb);

                const gpu_scene_output fg =
                    render_gpu(gpu, fr, objects, meshes, clip_from_world, lights, eye,
                               engine::specular_model::blinn, sampler.handle(),
                               gpu_checker.handle(), ft, true, false);

                if (fg.ok)
                {
                    // A pixel well inside the quad, away from every edge.
                    const int px_x = 160;
                    const int px_y = 150;
                    float got[4];
                    std::memcpy(got, fg.pixels.data()
                                + (static_cast<std::size_t>(px_y * k_scene_w + px_x) * 16u),
                                sizeof(got));

                    // The same fragment, computed by `engine::shade()`. The floor's
                    // generated normal points DOWN — `with_normals` takes the
                    // winding at face value and this quad is wound for a viewer
                    // underneath it — so the cosine term is zero and what is left is
                    // the ambient. That makes this the cleanest possible comparison:
                    // one multiply per channel.
                    const engine::linear_rgb albedo = engine::to_linear(objects[0].mat.tint);
                    const engine::vec3 n = objects[0].geometry.normals[0];
                    const engine::linear_rgb want =
                        engine::shade(albedo, n, engine::vec3{0.0f, 1.0f, 0.0f}, lights,
                                      objects[0].mat.surface, engine::specular_model::blinn);

                    std::printf("  the floor's normal, as generated: (%.3f, %.3f, %.3f)\n",
                                static_cast<double>(n.x), static_cast<double>(n.y),
                                static_cast<double>(n.z));
                    std::printf("  CPU shade()  = %.8f, %.8f, %.8f\n",
                                static_cast<double>(want.r), static_cast<double>(want.g),
                                static_cast<double>(want.b));
                    std::printf("  GPU fragment = %.8f, %.8f, %.8f\n",
                                static_cast<double>(got[0]), static_cast<double>(got[1]),
                                static_cast<double>(got[2]));
                    std::printf("  our encode of each: %3u, %3u, %3u   and of the GPU's:"
                                " %3u, %3u, %3u\n",
                                (engine::to_encoded(want) >> 16) & 0xFFu,
                                (engine::to_encoded(want) >> 8) & 0xFFu,
                                engine::to_encoded(want) & 0xFFu,
                                (engine::to_encoded({got[0], got[1], got[2]}) >> 16) & 0xFFu,
                                (engine::to_encoded({got[0], got[1], got[2]}) >> 8) & 0xFFu,
                                engine::to_encoded({got[0], got[1], got[2]}) & 0xFFu);

                    const double db = std::fabs(static_cast<double>(got[2] - want.b));
                    std::printf("  |blue difference| = %.3e, which is %.2f%% of the value\n",
                                db, want.b > 0.0f ? 100.0 * db / want.b : 0.0);
                }

                for (engine::gpu_mesh& m : owned) { m.destroy(); }
            }
            fr.destroy();
            ft.destroy();
        }
    }

    // ---- The last step: two implementations of the sRGB encode -------------
    //
    // §D turns up a difference that §F rules out: the two evaluations of the
    // shading equation agree to one float ULP, and yet on a flat, uniformly lit
    // quad every one of 39,202 pixels comes back one code apart in blue. If the
    // maths agrees and the bytes do not, the disagreement is in the LAST step —
    // turning a linear float into an eight-bit sRGB code — which is
    // `engine::to_encoded` on our side and the render target's `_SRGB` format on
    // the hardware's.
    //
    // So measure it. Draw a surface of known linear colour into the same _SRGB
    // target the scene uses, read the byte back, and compare with what our
    // encoder would have written. No geometry, no lighting, no interpolation:
    // key = 0 and ambient = 1 make the fragment's output exactly the albedo.
    {
        std::printf("\n=== The sRGB encode, ours against the hardware's ===\n");

        engine::mesh_data cover;
        cover.vertices = {{-1.0f, -1.0f, 0.5f}, {3.0f, -1.0f, 0.5f}, {-1.0f, 3.0f, 0.5f}};
        cover.normals = {{0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}};
        cover.uvs = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
        cover.indices = {0, 1, 2};

        engine::gpu_mesh cover_gpu;
        SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(gpu.handle());
        const bool ok = cover_gpu.create(gpu, up, cover.view(), engine::index_mode::indexed,
                                         "encode cover");
        (void)SDL_SubmitGPUCommandBuffer(up);

        // Values chosen to straddle the curve: the linear segment below 0.0031308,
        // the knee, and a spread across the rest. The floor's blue, 0.00451, is in
        // the list on purpose.
        const float probes[] = {0.0f, 0.001f, 0.0031308f, 0.0045148f, 0.006f, 0.01f,
                                0.02f, 0.045148f, 0.1f, 0.2f, 0.35f, 0.5f, 0.75f, 1.0f,
                                // A fine sweep across the 14/15 boundary, which is
                                // where the untextured floor lands and where the two
                                // renderers were seen to part company. The
                                // mathematically correct boundary is 0.0045800.
                                0.0044000f, 0.0045000f, 0.0045148f, 0.0045186f,
                                0.0045800f, 0.0046000f, 0.0047000f, 0.0050000f};

        int disagreements = 0;
        int worst = 0;
        std::printf("  %-11s  %-10s  %-8s  %-8s\n", "linear", "ours*255", "ours", "hardware");
        for (float v : probes)
        {
            if (!ok) { break; }

            engine::gpu_draw_item item;
            item.mesh = &cover_gpu;
            item.material.albedo = engine::vec3{v, v, v};
            item.material.roughness = 1.0f;   // Lesson 6.4: as matte as the
            item.material.metallic  = 0.0f;   // new parameterisation can be
            item.material.f0        = 0.0f;
            item.material.textured = 0.0f;
            item.style = engine::surface_style::two_sided;

            SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
            SDL_GPUColorTargetInfo cti{};
            cti.texture = scene_target.colour;
            cti.load_op = SDL_GPU_LOADOP_CLEAR;
            cti.store_op = SDL_GPU_STOREOP_STORE;

            // WITH THE DEPTH ATTACHMENT, because the pipelines were created with
            // one and a pass whose attachments disagree with the bound pipeline is
            // undefined. Omitting it here was this harness's own bug for one run,
            // and the symptom was a table that looked entirely reasonable.
            (void)renderer.ensure_depth(gpu, static_cast<Uint32>(scene_target.w),
                                        static_cast<Uint32>(scene_target.h));
            SDL_GPUDepthStencilTargetInfo dsi = renderer.depth_target_info();
            SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &cti, 1, &dsi);

            engine::camera_uniforms cam{engine::mat4::identity()};
            engine::scene_light_uniforms li{};
            li.to_light = engine::vec3{0.0f, 0.0f, 1.0f};
            li.key = engine::vec3{0.0f, 0.0f, 0.0f};      // no cosine term at all
            li.ambient = engine::vec3{1.0f, 1.0f, 1.0f};  // so the output IS the albedo
            li.eye_world = engine::vec3{0.0f, 0.0f, 4.0f};
            li.spec_model = 0.0f;

            (void)renderer.render(cb, pass, &item, 1, cam, li, sampler.handle());
            SDL_EndGPURenderPass(pass);

            const std::vector<Uint8> px = download(scene_target, cb);
            if (px.empty()) { continue; }

            const Uint32 ours = engine::to_encoded(engine::linear_rgb{v, v, v});
            const int our_code = static_cast<int>((ours >> 16) & 0xFFu);
            const int hw_code = px[0];
            const float exact = engine::linear_to_srgb(v) * 255.0f;

            std::printf("  %-11.7f  %-10.3f  %-8d  %-8d%s\n", static_cast<double>(v),
                        static_cast<double>(exact), our_code, hw_code,
                        (our_code == hw_code) ? "" : "   <- one apart");
            if (our_code != hw_code) { ++disagreements; }
            worst = std::max(worst, std::abs(our_code - hw_code));
        }

        std::printf("  %d of %zu probes disagree, by at most %d code.\n",
                    disagreements, SDL_arraysize(probes), worst);
        std::printf("\n  AND THERE IT IS. Everything above 0.006 agrees exactly; the\n");
        std::printf("  disagreements are all in the DARKS, where the sRGB curve is steepest\n");
        std::printf("  — its slope near zero is 12.92, so a linear value moves a code more\n");
        std::printf("  than twelve times faster there than it does near white. Our `powf`\n");
        std::printf("  puts the 14/15 boundary at linear 0.004580; this hardware's converter\n");
        std::printf("  puts it somewhere between 0.0045148 and 0.0045186, and then holds 15\n");
        std::printf("  through 0.0050 where the exact answer is 16.\n");
        std::printf("\n  Neither is wrong, and that is the point. The sRGB transfer function\n");
        std::printf("  is specified as a CURVE, and both a `powf` and a fixed-function\n");
        std::printf("  converter in a ROP are approximations of one. So a per-pixel\n");
        std::printf("  comparison between a software rasterizer and a GPU has a FLOOR of one\n");
        std::printf("  code, the floor is worst in the darks, and a claim of bit-identity\n");
        std::printf("  across this boundary would be a claim about the hardware rather than\n");
        std::printf("  about the maths.\n");
        std::printf("\n  This also explains §D's untextured floor exactly: one flat surface,\n");
        std::printf("  one colour, blue = 0.0045186 — a value that lands inside the gap. All\n");
        std::printf("  39,202 of its pixels then differ, in one channel, by one code, and\n");
        std::printf("  \"100%% of pixels differ\" turns out to mean nothing at all.\n");
        check(worst <= 1, "the two encoders never differ by more than one code");

        cover_gpu.destroy();
    }

    // ---- F. The shading equation, both sides -------------------------------
    std::printf("\n=== F. engine::shade() against scene.frag.hlsl ===\n");
    {
        const SDL_GPUTextureFormat fmt = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
        if (!SDL_GPUTextureSupportsFormat(gpu.handle(), fmt, SDL_GPU_TEXTURETYPE_2D,
                                          SDL_GPU_TEXTUREUSAGE_COLOR_TARGET))
        {
            std::printf("  (no float colour target on this device — skipped)\n");
        }
        else
        {
            target ft;
            if (ft.create(gpu, k_probe_w, k_probe_h, fmt, 16))
            {
                // A pipeline for the SHIPPING shaders, drawing into a float target
                // with no depth. Testing the real fragment shader rather than a
                // copy of it is the only version of this test worth running.
                engine::gpu_scene_renderer probe;
                if (probe.create(gpu, scene_vs.handle(), scene_fs.handle(),
                                 SDL_GPU_TEXTUREFORMAT_INVALID, fmt))
                {
                    // One triangle that covers the target with w = 1 everywhere,
                    // and identity matrices — so the interpolated `world` at a
                    // pixel is exactly that pixel's NDC position, computable in
                    // closed form, and the interpolated normal is exactly the one
                    // all three corners carry.
                    const engine::vec3 n =
                        engine::normalised(engine::vec3{0.35f, 0.86f, 0.37f});

                    engine::mesh_data cover;
                    cover.vertices = {{-1.0f, -1.0f, 0.5f}, {3.0f, -1.0f, 0.5f},
                                      {-1.0f, 3.0f, 0.5f}};
                    cover.normals = {n, n, n};
                    cover.uvs = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
                    cover.indices = {0, 1, 2};

                    engine::gpu_mesh cover_gpu;
                    SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(gpu.handle());
                    const bool mesh_ok = cover_gpu.create(gpu, up, cover.view(),
                                                          engine::index_mode::indexed,
                                                          "cover");
                    (void)SDL_SubmitGPUCommandBuffer(up);

                    const engine::vec3 probe_eye{0.0f, 0.0f, 4.0f};
                    // Lesson 6.4: shininess 32 -> roughness 0.49, and the 0.85
                    // specular colour is gone — it was never a material, it was a
                    // 17x normalisation error wearing a parameter's clothes.
                    const engine::microsurface surface{.roughness = 0.49f};
                    const engine::linear_rgb albedo{0.80f, 0.55f, 0.18f};

                    engine::lighting probe_lights;
                    probe_lights.ambient = {0.06f, 0.07f, 0.10f};
                    probe_lights.key.direction =
                        -engine::normalised(engine::vec3{0.42f, 0.72f, 0.55f});
                    probe_lights.key.colour = {1.0f, 0.97f, 0.90f};
                    probe_lights.key.irradiance = engine::k_reference_irradiance;   // Lesson 6.2

                    struct model_row { engine::specular_model m; const char* name; float code; };
                    const model_row models[] = {
                        {engine::specular_model::none,  "none ", 0.0f},
                        {engine::specular_model::phong, "Phong", 1.0f},
                        {engine::specular_model::blinn, "Blinn", 2.0f},
                        // LESSON 6.4, AND THIS ROW IS THE POINT OF THE SECTION.
                        // 6.4 rewrote `shade()` and `scene.frag.hlsl` in the same
                        // commit — the first time in the course the two
                        // implementations had to move together rather than one
                        // following the other. A shader that drifts from the CPU
                        // does not fail loudly; it renders something plausible.
                        // This row is what makes the agreement a measurement.
                        {engine::specular_model::cook_torrance, "Cook ", 3.0f},
                    };

                    for (const model_row& mr : models)
                    {
                        if (!mesh_ok) { break; }

                        engine::gpu_draw_item item;
                        item.mesh = &cover_gpu;
                        item.world_from_model = engine::mat4::identity();
                        item.normal_from_model = engine::mat3::identity();
                        item.material.albedo = engine::vec3{albedo.r, albedo.g, albedo.b};
                        item.material.roughness = surface.roughness;
                        item.material.metallic  = surface.metallic;
                        item.material.f0        = surface.f0;
                        item.material.textured = 0.0f;
                        item.style = engine::surface_style::two_sided;

                        SDL_GPUCommandBuffer* cb2 =
                            SDL_AcquireGPUCommandBuffer(gpu.handle());
                        SDL_GPUColorTargetInfo cti{};
                        cti.texture = ft.colour;
                        cti.load_op = SDL_GPU_LOADOP_CLEAR;
                        cti.store_op = SDL_GPU_STOREOP_STORE;
                        SDL_GPURenderPass* pass =
                            SDL_BeginGPURenderPass(cb2, &cti, 1, nullptr);

                        engine::camera_uniforms cam{engine::mat4::identity()};
                        engine::scene_light_uniforms li{};
                        li.to_light = probe_lights.key.to_light();
                        // LESSON 6.2 FOUND A BUG HERE, and it is 6.1's lesson
                        // repeating: a harness that constructs its own
                        // environment tests the environment it constructed.
                        // This line filled `key` from the colour ALONE, which
                        // was silently correct for as long as the light's scalar
                        // was 1.0 — the value nobody had a reason to change. The
                        // moment that scalar became an irradiance of pi, the two
                        // sides disagreed by a factor of 3.14 and §F said so:
                        // worst |CPU - GPU| went from 1.2e-7 to 5.3e-1. The
                        // shipped renderer never had the bug (gpu_scene.cpp has
                        // always multiplied), so this is a defect in the
                        // instrument, found by the instrument.
                        li.key = engine::vec3{probe_lights.key.colour.r * probe_lights.key.irradiance,
                                              probe_lights.key.colour.g * probe_lights.key.irradiance,
                                              probe_lights.key.colour.b * probe_lights.key.irradiance};
                        li.ambient = engine::vec3{probe_lights.ambient.r,
                                                  probe_lights.ambient.g,
                                                  probe_lights.ambient.b};
                        li.eye_world = probe_eye;
                        li.spec_model = mr.code;

                        (void)probe.render(cb2, pass, &item, 1, cam, li, sampler.handle());
                        SDL_EndGPURenderPass(pass);

                        const std::vector<Uint8> px = download(ft, cb2);
                        if (px.empty()) { continue; }

                        double worst = 0.0;
                        double sum = 0.0;
                        int count = 0;
                        for (int y = 0; y < k_probe_h; ++y)
                        {
                            for (int x = 0; x < k_probe_w; ++x)
                            {
                                const float ndc_x =
                                    2.0f * (static_cast<float>(x) + 0.5f)
                                        / static_cast<float>(k_probe_w) - 1.0f;
                                const float ndc_y =
                                    1.0f - 2.0f * (static_cast<float>(y) + 0.5f)
                                        / static_cast<float>(k_probe_h);
                                const engine::vec3 world{ndc_x, ndc_y, 0.5f};

                                const engine::linear_rgb want =
                                    engine::shade(albedo, n, probe_eye - world,
                                                  probe_lights, surface, mr.m);

                                float got[4];
                                std::memcpy(got, px.data()
                                            + (static_cast<std::size_t>(y * k_probe_w + x)
                                               * 16u), sizeof(got));

                                const double d = std::max({std::fabs(got[0] - want.r),
                                                           std::fabs(got[1] - want.g),
                                                           std::fabs(got[2] - want.b)});
                                worst = std::max(worst, d);
                                sum += d;
                                ++count;
                            }
                        }
                        std::printf("  %s  4096 fragments: mean |CPU - GPU| = %.3e,"
                                    " worst = %.3e\n",
                                    mr.name, sum / count, worst);
                        check(worst < 2.0e-3,
                              "the two evaluations of the shading equation agree");
                    }
                    cover_gpu.destroy();
                }
                probe.destroy();
                ft.destroy();
            }
        }
    }

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");

    gpu_checker.destroy();
    sampler.destroy();
    scene_target.destroy();
    renderer.destroy();
    scene_vs.destroy();
    scene_fs.destroy();
    gpu.destroy();
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
