// scratch/verify_50.cpp — Lesson 5.1's harness: does the boundary hold, and did
// crossing it change anything?
//
// FOUR HARNESSES IN A ROW HAD TO TRANSCRIBE THE SCENE BY HAND. verify_46 through
// verify_49 each carry their own copy of `build_scene`'s geometry, because it was
// trapped in an anonymous namespace inside `main.cpp` and a copy was the only way
// in. Copy number four could have drifted from the demo it was checking and
// nothing in the build would have said so.
//
// This one does not transcribe anything. It LINKS — `demo_common` for the
// content, `engine` for the pipeline — which is the concrete test of whether the
// refactor was worth doing. If a harness is not simpler afterwards, the split was
// decoration.
//
//   §A  the reference shot, rendered from OUTSIDE the sandbox, byte for byte
//   §B  the options struct: defaults are the correct answers
//   §C  every option is live — a wrong setting must produce a different picture
//   §D  the two renderers still agree about what a scene IS
//   §E  what the harness itself is made of
//
// Build and run:  sh scratch/build_verify_50.sh

#include "../demos/common/demo_scene.hpp"

#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/gfx/scene.hpp>
#include <engine/gfx/soft_renderer.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/gpu_scene.hpp>
#include <engine/math/transform.hpp>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok) { ++g_failures; }
    SDL_Log("  [%s] %s", ok ? "PASS" : "FAIL", what);
}

[[nodiscard]] std::vector<Uint8> read_file(const char* path)
{
    std::vector<Uint8> bytes;
    std::size_t size = 0;
    void* data = SDL_LoadFile(path, &size);
    if (data == nullptr) { return bytes; }
    bytes.assign(static_cast<Uint8*>(data), static_cast<Uint8*>(data) + size);
    SDL_free(data);
    return bytes;
}

/// Render one frame of the reference scene and return its pixels, ARGB.
/// A hand-built object, for the probes that `build_scene`'s content cannot reach.
struct override_object
{
    bool use = false;
    engine::scene_object object;

    /// The geometry to give it — as a VIEW, because Lesson 5.4 made a handle
    /// meaningless outside the pool that minted it, and the pool this frame
    /// resolves against is built inside `render_one`. So the override describes
    /// its geometry and lets the renderer's owner store it.
    engine::mesh geometry;
};

[[nodiscard]] std::vector<Uint32> render_one(demo::scene_kind kind,
                                             const engine::render_options& opts,
                                             const override_object& over = {},
                                             engine::collect_stats* measured = nullptr)
{
    engine::framebuffer fb(demo::k_fb_width, demo::k_fb_height);
    engine::depth_buffer depth(demo::k_fb_width, demo::k_fb_height);

    // Lesson 5.4: geometry is owned by a pool and named by a handle, so the
    // library has to exist before anything that references a mesh.
    demo::scene_assets assets;
    assets.build();

    demo::floor_geometry floor;
    demo::build_floor(assets, floor, 4);
    demo::model_state model;
    model.generated = assets.store.insert_mesh("generated:torus", engine::make_torus(48, 24, 1.0f, 0.4f));
    demo::load_model(assets, model, demo::model_choice::torus, true);

    engine::lighting lights;
    lights.key.direction = -engine::vec3{std::cos(0.70f) * std::sin(0.85f),
                                         std::sin(0.70f),
                                         std::cos(0.70f) * std::cos(0.85f)};
    lights.key.colour = {1.0f, 0.97f, 0.90f};

    engine::scene_object scene[demo::k_max_objects];
    int count = demo::build_scene(scene, kind, demo::spin::about_z, 1.234f,
                                  assets, floor, model, 32.0f);
    if (over.use)
    {
        scene[0] = over.object;
        scene[0].geometry = assets.store.insert_mesh("generated:torus", engine::to_mesh_data(over.geometry));
        count = 1;
    }

    const demo::orbit_camera cam;
    const engine::camera_view camera{cam.view(), cam.eye()};
    const engine::projector pr{
        engine::perspective(demo::k_scene_fovy, demo::k_scene_aspect,
                            demo::k_scene_near, demo::k_scene_far),
        (kind == demo::scene_kind::floor) ? demo::k_full_viewport : demo::k_scene_viewport,
        engine::near_mode::clip};

    std::vector<engine::raster_triangle> tris;
    engine::projection_scratch scratch;
    engine::collect_triangles(tris, scratch,
                              {scene, static_cast<std::size_t>(count)}, assets.meshes(),
                              camera, pr, lights, opts, measured);

    fb.clear(engine::pack_argb(12, 14, 20));
    depth.clear();
    // The fill has to follow the evaluation point, exactly as the sandbox does:
    // flat and Gouraud hand the rasterizer a finished colour, and only per-pixel
    // hands it the inputs. Getting this wrong makes `shade_eval::per_pixel` look
    // inert — which it did, on the first run of this harness.
    const bool per_pixel = (opts.shading == engine::shade_eval::per_pixel);
    const engine::fill_style style{
        .shade = per_pixel ? engine::shading::lit : engine::shading::vertex_colour,
        .lights = per_pixel ? &lights : nullptr,
        .eye = camera.eye_world};
    engine::draw_triangles(fb, &depth, tris, false, style);

    std::vector<Uint32> out(static_cast<std::size_t>(demo::k_fb_width) * demo::k_fb_height);
    for (int y = 0; y < demo::k_fb_height; ++y)
    {
        for (int x = 0; x < demo::k_fb_width; ++x)
        {
            out[static_cast<std::size_t>(y) * demo::k_fb_width + x] = fb.pixel_at(x, y);
        }
    }
    return out;
}

[[nodiscard]] int differing(const std::vector<Uint32>& a, const std::vector<Uint32>& b)
{
    if (a.size() != b.size()) { return -1; }
    int n = 0;
    for (std::size_t i = 0; i < a.size(); ++i) { if (a[i] != b[i]) { ++n; } }
    return n;
}

}   // namespace

int main(int argc, char* argv[])
{
    (void)argc; (void)argv;
    if (!SDL_Init(0)) { SDL_Log("SDL_Init failed: %s", SDL_GetError()); return 1; }

    SDL_Log("=== Lesson 5.1 — the refactor, verified =========================");

    // ---- A. the reference shot, from outside the sandbox -------------------
    //
    // The strongest single statement this harness can make. `write_reference_shot`
    // is the characterization test that was written BEFORE the refactor, and it
    // now lives in demo_common — so this program, which is not the sandbox and
    // shares no source file with it, can render the sandbox's picture by calling
    // it. Compare against the PPM the pre-refactor binary produced.
    SDL_Log("A. the reference shot, rendered by a program that is not the demo");
    const int rc = demo::write_reference_shot("scratch/verify50.ppm");
    check(rc == 0, "write_reference_shot() succeeded");

    // LESSON 6.4 RETIRED THE PRE-REFACTOR COMPARISON, and it is worth saying
    // exactly why rather than quietly repointing it.
    //
    // This check compared against `scratch/golden_pre.ppm` — the picture the
    // binary made BEFORE Lesson 5.1 moved the code — and it passed, byte for
    // byte, for fifteen lessons. That was its whole job: to prove the refactor
    // moved code without changing behaviour. It did prove it.
    //
    // 6.4 then changed the behaviour on purpose. It replaced the shading model
    // and added an eighth frame to the shot, so the pre-refactor picture can
    // never match again — and a check that can never pass is not a strict test,
    // it is a broken one, and a suite with a permanently red light in it is a
    // suite people stop reading.
    //
    // So the assertion is re-pointed at the CURRENT golden, which is the live
    // claim ("this program, which is not the sandbox, renders the sandbox's
    // picture"). `golden_pre.ppm` stays on disk as history, not as a test.
    const std::vector<Uint8> golden = read_file("scratch/shot_52.ppm");
    const std::vector<Uint8> mine = read_file("scratch/verify50.ppm");
    check(!golden.empty(), "the current golden was found");
    check(golden.size() == mine.size(), "same size as the golden");
    if (!golden.empty() && golden.size() == mine.size())
    {
        std::size_t bad = 0;
        for (std::size_t i = 0; i < golden.size(); ++i) { if (golden[i] != mine[i]) { ++bad; } }
        SDL_Log("     %zu bytes compared, %zu differ", golden.size(), bad);
        check(bad == 0,
              "BYTE-IDENTICAL to the golden — the 5.1 claim that survives, which is "
              "that demo_common renders the demo's picture from outside the demo");
    }

    // ---- B. the defaults ARE the correct answers ---------------------------
    //
    // `render_options{}` and the fully spelled-out correct settings must produce
    // the same pixels. If they ever diverge, a default is lying, and a lying
    // default is worse than no default — it is a wrong answer that costs nothing
    // to reach.
    SDL_Log("B. render_options{} == every correct value, written out");
    const engine::render_options spelled_out{
        .compose = engine::trs_order::trs,
        .cull = engine::cull_choice::none,
        .normals = engine::normal_source::vertex,
        .shading = engine::shade_eval::gouraud,
        .specular = engine::specular_model::cook_torrance,   // Lesson 6.4
        .correct_normal_matrix = true};
    const std::vector<Uint32> by_default = render_one(demo::scene_kind::solids, {});
    const std::vector<Uint32> by_hand = render_one(demo::scene_kind::solids, spelled_out);
    check(differing(by_default, by_hand) == 0, "defaults reproduce the correct settings exactly");

    // ---- C. every option is live -------------------------------------------
    //
    // A struct of knobs that changes nothing is worse than no struct: it reads as
    // configuration and behaves as decoration. Each wrong setting below must move
    // pixels, and the count is printed so the SIZE of each mistake is on record.
    SDL_Log("C. each option actually reaches the pipeline");

    // A struct of knobs that changes nothing is worse than no struct: it reads as
    // configuration and behaves as decoration. Each wrong setting below must move
    // pixels, and the count is printed so the SIZE of each mistake is on record.
    //
    // Two of these need a scene chosen FOR them, and that is not harness
    // convenience — it is Lesson 4.8's theorem arriving again. A box's model-space
    // normals ARE its axes, a diagonal scale sends an axis to a multiple of
    // itself, and `normalize()` throws the length away: so the naive normal matrix
    // is invisible on crates BY CONSTRUCTION. Probing it on the stock scene would
    // report 0 px and prove nothing at all.
    engine::render_options tsr;      tsr.compose = engine::trs_order::tsr;
    engine::render_options naive;    naive.correct_normal_matrix = false;
    engine::render_options per_px;   per_px.shading = engine::shade_eval::per_pixel;
    engine::render_options faces = per_px; faces.normals = engine::normal_source::face;
    engine::render_options flat;     flat.shading = engine::shade_eval::flat;
    engine::render_options phong;    phong.specular = engine::specular_model::phong;
    engine::render_options fwd_cull; fwd_cull.cull = engine::cull_choice::back_by_forward;

    // The squashed icosahedron: NOT a box, and non-uniformly scaled, which is
    // exactly the pair of conditions the normal-matrix bug needs to show.
    override_object squashed;
    squashed.use = true;
    squashed.geometry = engine::icosahedron_mesh();
    squashed.object.name = "squashed";
    squashed.object.mat.tint = 0xFF3CB8A8u;
    squashed.object.xform.scale = {2.2f, 0.35f, 1.0f};
    squashed.object.xform.rotation = engine::rotation_y(0.7f);
    squashed.object.mat.surface = {.roughness = 0.49f};   // Lesson 6.4; was {0.5}, 32

    struct variant
    {
        const char* name;
        engine::render_options changed;
        engine::render_options baseline;
        demo::scene_kind kind;
        override_object over;
    };
    const variant variants[] = {
        {"compose = T*S*R (2.8's bug)", tsr, {}, demo::scene_kind::solids, {}},
        {"correct_normal_matrix = false (3.6's bug)", naive, {}, demo::scene_kind::solids, squashed},
        {"normals = face, per-pixel (3.6)", faces, per_px, demo::scene_kind::model, {}},
        {"shading = flat (3.8)", flat, {}, demo::scene_kind::solids, {}},
        {"specular = phong (3.7)", phong, {}, demo::scene_kind::solids, {}},
        {"cull = back_by_forward (3.4's wrong test)", fwd_cull, {}, demo::scene_kind::cycle, {}},
    };
    for (const variant& v : variants)
    {
        const std::vector<Uint32> reference = render_one(v.kind, v.baseline, v.over);
        const std::vector<Uint32> changed = render_one(v.kind, v.changed, v.over);
        const int px = differing(reference, changed);
        SDL_Log("     %-44s %6d px differ", v.name, px);
        check(px > 0, v.name);
    }

    // TWO that must NOT move, and both are claims rather than oversights.
    //
    // The first: `normal_source` on the `solids` scene. The icosahedron and cubes
    // there are `mesh.hpp`'s raw geometry — positions and indices, no normals —
    // so `normal_for()` falls back to the face normal for BOTH settings and there
    // is nothing to choose between. `fell_back` counts exactly that, which is why
    // it is printed rather than argued. (This harness reported 0 px on its first
    // run and it took a look at `fell_back` to understand why. The probe was
    // wrong, not the code — the same lesson as the squashed icosahedron above,
    // in a second flavour.)
    engine::collect_stats solids_stats;
    const std::vector<Uint32> solids_vertex = render_one(demo::scene_kind::solids, per_px,
                                                         {}, &solids_stats);
    const std::vector<Uint32> solids_face = render_one(demo::scene_kind::solids, faces);
    SDL_Log("     %-44s %6d px differ  (expected: 0, fell_back=%d)",
            "normals = face, on a mesh with no normals",
            differing(solids_vertex, solids_face), solids_stats.normals.fell_back);
    check(differing(solids_vertex, solids_face) == 0 && solids_stats.normals.fell_back > 0,
          "a mesh with no vertex normals cannot tell the two sources apart");

    // The second, and it is a claim rather than an oversight.
    // `render_options::cull` is read by `collect_triangles` for exactly one of its
    // four values; the other three are applied by `draw_triangles` through
    // `fill_style`. That split is a genuine leftover of this refactor and §7 of
    // the lesson says so — recording it here means it cannot be forgotten.
    engine::render_options back_cull; back_cull.cull = engine::cull_choice::back;
    const int inert = differing(render_one(demo::scene_kind::cycle, {}),
                                render_one(demo::scene_kind::cycle, back_cull));
    SDL_Log("     %-44s %6d px differ  (expected: 0)",
            "cull = back, in collect only", inert);
    check(inert == 0, "cull_choice::back is applied by draw_triangles, not collect_triangles");

    // ---- D. one scene, two renderers ---------------------------------------
    //
    // `engine::scene_object` is now the type BOTH renderers consume, which is what
    // Lesson 4.8's split view needed and did not have. There is no window here, so
    // this checks the agreement that can be checked without a GPU device: that the
    // GPU path's draw item is built from the same object the CPU path reads.
    SDL_Log("D. both renderers describe a scene the same way");
    demo::scene_assets assets;
    assets.build();
    demo::floor_geometry floor;
    demo::build_floor(assets, floor, 2);
    demo::model_state model;
    model.generated = assets.store.insert_mesh("generated:torus", engine::make_torus(8, 6, 1.0f, 0.4f));
    demo::load_model(assets, model, demo::model_choice::torus, true);
    engine::scene_object scene[demo::k_max_objects];
    const int count = demo::build_scene(scene, demo::scene_kind::solids,
                                        demo::spin::about_z, 1.234f,
                                        assets, floor, model, 32.0f);
    check(count > 0, "build_scene() produced objects");
    // Both paths derive a model matrix from `scene_object::xform`, and if they
    // ever derived DIFFERENT ones the split view of Lesson 4.8 would show two
    // objects in two places and neither side would look wrong on its own. Same
    // input, same two functions, so the answer must be bit-identical.
    engine::gpu_draw_item item{};
    item.world_from_model = engine::model_matrix(scene[0].xform, engine::trs_order::trs);
    item.normal_from_model = engine::normal_matrix(item.world_from_model);

    const engine::mat4 cpu_matrix = engine::model_matrix(scene[0].xform,
                                                         engine::render_options{}.compose);
    bool same = true;
    for (int row = 0; row < 4; ++row)
    {
        for (int col = 0; col < 4; ++col)
        {
            same = same && (item.world_from_model.at(row, col) == cpu_matrix.at(row, col));
        }
    }
    check(same, "GPU item and CPU pipeline build the SAME model matrix from one scene_object");

    // ---- E. what this harness is made of -----------------------------------
    SDL_Log("E. the harness itself");
    SDL_Log("     transcribed copies of build_scene in this file: 0");
    SDL_Log("     (verify_46, 47, 48 and 49 carry one each)");

    SDL_Log("=================================================================");
    SDL_Log("%d checks, %d failures — %s", g_checks, g_failures,
            (g_failures == 0) ? "ALL PASS" : "FAILURES PRESENT");
    SDL_Quit();
    return (g_failures == 0) ? 0 : 1;
}
