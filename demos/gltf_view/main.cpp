// demos/gltf_view/main.cpp — a glTF file on screen, through the public API only.
//
// Lesson 6.6, and it is `hello_cube`'s successor in one specific sense: that
// program was the acceptance test for the LIBRARY BOUNDARY (Lesson 5.1), and
// this one is the acceptance test for the ASSET SYSTEM. If a program outside the
// engine cannot say "load that file and draw it" in a handful of lines, then the
// asset system is not an asset system — it is a collection of functions that
// happen to live near each other.
//
//     cmake --build build --target gltf_view
//     ./build/demos/gltf_view                          shapes.glb, spinning
//     ./build/demos/gltf_view --model cube.gltf        the textured cube
//     ./build/demos/gltf_view --shot out.ppm           one frame, no window
//     ./build/demos/gltf_view --lights                 6.17b: a point and a spot
//     ./build/demos/gltf_view --model lantern.glb --env --hdr --bloom
//                                                      6.19: every map a glTF material has
//     ... --without mr                                 the same with one of them taken away
//
// WHAT TO LOOK FOR. Three shapes with three materials, and the materials came
// out of the FILE: the octahedron is gold because `baseColorFactor` said
// (1.00, 0.71, 0.29) and `metallicFactor` said 1, so `f0_of` put that colour in
// the reflectance and `diffuse_albedo_of` gave it no diffuse lobe at all
// (Lesson 6.4). Nothing in this program types a colour.
//
// AND ONE THING THE STRUCTURE MAKES VISIBLE. The draw loop below is one
// `collect_triangles` + `draw_triangles` PER OBJECT, not one for the scene, and
// that is not laziness — `fill_style` carries exactly one material, so two
// objects with different materials cannot share a call. It is the CPU-side twin
// of Lesson 4.8's three pipelines and a sort, and it is what a draw-list sorted
// by material is FOR.

#include <engine/asset/asset_store.hpp>
#include <engine/core/jobs.hpp>
#include <engine/core/timeline.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/material.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/projector.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/math/bounds.hpp>
#include <engine/gfx/scene.hpp>
#include <engine/gfx/cascade.hpp>
#include <engine/gfx/draw_order.hpp>
#include <engine/gfx/antialias.hpp>
#include <engine/gfx/bloom.hpp>
#include <engine/gfx/hdr.hpp>
#include <engine/gfx/mipmap.hpp>
#include <engine/gfx/shadow.hpp>
#include <engine/gfx/soft_renderer.hpp>
#include <engine/gfx/viewport.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/quat.hpp>
#include <engine/math/transform.hpp>
#include <engine/platform/app.hpp>

#include <engine/platform/main.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <numbers>
#include <vector>

namespace {

constexpr int k_width = 480;
constexpr int k_height = 270;
constexpr Uint32 k_background = 0xFF0C0E14u;

/// Pull a `transform` out of a glTF node's world matrix, and report the seam.
///
/// **LESSON 7.5 DELETED THIS FUNCTION'S BODY AND KEPT ITS COMMENT**, which is a
/// happier outcome than it sounds. The twenty lines that used to live here —
/// column lengths as the scale, columns divided by them as the rotation, the
/// parent's own axis kept when a column is zero — are now
/// `engine::transform_from_affine`, because when `transform::rotation` became a
/// `quat` the compiler found two OTHER places in this repository doing the same
/// job badly, and the honest repair for all three was one derived function in
/// `math/transform.hpp`. This one was the version that was already right.
///
/// **AND SAY WHAT IT CANNOT DO, because this is a real seam and not a helper.**
/// `engine::transform` is T * R * S; a glTF node may carry an arbitrary 4x4
/// `matrix`, and not every 4x4 is a TRS — a sheared or
/// non-uniformly-scaled-then-rotated node is perfectly legal glTF and cannot be
/// expressed here at all. The decomposition is exact for every node built from
/// `translation`/`rotation`/`scale` properties, which is what an exporter writes
/// and what both of this course's assets use.
///
/// It no longer drops shear SILENTLY, which is the other thing 7.5 changed:
/// `out_of_square` says how far out the recovered basis is, and this function
/// warns once per load rather than per node. The honest fix is unchanged and
/// unmade — `scene_object` should hold a `mat4`, which is what Lesson 5.9's
/// hierarchy already computes.
[[nodiscard]] engine::transform transform_of(const engine::mat4& m)
{
    const engine::transform_extraction got = engine::transform_from_affine(m);
    if (got.out_of_square > engine::k_transform_square_tolerance)
    {
        SDL_Log("gltf_view: node basis is %.4f out of square - shear dropped",
                static_cast<double>(got.out_of_square));
    }
    return got.value;
}

class gltf_app final : public engine::app
{
public:
    [[nodiscard]] engine::app_config configure(int argc, char* argv[]) override
    {
        for (int i = 1; i < argc; ++i)
        {
            if (SDL_strcmp(argv[i], "--shot") == 0 && i + 1 < argc)
            {
                shot_path_ = argv[++i];
            }
            else if (SDL_strcmp(argv[i], "--model") == 0 && i + 1 < argc)
            {
                model_name_ = argv[++i];
            }
            // LESSON 9.4. How many threads draw: 0 for one per hardware thread, which is the
            // default, and 1 for the renderer as it was. `--show-threads` tints every band of
            // rows by the thread that drew it. `--bench N` draws N frames without a window and
            // prints the best time of each stage.
            else if (SDL_strcmp(argv[i], "--threads") == 0 && i + 1 < argc)
            {
                threads_ = std::clamp(SDL_atoi(argv[++i]), 0, 64);   // SDL_clamp is a macro: three `++i`s
            }
            else if (SDL_strcmp(argv[i], "--show-threads") == 0)
            {
                show_threads_ = true;
            }
            else if (SDL_strcmp(argv[i], "--bench") == 0 && i + 1 < argc)
            {
                bench_ = std::clamp(SDL_atoi(argv[++i]), 1, 10000);
            }
            else if (SDL_strcmp(argv[i], "--bumps") == 0 && i + 1 < argc)
            {
                // Cells across the map; 0 turns normal mapping off entirely, so
                // the two pictures can be put side by side. Lesson 6.7 — and the
                // map is GENERATED rather than shipped, which is the same door
                // `insert_mesh` has used for generated geometry since 5.5.
                bump_cells_ = SDL_atoi(argv[++i]);
            }
            else if (SDL_strcmp(argv[i], "--without") == 0 && i + 1 < argc)
            {
                // Lesson 6.19: draw a material with one of its maps taken away, to see
                // what it was doing. `mr`, `occlusion`, `emissive`, `normal` or
                // `factors` (the base colour factor and the normal map's scale), and
                // the flag may be given more than once.
                const char* w = argv[++i];
                without_.mr |= SDL_strcmp(w, "mr") == 0;
                without_.occlusion |= SDL_strcmp(w, "occlusion") == 0;
                without_.emissive |= SDL_strcmp(w, "emissive") == 0;
                without_.normal |= SDL_strcmp(w, "normal") == 0;
                without_.factors |= SDL_strcmp(w, "factors") == 0;
            }
            else if (SDL_strcmp(argv[i], "--lights") == 0)
            {
                // Lesson 6.17b: a warm point light and a cool spot light, both
                // casting shadows, with the sun turned down so their pools
                // read. `--lamp-shadows 0` keeps the lamps and drops their
                // maps, which is the before picture: light with no occlusion.
                lamps_ = true;
            }
            else if (SDL_strcmp(argv[i], "--lamp-shadows") == 0 && i + 1 < argc)
            {
                lamp_shadows_ = SDL_atoi(argv[++i]) != 0;
            }
            else if (SDL_strcmp(argv[i], "--shadow") == 0 && i + 1 < argc)
            {
                // The map's side, in texels; 0 turns the whole pass off so the
                // before picture and the after picture come out of the same
                // binary. Lesson 6.8 — and the number is on the command line
                // rather than fixed because RESOLUTION IS THE SUBJECT: every
                // formula in §4 is a multiple of `world_per_texel`, and halving
                // this doubles the bias the same geometry needs.
                shadow_res_ = SDL_atoi(argv[++i]);
            }
            else if (SDL_strcmp(argv[i], "--bias") == 0 && i + 1 < argc)
            {
                const char* w = argv[++i];
                bias_ = (SDL_strcmp(w, "none") == 0)     ? engine::shadow_bias::none
                      : (SDL_strcmp(w, "constant") == 0) ? engine::shadow_bias::constant
                      : (SDL_strcmp(w, "normal") == 0)   ? engine::shadow_bias::normal_offset
                                                         : engine::shadow_bias::slope_scaled;
            }
            else if (SDL_strcmp(argv[i], "--constant-bias") == 0 && i + 1 < argc)
            {
                constant_bias_ = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--pcf") == 0 && i + 1 < argc)
            {
                pcf_ = SDL_atoi(argv[++i]);
            }
            // LESSON 6.9. `--cascades 4` splits the CAMERA's frustum instead of
            // boxing the whole scene. `--cascades 1` is 6.8's single map fitted
            // to the frustum rather than the scene, which is worth having
            // separately: it isolates "cascades" from "camera-fitted".
            // LESSON 6.10. `--mips` builds a chain per albedo texture and binds
            // it; `--aniso N` turns on anisotropic filtering. Both off by
            // default, because a chain costs 33% more memory and a surface that
            // was never undersampled gains nothing from one.
            // A fine checker on the ground, which is the surface that minifies.
            // This is Lesson 3.9's shimmering floor, made reachable again so the
            // fix has something to fix.
            else if (SDL_strcmp(argv[i], "--floor-tex") == 0 && i + 1 < argc)
            {
                floor_tex_ = SDL_atoi(argv[++i]);
            }
            else if (SDL_strcmp(argv[i], "--mips") == 0)
            {
                mips_ = true;
            }
            else if (SDL_strcmp(argv[i], "--aniso") == 0 && i + 1 < argc)
            {
                mips_ = true;
                aniso_ = SDL_atoi(argv[++i]);
            }
            else if (SDL_strcmp(argv[i], "--mip-nearest") == 0)
            {
                // 3.5's rule: the failure has to be reachable. This is the
                // visible line across the floor that trilinear exists to hide.
                mips_ = true;
                mip_filter_ = engine::filter::nearest;
            }
            // LESSON 6.11. `--alpha` adds the transparency showcase: two
            // overlapping glass panes and a cutout leaf card. `--no-sort` draws
            // the blended objects in scene order so the failure is one keystroke
            // away, and `--blend-encoded` composites on the stored bytes, which
            // is the 43%-too-dark bug made visible.
            // LESSON 6.12. `--hdr` renders into a float buffer and resolves it;
            // `--tonemap` picks the curve, `--ev` the exposure, `--white` the
            // point that `reinhard-white` sends to 1, and `--luma` switches from
            // per-channel to luminance-only. Without `--hdr` the demo draws
            // exactly what it drew in 6.11, into 8 bits, with a clamp.
            else if (SDL_strcmp(argv[i], "--hdr") == 0)
            {
                hdr_ = true;
            }
            else if (SDL_strcmp(argv[i], "--tonemap") == 0 && i + 1 < argc)
            {
                hdr_ = true;
                const char* n = argv[++i];
                if (SDL_strcmp(n, "reinhard") == 0)      { tone_.op = engine::tonemap::reinhard; }
                else if (SDL_strcmp(n, "white") == 0)    { tone_.op = engine::tonemap::reinhard_white; }
                else if (SDL_strcmp(n, "aces") == 0)     { tone_.op = engine::tonemap::aces; }
                else                                     { tone_.op = engine::tonemap::clamp; }
            }
            else if (SDL_strcmp(argv[i], "--ev") == 0 && i + 1 < argc)
            {
                hdr_ = true;
                ev100_ = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--white") == 0 && i + 1 < argc)
            {
                tone_.white = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--luma") == 0)
            {
                tone_.per_channel = false;
            }
            // LESSON 6.13. `--bloom` turns on the pyramid; the four knobs are the
            // four numbers `bloom_settings` cannot pick for you. Every one of
            // them implies `--hdr`, because a bloom over an 8-bit buffer would
            // have nothing above the threshold to find — the clamp already took
            // it, which is the whole reason this lesson follows 6.12.
            else if (SDL_strcmp(argv[i], "--bloom") == 0)
            {
                hdr_ = true;
                bloom_.enabled = true;
            }
            else if (SDL_strcmp(argv[i], "--bloom-threshold") == 0 && i + 1 < argc)
            {
                hdr_ = true;
                bloom_.enabled = true;
                bloom_.threshold = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--bloom-intensity") == 0 && i + 1 < argc)
            {
                hdr_ = true;
                bloom_.enabled = true;
                bloom_.intensity = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--bloom-levels") == 0 && i + 1 < argc)
            {
                hdr_ = true;
                bloom_.enabled = true;
                bloom_.levels = SDL_atoi(argv[++i]);
            }
            else if (SDL_strcmp(argv[i], "--bloom-clamp") == 0 && i + 1 < argc)
            {
                hdr_ = true;
                bloom_.enabled = true;
                bloom_.clamp_max = static_cast<float>(SDL_atof(argv[++i]));
            }
            // LESSON 6.14. `--aa N` supersamples the GEOMETRIC half — render at
            // N times the linear resolution and box-filter down. `--spec-aa`
            // addresses the SHADING half by widening the NDF, and the two are
            // independent on purpose: they fix different problems and either one
            // alone leaves the other's artefact untouched, which is the whole
            // point of the lesson.
            else if (SDL_strcmp(argv[i], "--aa") == 0 && i + 1 < argc)
            {
                aa_.factor = SDL_atoi(argv[++i]);
                if (aa_.factor < 1) { aa_.factor = 1; }
                if (aa_.factor > 4) { aa_.factor = 4; }
            }
            else if (SDL_strcmp(argv[i], "--spec-aa") == 0)
            {
                aa_.specular = true;
            }
            // LESSON 6.15. `--env` bakes a procedural sky and lights the scene
            // with it: an irradiance map for the diffuse half and a prefiltered
            // chain plus a BRDF table for the specular one. It REPLACES
            // `lighting::ambient`, so a metal stops being black wherever the key
            // light does not reach it, and the background becomes the same sky
            // the reflections read — which is the honest part of the technique.
            //
            // `--env-intensity` is an artistic lie about how bright the sky is,
            // and it is a flag rather than a re-bake because re-baking takes
            // five seconds.
            else if (SDL_strcmp(argv[i], "--env") == 0)
            {
                env_enabled_ = true;
            }
            else if (SDL_strcmp(argv[i], "--env-intensity") == 0 && i + 1 < argc)
            {
                env_enabled_ = true;
                env_intensity_ = static_cast<float>(SDL_atof(argv[++i]));
            }
            // The SIZE of the source cube, exposed because §5.2's convergence
            // table is worth reproducing: 32 is visibly blocky in a mirror and
            // indistinguishable from 128 in anything rough.
            else if (SDL_strcmp(argv[i], "--env-size") == 0 && i + 1 < argc)
            {
                env_enabled_ = true;
                env_size_ = SDL_atoi(argv[++i]);
                if (env_size_ < 8) { env_size_ = 8; }
                if (env_size_ > 256) { env_size_ = 256; }
            }
            // The bug, selectable — see `resolve_supersampled`. Averaging the
            // STORED BYTES instead of the light is 6.1's mistake in its fourth
            // costume, and it is worth being able to switch on and look at.
            else if (SDL_strcmp(argv[i], "--aa-encoded") == 0)
            {
                aa_.factor = (aa_.factor > 1) ? aa_.factor : 2;
                aa_encoded_ = true;
            }
            // A surface polished enough to blow the lid off. The demo's default
            // roughness is 0.49, which peaks at 0.8676 — just under 1 — and that
            // is exactly why the course has got away without HDR for six modules.
            else if (SDL_strcmp(argv[i], "--polish") == 0 && i + 1 < argc)
            {
                polish_ = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--alpha") == 0)
            {
                alpha_demo_ = true;
            }
            else if (SDL_strcmp(argv[i], "--no-sort") == 0)
            {
                sort_blended_ = false;
            }
            else if (SDL_strcmp(argv[i], "--blend-encoded") == 0)
            {
                blend_encoded_ = true;
            }
            else if (SDL_strcmp(argv[i], "--cascades") == 0 && i + 1 < argc)
            {
                cascades_ = SDL_atoi(argv[++i]);
            }
            else if (SDL_strcmp(argv[i], "--csm-lambda") == 0 && i + 1 < argc)
            {
                csm_lambda_ = static_cast<float>(SDL_atof(argv[++i]));
            }
            else if (SDL_strcmp(argv[i], "--csm-blend") == 0 && i + 1 < argc)
            {
                csm_blend_ = static_cast<float>(SDL_atof(argv[++i]));
            }
            // 3.5's rule: the failure has to be reachable, or the fix is folklore.
            else if (SDL_strcmp(argv[i], "--no-snap") == 0)
            {
                csm_snap_ = false;
            }
            else if (SDL_strcmp(argv[i], "--shadow-cull") == 0 && i + 1 < argc)
            {
                const char* w = argv[++i];
                shadow_cull_ = (SDL_strcmp(w, "front") == 0) ? engine::cull_mode::front
                             : (SDL_strcmp(w, "back") == 0)  ? engine::cull_mode::back
                                                             : engine::cull_mode::none;
            }
            else if (SDL_strcmp(argv[i], "--no-ground") == 0)
            {
                ground_ = false;
            }
            else if (SDL_strcmp(argv[i], "--no-ground-cast") == 0)
            {
                // Keep the ground, drop it from the shadow pass. See `casters()`
                // for the two separate things this changes.
                ground_casts_ = false;
            }
            else if (SDL_strcmp(argv[i], "--pose") == 0 && i + 1 < argc)
            {
                // Where on the orbit a `--shot` is taken, in radians. It exists
                // because a METAL has essentially one interesting camera angle —
                // the one that puts a facet in the mirror direction — and being
                // able to sweep past it is how you see that for yourself rather
                // than being told.
                pose_ = static_cast<float>(SDL_atof(argv[++i]));
            }
        }

        return {.title = "gltf_view — a file, drawn",
                .draw_to = (shot_path_ != nullptr || bench_ > 0) ? engine::surface::headless
                                                                 : engine::surface::renderer,
                .fb_width = k_width,
                .fb_height = k_height};
    }

    [[nodiscard]] bool on_start() override
    {
        // ---- THE WHOLE LOAD. One call. -------------------------------------
        //
        // Behind it: a search path resolves the name, cgltf parses the container
        // (text or binary — this program never finds out which), the node tree is
        // flattened, every primitive's accessors are read into a `mesh_data` and
        // inserted under a derived name, every material's base colour image is
        // resolved, decoded, channel-shuffled and cached, and every material is
        // built and named. That list is the argument for an asset system: not one
        // step of it is about THIS program.
        // ---- An OBJ is a mesh, not a model — Lesson 6.7 --------------------
        //
        // One branch, and it earns its place by making a point no glTF asset in
        // this repository can: **OBJ has no tangent attribute at all**, so a
        // model loaded this way gets its frame from `with_tangents` and nowhere
        // else. `assets/torus.obj` also has a real uv chart on every triangle,
        // which `assets/cube.gltf` does not — Lesson 6.6 gave that cube one uv
        // per box corner so its round trip could be index-for-index, and the
        // consequence is that four of its six faces have ZERO uv area and
        // therefore no tangent frame at all. Normal mapping is what makes that
        // visible; see §7 of the lesson.
        const std::string requested(model_name_);
        if (requested.size() > 4
            && requested.compare(requested.size() - 4, 4, ".obj") == 0)
        {
            if (!load_obj_model(requested)) { return false; }
            return finish_setup();
        }

        const engine::model_load model = assets_.load_model(model_name_);

        if (!model.ok())
        {
            SDL_Log("gltf_view: could not load '%s' (%s)",
                    model_name_, engine::name_of(model.report.status));
            return false;
        }

        SDL_Log("gltf_view: %s -> %d primitive(s), %d vertices, %d triangles, "
                "%zu material(s)%s",
                model_name_, model.report.primitives, model.report.vertices,
                model.report.triangles, model.materials.size(),
                model.report.binary ? "  [.glb]" : "  [.gltf]");
        if (model.textures_missing > 0)
        {
            SDL_Log("  %d texture(s) could not be resolved — those surfaces fall "
                    "back to their base colour", model.textures_missing);
        }
        if (model.report.embedded_images + model.metallic_roughness_maps_loaded
                + model.occlusion_maps_loaded + model.emissive_maps_loaded > 0)
        {
            // Lesson 6.19. What the file asked for and what it got, slot by slot.
            SDL_Log("  materials     : %d metallic-roughness, %d occlusion, %d emissive, %d normal "
                    "map(s); %d of %d image(s) were inside the file",
                    model.metallic_roughness_maps_loaded, model.occlusion_maps_loaded,
                    model.emissive_maps_loaded, model.normal_maps_loaded,
                    model.report.embedded_images, model.report.file_images);
        }
        if (model.report.split_primitives > 0)
        {
            SDL_Log("  split         : %d primitive(s) over %d vertices, now %d pieces "
                    "(+%d repeated vertices)",
                    model.report.split_primitives, engine::k_max_primitive_vertices,
                    model.report.primitives, model.report.repeated_vertices);
        }

        // ---- File data -> scene objects ------------------------------------
        //
        // The only loop this program owns, and it is a translation between two
        // representations rather than any kind of work: a handle, a placement and
        // a material become a `scene_object`.
        objects_.reserve(model.meshes.size());
        for (std::size_t i = 0; i < model.meshes.size(); ++i)
        {
            engine::scene_object obj;
            obj.geometry = model.meshes[i];
            obj.name = "gltf primitive";
            obj.xform = transform_of(model.placements[i]);

            // A material by VALUE on the object, resolved from the handle here —
            // Lesson 6.5's rule, and this is a case where it applies cleanly:
            // each primitive has exactly one material, so a handle on the object
            // would add a lookup and buy nothing. The pool still exists, and
            // still shares: two primitives naming one file material resolve to
            // one entry in it.
            if (const engine::material* m = assets_.material_at(model.mesh_material[i]))
            {
                obj.mat = *m;
                if (without_.mr) { obj.mat.metallic_roughness_map = {}; }
                if (without_.occlusion) { obj.mat.occlusion_map = {}; }
                if (without_.emissive) { obj.mat.emissive_map = {}; obj.mat.emissive = {0.0f, 0.0f, 0.0f}; }
                if (without_.normal) { obj.mat.normal_map = {}; }
                if (without_.factors) { obj.mat.albedo_factor = {1.0f, 1.0f, 1.0f}; obj.mat.normal_scale = 1.0f; }
            }

            // THE FACT, MEASURED, NOT PROMISED — 6.5's `cull_of` pair. A file's
            // geometry is untrusted input, so `validate()` answers whether it is
            // closed and the file's `doubleSided` supplies the intent. A glTF
            // primitive is very often an open shell, and culling one makes it
            // vanish from behind.
            if (const engine::mesh_data* g = assets_.mesh_at(obj.geometry))
            {
                obj.closed = engine::validate(g->view()).closed();
            }

            // FRAME THE MODEL FROM ITS OWN GEOMETRY. A viewer with a
            // hard-coded camera distance works for exactly one asset, which is
            // the asset it was written against — and every glTF file has a
            // different scale, because the spec's unit is the metre and a chair
            // and a building are both legal.
            //
            // The bounds are accumulated in WORLD space, so the node transforms
            // are what make the plinth (a cube flattened by its own node) count
            // as flat rather than as a cube. Note that the accessors already
            // carry `min`/`max` — the spec requires them on POSITION precisely
            // so a viewer can do this WITHOUT decoding the vertices — and
            // reading them instead is Exercise 3.
            if (const engine::mesh_data* g = assets_.mesh_at(obj.geometry))
            {
                const engine::mat4 m = model.placements[i];
                for (const engine::vec3 v : g->vertices)
                {
                    const engine::vec4 w = m * engine::vec4{v.x, v.y, v.z, 1.0f};
                    bounds_.expand(engine::vec3{w.x, w.y, w.z});
                }
            }

            objects_.push_back(obj);
        }

        return finish_setup();
    }

    /// Load an OBJ as one object and DERIVE its tangent frame.
    [[nodiscard]] bool load_obj_model(const std::string& name)
    {
        const engine::mesh_load loaded = assets_.load_mesh(name);
        if (!loaded.ok())
        {
            SDL_Log("gltf_view: could not load '%s' (%s)",
                    name.c_str(), engine::name_of(loaded.report.status));
            return false;
        }

        const engine::mesh_data* src = assets_.mesh_at(loaded.handle);
        if (src == nullptr) { return false; }

        // A DERIVED ASSET, through the door Lesson 5.5 built for exactly this
        // shape: the tangent pass produces a mesh FROM a mesh, with no name of
        // its own and no reason to exist beyond its source — so unloading the
        // source takes it. `with_normals` was the first thing to have this
        // shape and 5.5's header named the pattern then.
        const engine::mesh_handle framed =
            assets_.derive_mesh(loaded.handle, engine::with_tangents(src->view()));
        if (!framed.valid()) { return false; }

        const engine::mesh_data* g = assets_.mesh_at(framed);
        if (g == nullptr) { return false; }

        SDL_Log("gltf_view: %s -> %zu vertices, %zu triangles, %zu tangents "
                "(OBJ carries none, so every one was DERIVED from the uv chart)",
                name.c_str(), g->vertices.size(), g->triangle_count(),
                g->tangents.size());

        engine::scene_object obj;
        obj.geometry = framed;
        obj.name = "obj model";
        obj.mat.tint = 0xFFE0A83Cu;
        obj.mat.surface = {.roughness = 0.40f};
        obj.closed = engine::validate(g->view()).closed();
        objects_.push_back(obj);

        for (const engine::vec3 v : g->vertices)
        {
            bounds_.expand(v);
        }
        return true;
    }

    /// Framing, the generated normal map and the light — shared by both paths.
    [[nodiscard]] bool finish_setup()
    {
        centre_ = bounds_.centre();
        const engine::vec3 extent = bounds_.extent();
        const float radius = bounds_.radius();

        // Enough distance that a sphere of that radius fits the vertical field
        // of view, plus a margin. tan(fov/2) is the half-height at unit depth,
        // so `radius / tan(fov/2)` is the depth at which it exactly fills.
        distance_ = 1.45f * radius / SDL_tanf(0.5f * k_fov_y);

        SDL_Log("  bounds (%.2f %.2f %.2f) .. (%.2f %.2f %.2f), camera at %.2f",
                static_cast<double>(bounds_.min.x), static_cast<double>(bounds_.min.y),
                static_cast<double>(bounds_.min.z), static_cast<double>(bounds_.max.x),
                static_cast<double>(bounds_.max.y), static_cast<double>(bounds_.max.z),
                static_cast<double>(distance_));

        // ---- LESSON 6.7: a normal map, generated and inserted -------------
        //
        // Through `insert_texture`, which is the same door a loaded one comes
        // through — 5.5's rule that an asset system which can only LOAD is
        // missing half its job, applied to the newest asset type. The texture
        // arrives carrying `texel_space::linear` because `make_normal_bumps`
        // set it: an image whose meaning is fixed by the function that made it
        // should not leave the caller to declare what it is.
        //
        // ONLY MATERIALS ON GEOMETRY THAT HAS TANGENTS GET ONE. A normal map is
        // a direction in the surface's own frame, and a mesh with no uvs has no
        // frame — `shapes.glb` carries POSITION only, so it is correctly left
        // flat and the log says so rather than the picture leaving you guessing.
        if (bump_cells_ > 0)
        {
            const engine::texture_handle bumps = assets_.insert_texture(
                "generated:bumps", engine::make_normal_bumps(256, bump_cells_, 1.0f));

            int mapped = 0;
            for (engine::scene_object& obj : objects_)
            {
                const engine::mesh_data* g = assets_.mesh_at(obj.geometry);
                if (g == nullptr || g->tangents.empty()) { continue; }
                obj.mat.normal_map = bumps;
                ++mapped;
            }
            SDL_Log("  normal map    : %d cells, applied to %d of %zu object(s) "
                    "(the rest carry no tangents, so they have no frame to map into)",
                    bump_cells_, mapped, objects_.size());
        }

        lights_.key.direction = engine::normalised(engine::vec3{-0.45f, -0.65f, -0.62f});
        lights_.key.colour = {1.0f, 0.97f, 0.90f};
        lights_.key.irradiance = engine::k_reference_irradiance;
        lights_.ambient = {0.05f, 0.06f, 0.08f};

        // ---- LESSON 6.8: SOMETHING FOR THE SHADOW TO LAND ON ---------------
        //
        // Every picture in this course so far has had its subject floating in
        // the dark, and that was fine while nothing could occlude anything. A
        // shadow needs a receiver, and the receiver is where the whole lesson
        // becomes visible: acne is a pattern ACROSS A LIT SURFACE, and a scene
        // with no large lit surface cannot show one.
        //
        // The quad is authored in the z = 0 plane (`quad_mesh`), so the rotation
        // below is the one that takes local +z to world +y. Written as three
        // columns rather than a rotation helper because Lesson 2.5's sentence is
        // the fastest way to check it: a matrix IS where the basis vectors land,
        // so read column 2 and confirm it says (0, 1, 0).
        caster_count_ = static_cast<int>(objects_.size());
        if (ground_)
        {
            const engine::mesh_handle quad = assets_.insert_mesh(
                "generated:ground",
                engine::with_normals(engine::quad_mesh(), engine::normal_style::flat));
            if (!quad.valid()) { return false; }

            const float side = 3.0f * SDL_max(SDL_max(extent.x, extent.z), 1e-3f);

            engine::scene_object g;
            g.geometry = quad;
            g.name = "ground";
            g.xform.position = {centre_.x, bounds_.min.y, centre_.z};
            // The quad's own +z becomes world −y: a quarter turn about +x, which
            // is what the three columns below spell. Written as `quat_x` rather
            // than as the basis it replaces, because −π/2 about x IS the thing
            // being said and the matrix was a longer way of saying it.
            g.xform.rotation = engine::quat_x(-0.5f * std::numbers::pi_v<float>);
            g.xform.scale = {side, side, 1.0f};
            g.mat.tint = 0xFF9A9AA2u;
            g.mat.surface = {.roughness = 0.85f};

            // LESSON 6.10. A checker DELIBERATELY finer than the screen can
            // resolve at distance, which is 3.9's shimmering floor rebuilt: the
            // sparkle is the missing minification filter, and it is the picture
            // this lesson exists to fix.
            if (floor_tex_ > 0)
            {
                const int side_px = floor_tex_;
                const int cell = SDL_max(1, side_px / 64);
                engine::texture checker(side_px, side_px, 0xFF000000u,
                                        engine::texel_space::srgb);
                for (int y = 0; y < side_px; ++y)
                {
                    for (int x = 0; x < side_px; ++x)
                    {
                        const bool on = ((x / cell) + (y / cell)) % 2 == 0;
                        checker.set_texel(x, y, on ? 0xFFF2F2F2u : 0xFF1A1A1Au);
                    }
                }
                g.mat.albedo_map = assets_.insert_texture("floor checker",
                                                          std::move(checker));
                g.mat.tint = 0xFFFFFFFFu;   // the texture IS the albedo (3.9)
            }

            // A sheet has no inside, so back-face culling would delete it when
            // seen from below — Lesson 3.4's rule, and `cull_of` is where it
            // lives.
            g.closed = false;
            objects_.push_back(g);
        }

        // ---- LESSON 6.17b: TWO LAMPS ---------------------------------------
        //
        // Placed from the scene's own bounds, so any model gets lamps that are
        // near it rather than lamps that are near the origin. A WARM point
        // light above and in front of the model, low enough that its falloff
        // is visible across the ground; a COOL spot light off to one side,
        // aimed at the centre, with a cone narrow enough that its edge lands
        // on the ground in frame. Different colours so a pixel's source can
        // be read off the picture.
        //
        // THE SUN IS TURNED DOWN TO A FIFTH, and that is a statement about
        // exposure rather than a trick: a lamp of intensity `k_reference_
        // irradiance` delivers the sun's irradiance at one metre and a
        // sixteenth of it at four, so beside a full-strength sun every pool of
        // lamplight is a rounding error. Night, not noon.
        if (lamps_)
        {
            const float span = SDL_max(SDL_max(extent.x, extent.z), 1e-3f);

            // LOW, where the inverse square is steep: a third of the scene's
            // span above the floor, off to one side of the model, so the pool
            // it throws falls off visibly within the frame. A lamp hung far
            // above everything lights the floor almost evenly and reads as a
            // dimmer sun, which is exactly what §3's far-lamp limit predicts.
            engine::local_light bulb;
            bulb.kind = engine::local_light_kind::point;
            const float floor_y = bounds_.min.y;
            bulb.position = {centre_.x + 0.55f * span, floor_y + 0.5f * span,
                             centre_.z + 0.35f * span};
            bulb.colour = {1.0f, 0.72f, 0.42f};
            // Twice the sun's irradiance on the floor straight below it:
            // I / h^2 = 2 pi, so the middle of the pool clips to white and the
            // falloff away from it is the thing on screen.
            const float drop = bulb.position.y - floor_y;
            bulb.intensity = 2.0f * engine::k_reference_irradiance * drop * drop;
            bulb.range = 2.5f * span;
            bulb.casts_shadow = lamp_shadows_;

            // From the other side and higher, aimed at the floor beside the
            // model, with a cone narrow enough that its rim lands in frame.
            engine::local_light spot;
            spot.kind = engine::local_light_kind::spot;
            spot.position = {centre_.x - 0.9f * span, floor_y + 1.2f * span,
                             centre_.z + 0.6f * span};
            const engine::vec3 aim{centre_.x - 0.35f * span, floor_y, centre_.z + 0.25f * span};
            spot.direction = engine::normalised(aim - spot.position);
            spot.colour = {0.55f, 0.75f, 1.0f};
            const float reach = engine::length(aim - spot.position);
            spot.intensity = 2.0f * engine::k_reference_irradiance * reach * reach;
            spot.inner_angle = 0.35f;   // ~20 degrees of full intensity
            spot.outer_angle = 0.50f;   // ~29 degrees to darkness
            spot.range = 3.0f * span;
            spot.casts_shadow = lamp_shadows_;

            locals_ = {bulb, spot};
            lights_.key.irradiance *= 0.1f;
            lights_.ambient = {0.02f, 0.02f, 0.03f};

            SDL_Log("  lamps         : point (%.1f, %.1f, %.1f) I=%.2f, spot I=%.2f "
                    "cone %.0f-%.0f deg, shadows %s",
                    static_cast<double>(bulb.position.x), static_cast<double>(bulb.position.y),
                    static_cast<double>(bulb.position.z), static_cast<double>(bulb.intensity),
                    static_cast<double>(spot.intensity),
                    static_cast<double>(spot.inner_angle * 57.29578f),
                    static_cast<double>(spot.outer_angle * 57.29578f),
                    lamp_shadows_ ? "on (1 spot map, 6 cube faces)" : "OFF");
        }

        // ---- The map ------------------------------------------------------
        //
        // `shadow_res_` is a side, so the storage is its square: 1024 costs 4 MB
        // of float depth here and 2 MB as a 16-bit target on the GPU.
        // ---- LESSON 6.11: the transparency showcase -------------------------
        //
        // THREE OBJECTS, chosen so that each names one of the lesson's three
        // subjects and so that the failure of each is visible on its own:
        //
        //   a CUTOUT LEAF CARD, `alpha_mode::mask`. Its alpha channel is a hard
        //        stencil, so it needs no sorting and no blend state at all — the
        //        cheapest transparency there is, and the one people reach for
        //        last because "alpha" sounds like one feature.
        //   TWO GLASS PANES, `alpha_mode::blend`, deliberately OVERLAPPING and
        //        at different depths. One pane proves nothing; two prove the
        //        order matters, and `--no-sort` draws them in scene order so the
        //        wrong one is a keystroke away.
        //
        // They are built here rather than loaded, because the point is to have a
        // scene whose transparency is known exactly — a downloaded asset's glass
        // would be a second unknown in a measurement of the first.
        if (alpha_demo_)
        {
            // `with_normals` for the same reason the ground needs it: these are
            // lit surfaces, and `quad_mesh` is bare geometry with uvs and no
            // normals. A quad with no normal shades black, which looks like a
            // transparency bug and is not one.
            const engine::mesh_handle quad = assets_.insert_mesh(
                "generated:alpha quad",
                engine::with_normals(engine::quad_mesh(), engine::normal_style::flat));
            if (quad.valid())
            {
                const float span = SDL_max(SDL_max(extent.x, extent.z), 1e-3f);

                // ---- Which way do they face? ---------------------------------
                //
                // `quad_mesh` is authored in the z = 0 plane facing +z, and a
                // pane seen edge-on demonstrates nothing. So they are yawed to
                // face the camera's SHOT pose — `atan2(dx, dz)` is the angle that
                // sends +z to the horizontal direction back toward the eye —
                // and placed along that same axis, in front of the model.
                //
                // In a live window the camera keeps orbiting past them, which is
                // not a defect: it is the demonstration. As the eye crosses the
                // panes' plane the CORRECT order flips, `order_draws` flips with
                // it, and `--no-sort` visibly does not.
                const float yaw = SDL_atan2f(0.86f * SDL_cosf(pose_),
                                             0.86f * SDL_sinf(pose_));
                const float cy = SDL_cosf(yaw);
                const float sy = SDL_sinf(yaw);
                // Kept as a matrix and narrowed at the two call sites below
                // (Lesson 7.5). The three columns say "+z goes there, +y stays
                // up, +x follows", which is the sentence the panes need; the
                // quaternion that means the same thing would have to be read
                // rather than seen.
                const engine::mat3 facing{{cy, 0.0f, sy},
                                          {0.0f, 1.0f, 0.0f},
                                          {-sy, 0.0f, cy}};

                // The unit vector from the model toward the camera, on the
                // ground plane. Everything below is placed along it.
                const engine::vec3 toward{0.86f * SDL_cosf(pose_), 0.0f,
                                          0.86f * SDL_sinf(pose_)};
                const engine::vec3 dir = engine::normalised(toward);
                const engine::vec3 side{-dir.z, 0.0f, dir.x};

                // ---- The leaf card ------------------------------------------
                //
                // A circle of full coverage inside a square of none, which is a
                // leaf reduced to the only property that matters here: an alpha
                // channel with a HARD EDGE. The transparent texels are black —
                // which is what an image editor leaves behind, and which is
                // precisely the colour that bleeds into the edge under a
                // straight-alpha filter (§5). Making them black is not laziness,
                // it is the realistic case.
                constexpr int k_leaf = 128;
                engine::texture leaf(k_leaf, k_leaf, 0x00000000u,
                                     engine::texel_space::srgb);
                for (int y = 0; y < k_leaf; ++y)
                {
                    for (int x = 0; x < k_leaf; ++x)
                    {
                        const float dx = (static_cast<float>(x) + 0.5f) / k_leaf - 0.5f;
                        const float dy = (static_cast<float>(y) + 0.5f) / k_leaf - 0.5f;
                        const bool inside = (dx * dx + dy * dy) < (0.34f * 0.34f);
                        leaf.set_texel(x, y, inside ? 0xFF4E9A3Cu : 0x00000000u);
                    }
                }

                engine::scene_object card;
                card.geometry = quad;
                card.name = "leaf card";
                card.xform.position = {centre_.x + dir.x * span * 1.4f - side.x * span * 1.1f,
                                       centre_.y,
                                       centre_.z + dir.z * span * 1.4f - side.z * span * 1.1f};
                card.xform.rotation = engine::quat_from_rotation(facing);
                card.xform.scale = {span * 1.5f, span * 1.5f, 1.0f};
                card.mat.albedo_map = assets_.insert_texture("leaf", std::move(leaf));
                card.mat.tint = 0xFFFFFFFFu;
                card.mat.surface = {.roughness = 0.7f};
                card.mat.mode = engine::alpha_mode::mask;
                card.mat.alpha_cutoff = engine::k_default_alpha_cutoff;
                card.closed = false;   // a sheet: `cull_of` will not cull it
                objects_.push_back(card);

                // ---- Two panes of glass -------------------------------------
                //
                // OVERLAPPING IN SCREEN SPACE AND SEPARATED IN DEPTH, which is
                // the only arrangement in which "which one is in front" is a
                // question the picture can answer. Coverage 0.45 and 0.55: both
                // well away from 0 and 1, where a compositing error hides.
                //
                // Note the build ORDER — near pane first — which is exactly the
                // wrong order for blending. `--no-sort` draws them like that.
                const float along[2] = {1.6f, 0.7f};
                const float across[2] = {0.30f, 0.75f};
                const Uint32 tints[2] = {0xFF4C7FD8u, 0xFFD8574Cu};
                const float alphas[2] = {0.45f, 0.55f};
                const char* names[2] = {"glass near", "glass far"};
                for (int k = 0; k < 2; ++k)
                {
                    engine::scene_object pane;
                    pane.geometry = quad;
                    pane.name = names[k];
                    pane.xform.position = {
                        centre_.x + dir.x * span * along[k] + side.x * span * across[k],
                        centre_.y,
                        centre_.z + dir.z * span * along[k] + side.z * span * across[k]};
                    pane.xform.rotation = engine::quat_from_rotation(facing);
                    pane.xform.scale = {span * 1.6f, span * 1.9f, 1.0f};
                    pane.mat.tint = tints[k];
                    pane.mat.surface = {.roughness = 0.25f};
                    pane.mat.mode = engine::alpha_mode::blend;
                    pane.mat.alpha = alphas[k];
                    pane.closed = false;
                    objects_.push_back(pane);
                }
            }
        }

        // ---- LESSON 6.12: take the lid off ---------------------------------
        //
        // One line, and it is what makes the rest of this lesson visible. The
        // scene's materials arrive from the file at roughness ~0.5, whose
        // mirror-angle peak is 0.8676 — JUST under 1, which is exactly why this
        // course has got away without an HDR pipeline for six modules. Polish
        // them and the same shading equation returns 11.59 at roughness 0.20 and
        // 2823.99 at 0.05, every bit of which an 8-bit target stores as code 255.
        //
        // AFTER every object exists, including the ground and 6.11's glass —
        // placing it earlier would have polished the model and left the floor
        // alone, which is the sort of half-applied setting that makes a
        // measurement quietly meaningless.
        if (polish_ >= 0.0f)
        {
            for (engine::scene_object& o : objects_)
            {
                o.mat.surface.roughness = polish_;
            }

            // AND A TORUS, because a sharp highlight has to be CAUGHT. This is
            // worth more than a convenience: at roughness 0.15 the specular lobe
            // is a few degrees wide, so a scene of flat faces presents the mirror
            // angle at no pixel at all and the HDR buffer comes back with a peak
            // of 0.22 — which is how a renderer with a real clipping problem can
            // look completely fine. A torus is curved in BOTH directions, so some
            // point on it satisfies the mirror condition from every viewpoint,
            // and the highlight cannot hide.
            const engine::mesh_handle torus = assets_.insert_mesh(
                "generated:hdr torus", engine::make_torus(64, 32, 1.0f, 0.38f));
            if (torus.valid())
            {
                const float span = SDL_max(SDL_max(extent.x, extent.z), 1e-3f);
                engine::scene_object t;
                t.geometry = torus;
                t.name = "polished torus";
                t.xform.position = {centre_.x, centre_.y + span * 0.25f, centre_.z};
                t.xform.scale = {span * 0.9f, span * 0.9f, span * 0.9f};
                t.mat.tint = 0xFFF0E4C8u;
                t.mat.surface = {.roughness = polish_, .metallic = 1.0f};
                t.closed = true;
                objects_.push_back(t);
            }

            SDL_Log("  polish        : every material forced to roughness %.2f, "
                    "plus a metal torus to catch the lobe", polish_);
        }

        // ---- LESSON 6.10: one chain per DISTINCT albedo texture -------------
        //
        // Keyed by pointer rather than one per object, because two objects
        // sharing a texture must share its chain — building it twice would
        // double the memory and make the 33% claim a lie.
        if (mips_)
        {
            for (const engine::scene_object& o : objects_)
            {
                const engine::texture* img = assets_.textures().get(o.mat.albedo_map);
                if (img == nullptr || img->empty()) { continue; }
                bool seen = false;
                for (const auto& e : chain_of_) { if (e.first == img) { seen = true; break; } }
                if (seen) { continue; }
                chains_.push_back(engine::build_mips(*img));
                chain_of_.emplace_back(img, chains_.size() - 1);
            }
            std::size_t base = 0, total = 0;
            for (std::size_t i = 0; i < chains_.size(); ++i)
            {
                base += static_cast<std::size_t>(chains_[i].width())
                      * static_cast<std::size_t>(chains_[i].height());
                total += chains_[i].texels();
            }
            SDL_Log("  mipmaps       : %zu chain(s), %d levels, %zu -> %zu texels (+%.1f%%), "
                    "aniso %d, between levels %s",
                    chains_.size(), chains_.empty() ? 0 : chains_[0].levels(), base, total,
                    base == 0 ? 0.0 : 100.0 * (static_cast<double>(total) / static_cast<double>(base) - 1.0),
                    aniso_,
                    mip_filter_ == engine::filter::linear ? "trilinear" : "NEAREST (the seam)");
        }

        if (shadow_res_ > 0)
        {
            engine::shadow_settings ss;
            ss.bias = bias_;
            ss.constant_bias = constant_bias_;
            ss.pcf_radius = pcf_;
            ss.cull = shadow_cull_;

            if (cascades_ > 0)
            {
                if (!cascade_.create(cascades_, shadow_res_)) { return false; }
                cascade_.settings().count = cascade_.count();
                cascade_.settings().lambda = csm_lambda_;
                cascade_.settings().snap = csm_snap_;
                cascade_.settings().blend_fraction = csm_blend_;
                cascade_.settings().near_d = 0.1f;
                // Stop the cascades WELL SHORT of the camera's own 100 m far
                // plane. Shadows out there are worth nothing and every metre
                // spent on them makes cascade 0 coarser.
                cascade_.settings().far_d = 4.0f * distance_;
                cascade_.apply_shadow_settings(ss);
                SDL_Log("  cascades      : %d x %dx%d, lambda %.2f, snap %s, blend %.2f",
                        cascade_.count(), shadow_res_, shadow_res_,
                        static_cast<double>(csm_lambda_), csm_snap_ ? "on" : "OFF",
                        static_cast<double>(csm_blend_));
            }
            if (!shadows_.create(shadow_res_)) { return false; }
            shadows_.settings() = ss;

            SDL_Log("  shadow map    : %dx%d, bias %s, PCF %dx%d, caster cull %s",
                    shadow_res_, shadow_res_, engine::name_of(bias_),
                    2 * pcf_ + 1, 2 * pcf_ + 1,
                    (shadow_cull_ == engine::cull_mode::front) ? "FRONT"
                    : (shadow_cull_ == engine::cull_mode::back) ? "BACK" : "none");
        }

        if (shot_path_ != nullptr || bench_ > 0) { t_ = pose_; }
        jobs_ = std::make_unique<engine::job_system>(threads_);
        return true;
    }

    /// The objects the shadow pass rasterises. Everything, by default.
    ///
    /// **`--no-ground-cast` DROPS THE GROUND FROM THE MAP, AND TWO THINGS
    /// CHANGE AT ONCE.** The first is the fit: the box is sized to its contents,
    /// and a ground plane three times the model's width triples the box's side
    /// and cuts the texel density to a ninth — a 1024 map made to resolve like a
    /// 341. That is the commonest reason a shadow map looks blocky, and it costs
    /// one `subspan` to avoid.
    ///
    /// The second is more interesting and is §4.2's whole point: **the ground
    /// stops having acne.** Acne is a surface failing its own depth test, so a
    /// surface that is not IN the map cannot have it. That is a real trick and a
    /// bad general rule — it works here because this ground is one flat sheet,
    /// and it fails the moment a receiver is folded, stacked or curved enough to
    /// occlude itself.
    [[nodiscard]] std::span<const engine::scene_object> casters() const
    {
        const std::size_t n = ground_casts_ ? objects_.size()
                                            : static_cast<std::size_t>(caster_count_);
        return std::span<const engine::scene_object>(objects_.data(), n);
    }

    void on_fixed_step(float h) override
    {
        if (shot_path_ == nullptr && bench_ == 0) { t_ += h * 0.6f; }
        if (in().key_down(SDL_SCANCODE_ESCAPE)) { request_quit(); }
    }

    void on_frame(float alpha) override
    {
        (void)alpha;

        // ---- LESSON 6.14: the supersampled target ---------------------------
        //
        // Allocated on first use and only when asked, because the cost is N^2 and
        // it is the honest price of the technique: 4x4 at 320x240 is 1.22 MB of
        // colour and 4.92 MB of depth against 0.31 and 1.23 — SIXTEEN times, for
        // sixteen times the fragments.
        //
        // THE VIEWPORT SCALES AND NOTHING ELSE DOES. Same camera, same clip
        // matrix, more pixels — which is what makes this supersampling rather
        // than a different rendering.
        if (aa_.factor != aa_built_)
        {
            aa_built_ = aa_.factor;
            if (aa_.factor > 1)
            {
                const int w = k_width * aa_.factor;
                const int h = k_height * aa_.factor;
                aa_fb_ = std::make_unique<engine::framebuffer>(w, h);
                aa_depth_ = std::make_unique<engine::depth_buffer>(w, h);
                projector_ = engine::projector{
                    engine::perspective(k_fov_y,
                                        static_cast<float>(k_width) / static_cast<float>(k_height),
                                        0.1f, 100.0f),
                    engine::viewport{0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h),
                                     0.0f, 1.0f},
                    engine::near_mode::clip};
            }
            else
            {
                aa_fb_.reset();
                aa_depth_.reset();
                projector_ = engine::projector{
                    engine::perspective(k_fov_y,
                                        static_cast<float>(k_width) / static_cast<float>(k_height),
                                        0.1f, 100.0f),
                    engine::viewport{0.0f, 0.0f, static_cast<float>(k_width),
                                     static_cast<float>(k_height), 0.0f, 1.0f},
                    engine::near_mode::clip};
            }
        }

        engine::framebuffer& target = (aa_fb_ != nullptr) ? *aa_fb_ : fb();
        engine::depth_buffer& target_depth = (aa_depth_ != nullptr) ? *aa_depth_ : depth_;

        // ---- LESSON 6.15: BAKE ONCE, THEN THE SKY IS THE BACKGROUND --------
        //
        // On first use, not in the constructor: a run without `--env` should
        // not pay five seconds and 2.7 MB for maps it never reads — the same
        // bargain the HDR buffer makes below, and for the same reason.
        if (env_enabled_ && !env_.valid())
        {
            const engine::sky_settings sky;
            SDL_Log("baking environment (%dx%d source)...", env_size_, env_size_);
            const Uint64 t0 = SDL_GetTicksNS();
            env_ = engine::bake_environment(engine::make_sky_environment(env_size_, sky), 32, 6, 64, jobs_.get());
            SDL_Log("  irradiance 32^2, prefilter 6 levels, brdf lut 64^2 — %.2f s on %d thread(s)",
                    static_cast<double>(SDL_GetTicksNS() - t0) * 1.0e-9, jobs_->threads());
        }

        mark_ = SDL_GetTicksNS();   // 9.4: after the bake, which is not part of a frame

        // THE SKYBOX, ON THE CPU, AND IT IS THE SAME TEXTURE THE REFLECTIONS
        // READ. That identity is the whole honesty of the technique: a mirror
        // cannot disagree with what is behind it, because there is one sky.
        //
        // A per-pixel loop rather than a clear, and it is a REPLACEMENT for the
        // clear rather than an addition — every pixel is written, so there is
        // nothing to clear first. The ray comes from the same construction
        // `skybox.vert.hlsl` derives: forward plus the image-plane offsets.
        if (env_.valid())
        {
            draw_sky(target);
        }
        else
        {
            target.clear(k_background);
        }
        target_depth.clear();

        // ---- LESSON 6.12: the float target ---------------------------------
        //
        // Allocated on first use rather than in the constructor, because a demo
        // run without `--hdr` should not pay 6.22 MB for a buffer it never
        // touches — three times the 8-bit framebuffer, which is the honest price
        // of the whole lesson.
        //
        // IT IS CLEARED IN LINEAR LIGHT, and the conversion is the interesting
        // part: `k_background` is an authored sRGB colour and the HDR buffer
        // holds quantities of light, so the clear goes through `to_linear`.
        // Clearing it to the raw bytes would make the background 2.3x too bright
        // after the resolve re-encodes — 6.1's bug, in a new place.
        if (hdr_)
        {
            if (!hdr_fb_ || hdr_fb_->width() != fb().width()
                || hdr_fb_->height() != fb().height())
            {
                hdr_fb_ = std::make_unique<engine::hdr_buffer>(fb().width(), fb().height());
            }
            // 6.15: the sky goes into the HDR buffer as RADIANCE, untouched
            // by any transfer function — the same contract skybox.frag.hlsl
            // honours. Tonemapping it here and again at the resolve is the
            // mistake that shows up as reflections brighter than the sky they
            // reflect.
            if (env_.valid()) { draw_sky_hdr(*hdr_fb_); }
            else               { hdr_fb_->clear(engine::to_linear(k_background)); }
            tone_.exposure = engine::exposure_from_ev100(ev100_);
        }

        // The whole model spins about the world origin, so the objects keep
        // their relative placement — which is the point of not baking the node
        // transforms into the geometry.
        lap(stage::sky);

        const engine::vec3 eye = orbit_eye();
        const engine::mat4 view = engine::look_at(eye, centre_, {0.0f, 1.0f, 0.0f});

        // ---- LESSON 6.8: THE DEPTH PASS ------------------------------------
        //
        // Before the camera draws anything, the light does. Every frame, because
        // the fit depends on the scene's bounds and an animated scene moves —
        // this one does not, and re-fitting anyway is the honest default: a map
        // cached against a scene that has changed is a shadow of where things
        // used to be.
        if (cascade_.valid())
        {
            // The camera's frustum, as the fit needs it: the view matrix
            // inverted (rigid, so `rigid_inverse` is the whole inverse) plus the
            // two numbers `perspective` was built from.
            engine::camera_frustum cf;
            cf.world_from_view = engine::rigid_inverse(view);
            cf.fovy_radians = k_fov_y;
            cf.aspect = static_cast<float>(k_width) / static_cast<float>(k_height);
            cascade_.render(casters(), assets_.meshes(), lights_.key, cf,
                            &shadow_stats_);
        }
        else if (shadows_.valid())
        {
            shadows_.render(casters(), assets_.meshes(), lights_.key, &shadow_stats_);
        }

        // ---- LESSON 6.17b: THE LAMPS' DEPTH PASSES --------------------------
        //
        // Seven of them: one for the spot, six for the bulb's cube. Every frame,
        // for the reason the sun's comment gives — and for a static scene and
        // static lamps this is exactly the work a real engine caches, which the
        // GPU half of the lesson does by importing its maps into the graph.
        if (!locals_.empty() && lamp_shadows_)
        {
            local_shadows_.render(casters(), assets_.meshes(), locals_, &lamp_stats_);
        }

        // ---- LESSON 6.11: THE ORDER, DECIDED BEFORE ANYTHING IS DRAWN ------
        //
        // The first thing in this course that has to happen *before* the frame
        // rather than during it. Opaque geometry never needed it — the z-buffer
        // IS the sort, per pixel — and blending takes that away, because `over`
        // is not commutative.
        //
        // REBUILT EVERY FRAME, and cheaply: the keys are 12 bytes and there are
        // as many as there are objects, so this is a sort of a handful of small
        // records rather than of the draws themselves. `order_stats_.out_of_order`
        // then says whether it was worth doing, which for an orbiting camera and
        // static geometry is "only while the camera crosses the panes' plane".
        lap(stage::shadow);

        order_.clear();
        order_.reserve(objects_.size());
        const engine::vec3 view_axis = engine::normalised(centre_ - eye);
        for (std::size_t i = 0; i < objects_.size(); ++i)
        {
            const engine::scene_object& o = objects_[i];
            order_.push_back(engine::draw_key{
                .index = static_cast<int>(i),
                .depth = engine::view_depth(o.xform.position, eye, view_axis),
                .mode = o.mat.mode});
        }
        order_stats_ = engine::order_draws(order_);

        int drawn = 0;
        for (const engine::draw_key& key : order_)
        {
            // `--no-sort` walks the ORIGINAL order instead, which is scene order
            // — near pane first, because that is how it was built. One keystroke,
            // and the far pane tints the near one instead of the other way round.
            const engine::scene_object& obj =
                sort_blended_ ? objects_[static_cast<std::size_t>(key.index)]
                              : objects_[static_cast<std::size_t>(&key - order_.data())];

            // ---- LESSON 6.14: the shading half ------------------------------
            //
            // PER OBJECT, NOT PER PIXEL, and the approximation is worth naming
            // rather than hiding. The GPU does this per fragment with `ddx(n)` —
            // fragments are shaded in 2x2 quads (4.1) precisely so a neighbour is
            // always there to subtract. A scanline rasterizer has no neighbour,
            // so a correct CPU version would derive the gradients from the
            // triangle the way Lesson 6.10's `uv_gradients` does.
            //
            // What this does instead is estimate the normal's turn per pixel from
            // the object's PROJECTED SIZE: a closed surface sweeps its normal
            // through about a quarter turn from the centre of its silhouette to
            // the rim, so pi/2 over the radius in pixels is the average. Coarser
            // than the real thing and enough to show the effect.
            engine::scene_object shaded = obj;
            if (aa_.specular)
            {
                const float radius_px = scene_radius_px();
                if (radius_px > 0.5f)
                {
                    const float turn = 1.5707963f / radius_px;
                    shaded.mat.surface.roughness = engine::filtered_roughness(
                        obj.mat.surface.roughness,
                        engine::vec3{turn, 0.0f, 0.0f},
                        engine::vec3{0.0f, turn, 0.0f});
                }
            }

            engine::collect_triangles(triangles_, scratch_, {&shaded, 1}, assets_.meshes(),
                                      {view, eye}, projector_, lights_,
                                      engine::render_options{
                                          .cull = engine::cull_choice::back});

            // ONE RESOLVE PER DRAW, which is exactly where 6.5 said it belongs:
            // a handle is how you store a texture reference, a pointer is how
            // you read one per pixel, and `bind_albedo` is the named step
            // between them. Inside the fill loop it would be a bounds check and
            // a generation compare per fragment.
            engine::texture_binding albedo =
                engine::bind_albedo(obj.mat, assets_.textures());
            if (mips_)
            {
                // 6.10. The chain is nullable and null is the whole of "off",
                // so the unmipped path is the one every earlier lesson drew.
                for (const auto& e : chain_of_)
                {
                    if (e.first == albedo.image) { albedo.mips = &chains_[e.second]; break; }
                }
                albedo.samp.mip_filter = mip_filter_;
                albedo.samp.max_anisotropy = aniso_;
            }
            const engine::texture_binding normals =
                engine::bind_normal_map(obj.mat, assets_.textures());
            const engine::surface_bindings maps =
                engine::bind_surface_maps(obj.mat, assets_.textures());   // 6.19

            const engine::fill_style style{
                .interp = engine::interpolation::perspective,
                .shade = engine::shading::lit,
                .space = engine::blend_space::linear,
                .cull = engine::cull_of(obj.closed),
                .lights = &lights_,
                .surface = obj.mat.surface,
                .model = engine::specular_model::cook_torrance,
                .eye = eye,
                .albedo = albedo,
                .normal_map = normals,   // 6.7
                .encode = engine::encode_mode::fast,
                .traverse = engine::traversal::scanline,

                // 6.8. Null when `--shadow 0`, which is the whole of "turn the
                // feature off" — the same nullable-pointer bargain `lights` and
                // `albedo` already make, so a picture without shadows is the
                // picture this demo drew yesterday, bit for bit.
                .shadows = (!cascade_.valid() && shadows_.valid()) ? &shadows_ : nullptr,

                // 6.9. Takes priority when both are set; the view axis is what
                // selects a cascade, and it must be the AXIAL depth.
                .cascades = cascade_.valid() ? &cascade_ : nullptr,
                .view_eye = eye,
                .view_forward = engine::normalised(centre_ - eye),

                // 6.15. Null when `--env` is absent, which is the whole of
                // "turn the feature off" — the sixth nullable-pointer bargain
                // in this struct, and the one that keeps every earlier picture
                // byte-identical. It sits here rather than beside `lights`
                // for the reason the 6.11 note below gives: designators must
                // appear in DECLARATION order.
                .env = env_.valid() ? &env_ : nullptr,
                .env_intensity = env_intensity_,

                // 6.17b. An empty span and a null pointer when `--lights` is
                // absent — the seventh bargain of its kind, and the reason
                // every picture this demo drew before the lesson is unchanged.
                .local_lights = locals_,
                .local_shadows = (lamp_shadows_ && !locals_.empty()) ? &local_shadows_
                                                                     : nullptr,

                // ---- 6.11 -------------------------------------------------
                //
                // Straight off the material, because the material is where the
                // artist's intent lives (`material::mode`) and the fill is where
                // it becomes behaviour. `opacity` and `alpha_cutoff` are handed
                // over unconditionally: an opaque fill ignores both, which is
                // what keeps every earlier picture in this demo identical.
                //
                // (Designators must appear in DECLARATION order, which is why
                // they sit here beside `depth_only` rather than up beside
                // `encode` where they would read better. C++20 evaluates them in
                // declaration order regardless.)
                .transparency = obj.mat.mode,
                .opacity = obj.mat.alpha,
                .alpha_cutoff = obj.mat.alpha_cutoff,
                .blend_encoded = blend_encoded_,

                // 6.12. Null is the whole of "this fill is LDR", and it is the
                // sixth field on this struct to make that bargain. The
                // framebuffer is still passed — it supplies the dimensions —
                // and is simply never written to.
                .hdr = hdr_ ? hdr_fb_.get() : nullptr,

                // 6.19. Unbound maps and factors of one for a material that has
                // none, and then this is the fill it always was.
                .metallic_roughness = maps.metallic_roughness,
                .occlusion = maps.occlusion,
                .occlusion_strength = obj.mat.occlusion_strength,
                .emissive = obj.mat.emissive,
                .emissive_map = maps.emissive,
                .albedo_factor = obj.mat.albedo_factor,
                .normal_scale = obj.mat.normal_scale};

            lap(stage::collect);
            if (show_threads_) { draw_and_remember(target, target_depth, style); }
            else { engine::draw_triangles(target, &target_depth, triangles_, false, style, nullptr, nullptr, jobs_.get()); }
            lap(stage::draw);
            drawn += static_cast<int>(triangles_.size());
        }

        // ---- LESSON 6.12: THE RESOLVE --------------------------------------
        //
        // Exposure, curve, encode — one pass over a FINISHED image, which is the
        // structural point of the lesson. Everything above this line rendered
        // quantities of light; this is where they become codes.
        //
        // It happens after the scene and before the overlay, and that ordering is
        // a real decision rather than an accident of where it was easiest to put:
        // the debug overlay is authored in sRGB and drawn at the codes it was
        // authored in, so tonemapping it would darken text nobody asked to be
        // darkened. Module 9's editor will want exactly the same split.
        // ---- LESSON 6.14: the resolve --------------------------------------
        //
        // AFTER the scene and BEFORE the HDR resolve would be wrong, and the
        // ordering is the same argument 6.13 made about the bloom: averaging is
        // linear in LIGHT, and `framebuffer` holds sRGB codes. Here the demo
        // supersamples the 8-bit path only, so the average happens in
        // `resolve_supersampled`, which decodes, averages and encodes ONCE.
        if (aa_fb_ != nullptr)
        {
            engine::resolve_supersampled(*aa_fb_, fb(), aa_.factor, aa_encoded_);
        }

        if (hdr_ && hdr_fb_)
        {

            // LESSON 6.13. The bloom runs on the HDR buffer BEFORE the resolve,
            // because it is looking for exactly the values above 1 that 6.12 let
            // the engine keep — and after the curve those values are all in the
            // same place. `compute_bloom` sizes the pyramid itself and the
            // pyramid is a member, so this allocates on the first frame and on a
            // resize, and never again.
            //
            // THE EXPOSURE IS PASSED TO BOTH. `tone_.exposure` goes to the bright
            // pass here and to the curve inside `resolve` below; they are the
            // same field of the same struct precisely so they cannot drift.
            const engine::hdr_buffer* bloom_result = nullptr;
            if (bloom_.enabled)
            {
                engine::compute_bloom(*hdr_fb_, bloom_py_, bloom_, tone_.exposure, jobs_.get());
                bloom_result = &bloom_py_.result();
            }

            engine::resolve(*hdr_fb_, fb(), tone_, engine::encode_mode::fast,
                            bloom_result, bloom_.intensity, jobs_.get());

            if (shot_path_ != nullptr)
            {
                // Here and not above, where it was until 9.6: a millisecond in every frame, for
                // numbers that only these lines read.
                const engine::hdr_stats st = engine::measure(*hdr_fb_);
                SDL_Log("  hdr           : max channel %.4f (%.1f stops), max luminance %.4f",
                        static_cast<double>(st.max_channel),
                        static_cast<double>(SDL_log(SDL_max(st.max_channel, 1e-6f))
                                            / SDL_log(2.0)),
                        static_cast<double>(st.max_luminance));
                SDL_Log("  over the lid  : %d of %d pixels (%.2f%%) have a channel above 1 — "
                        "every one of them would be code 255 under a clamp",
                        st.over_one, st.pixels,
                        static_cast<double>(100.0f * st.over_fraction()));
                SDL_Log("  exposure      : EV100 %.3f -> x%.4f   curve %s%s   white %.2f",
                        static_cast<double>(ev100_),
                        static_cast<double>(tone_.exposure), engine::name_of(tone_.op),
                        tone_.per_channel ? "" : " (luminance only)",
                        static_cast<double>(tone_.white));
                SDL_Log("  log-average   : %.5f  (arithmetic mean %.5f — the gap is what one "
                        "specular pixel does to a mean)",
                        static_cast<double>(st.log_mean_luminance),
                        static_cast<double>(st.mean_luminance));
                if (bloom_.enabled && !bloom_py_.empty())
                {
                    SDL_Log("  bloom         : %d levels from %dx%d, %zu texels (%.2f MB as "
                            "floats), threshold %.2f knee %.2f intensity %.3f clamp %.0f",
                            bloom_py_.levels(), bloom_py_.level(0).width(),
                            bloom_py_.level(0).height(), bloom_py_.texels(),
                            static_cast<double>(bloom_py_.texels() * sizeof(engine::linear_rgb))
                                / (1024.0 * 1024.0),
                            static_cast<double>(bloom_.threshold),
                            static_cast<double>(bloom_.knee),
                            static_cast<double>(bloom_.intensity),
                            static_cast<double>(bloom_.clamp_max));
                    SDL_Log("  bloom energy  : %.1f in level 0 — the chain's gain is about the "
                            "level count, which is why `intensity` is %.3f and not %.2f",
                            engine::total_energy(bloom_py_.result()),
                            static_cast<double>(bloom_.intensity),
                            static_cast<double>(bloom_.intensity * bloom_py_.levels()));
                }
            }
        }

        if (show_threads_) { tint_by_thread(); }
        lap(stage::post);
        if (bench_ > 0 && end_of_bench_frame()) { return; }

        if (shot_path_ != nullptr)
        {
            SDL_Log("gltf_view: %zu object(s), %d triangles", objects_.size(), drawn);
            // 6.11. Printed whether or not anything is transparent, because
            // "blended: 0" is the answer that says the sort cost nothing — and a
            // counter you only see when the feature is on is a counter that
            // cannot tell you the feature is off.
            SDL_Log("  draw order    : %d opaque (%d of them masked), %d blended, "
                    "%d adjacent pair(s) out of order before sorting%s",
                    order_stats_.opaque, order_stats_.masked, order_stats_.blended,
                    order_stats_.out_of_order,
                    sort_blended_ ? "" : "  [--no-sort: the sort's result is IGNORED]");
            if (shadows_.valid() || cascade_.valid())
            {
                SDL_Log("  shadow pass  : %d caster triangles into %d texels, %.2f ms",
                        shadow_stats_.triangles, shadow_stats_.texels,
                        shadow_stats_.render_ms);

                if (cascade_.valid())
                {
                    // ONE LINE PER CASCADE, because the whole point of the
                    // lesson is that they differ — a single averaged number
                    // would hide exactly the thing worth seeing.
                    float near_d = cascade_.settings().near_d;
                    for (int i = 0; i < cascade_.count(); ++i)
                    {
                        const engine::light_camera& c = cascade_.map(i).camera();
                        const float far_d = cascade_.splits()[static_cast<std::size_t>(i)];
                        SDL_Log("  cascade %d    : [%6.2f, %6.2f] m  %.5f m/texel  "
                                "depth range %.3f",
                                i, static_cast<double>(near_d),
                                static_cast<double>(far_d),
                                static_cast<double>(c.world_per_texel),
                                static_cast<double>(c.depth_range));
                        near_d = far_d;
                    }
                }
                else
                {
                    const engine::light_camera& lc = shadows_.camera();
                    SDL_Log("  fit          : %.4f world units per texel, depth range %.3f",
                            static_cast<double>(lc.world_per_texel),
                            static_cast<double>(lc.depth_range));
                }
            }
            request_quit(engine::save_ppm(fb(), shot_path_));
        }
    }

private:
    // ---- Lesson 9.4 --------------------------------------------------------

    enum class stage
    {
        sky,
        shadow,
        collect,
        draw,
        post,
        count
    };

    /// The time since the last call goes to this stage, and into the timeline (9.6).
    void lap(stage s)
    {
        static constexpr const char* k_names[] = {"sky", "shadow", "collect", "draw", "post"};
        engine::timeline::add(k_names[static_cast<std::size_t>(s)], mark_);
        const Uint64 now = SDL_GetTicksNS();
        frame_ms_[static_cast<std::size_t>(s)] += static_cast<double>(now - mark_) * 1.0e-6;
        mark_ = now;
    }

    /// Keep the best time of each stage, since everything that is not our work only adds.
    /// Prints them after the last frame, and says whether this was it.
    bool end_of_bench_frame()
    {
        for (std::size_t s = 0; s < frame_ms_.size(); ++s)
        {
            best_ms_[s] = bench_frames_ == 0 ? frame_ms_[s] : std::min(best_ms_[s], frame_ms_[s]);
        }
        frame_ms_ = {};
        if (++bench_frames_ < bench_) { return false; }
        double all = 0.0;
        for (const double ms : best_ms_) { all += ms; }
        SDL_Log("bench: %d thread(s), %d frames, best ms: sky %.2f  shadow %.2f  collect %.2f  draw %.2f  post %.2f  all %.2f",
                jobs_->threads(), bench_, best_ms_[0], best_ms_[1], best_ms_[2], best_ms_[3], best_ms_[4], all);
        request_quit(true);
        return true;
    }

    /// `draw_triangles` in the same bands, writing down who drew each. The engine does not
    /// remember, because nothing may depend on it.
    void draw_and_remember(engine::framebuffer& target, engine::depth_buffer& depth, const engine::fill_style& style)
    {
        const int rows = engine::k_band_rows;
        std::vector<int> who(static_cast<std::size_t>((target.height() + rows - 1) / rows));
        jobs_->parallel_for(who.size(), 1, [&](std::size_t first, std::size_t last) {
            for (std::size_t b = first; b < last; ++b)
            {
                engine::fill_style band = style;
                band.first_row = static_cast<int>(b) * rows;
                band.last_row = band.first_row + rows - 1;
                engine::draw_triangles(target, &depth, triangles_, false, band);
                who[b] = engine::job_system::this_thread();
            }
        });
        // There is one loop for each object, and one picture to tint: show the biggest object's.
        if (triangles_.size() < most_triangles_) { return; }
        most_triangles_ = triangles_.size();
        band_thread_ = std::move(who);
    }

    void tint_by_thread()
    {
        constexpr std::array<Uint32, 8> k_tints{0xFF3B82F6u, 0xFFF59E0Bu, 0xFF22C55Eu, 0xFFEF4444u,
                                                0xFFA855F7u, 0xFF14B8A6u, 0xFFEC4899u, 0xFF84CC16u};
        for (int y = 0; y < fb().height(); ++y)
        {
            const std::size_t b = static_cast<std::size_t>(y * aa_.factor / engine::k_band_rows);
            if (b >= band_thread_.size()) { continue; }
            const Uint32 tint = k_tints[static_cast<std::size_t>(band_thread_[b]) % k_tints.size()];
            for (int x = 0; x < fb().width(); ++x) { fb().put_pixel(x, y, engine::blend_over(fb().pixel_at(x, y), tint, 0.45f)); }
        }
    }

    int threads_ = 0;
    bool show_threads_ = false;
    int bench_ = 0;
    int bench_frames_ = 0;
    std::unique_ptr<engine::job_system> jobs_;
    std::vector<int> band_thread_;
    std::size_t most_triangles_ = 0;
    Uint64 mark_ = 0;
    std::array<double, static_cast<std::size_t>(stage::count)> frame_ms_{};
    std::array<double, static_cast<std::size_t>(stage::count)> best_ms_{};

    /// A slow orbit at the fitted distance, looking at the model's own centre.
    /// A still frame is therefore reproducible and a live one shows every side.
    // ---- LESSON 6.15: the sky, per pixel -----------------------------------
    //
    // `skybox.vert.hlsl`'s derivation, on the CPU and in one function instead of
    // two shader stages. A pixel at normalised device coordinates (nx, ny) sees
    // through `forward + nx * right + ny * up`, with `right` and `up` already
    // scaled by the image plane's half-extents at unit distance:
    // `tan(fov_y/2)` vertically and `aspect * tan(fov_y/2)` horizontally.
    //
    // TEMPLATED OVER THE TARGET because the two callers want the same geometry
    // and different colour handling — a `framebuffer` takes encoded bytes, an
    // `hdr_buffer` takes radiance — and writing it twice would be two places for
    // the ray construction to drift.
    template <typename Target, typename Write>
    void draw_sky_into(Target& target, Write write) const
    {
        const engine::vec3 eye = orbit_eye();
        const engine::vec3 forward = engine::normalised(centre_ - eye);
        const engine::vec3 world_up{0.0f, 1.0f, 0.0f};

        // `cross(forward, up)` and not `cross(up, forward)`: conventions §2 is
        // right-handed with -Z forward, and the camera's right is the first of
        // those. Getting it the other way round mirrors the sky left to right —
        // which, on a sky with no writing in it, is very nearly invisible, and
        // is the same class of mistake `verify_615` §A measures in the cube's
        // own face table.
        const engine::vec3 right = engine::normalised(engine::cross(forward, world_up));
        const engine::vec3 up = engine::cross(right, forward);

        const float half_h = SDL_tanf(0.5f * k_fov_y);
        const float aspect = static_cast<float>(target.width())
                           / static_cast<float>(target.height());
        const float half_w = half_h * aspect;

        // LESSON 9.4. A row is a piece of work: `write` touches pixel (x, y) and nothing else.
        engine::parallel_each(jobs_.get(), target.height(), 8, [&](int y) {
            // +0.5 for the pixel CENTRE, and the y flip because NDC's +y is up
            // while a framebuffer's rows run down (conventions §6).
            const float ny = 1.0f - 2.0f * (y + 0.5f) / target.height();
            for (int x = 0; x < target.width(); ++x)
            {
                const float nx = 2.0f * (x + 0.5f) / target.width() - 1.0f;
                const engine::vec3 ray = forward + right * (nx * half_w)
                                                 + up * (ny * half_h);
                write(target, x, y, env_.radiance.sample(engine::normalised(ray), 0));
            }
        });
    }

    void draw_sky(engine::framebuffer& target) const
    {
        // THE ONE PLACE THIS PATH HAS TO TONEMAP, and it is not a choice: an
        // 8-bit framebuffer holds sRGB codes, so the radiance has to be
        // compressed and encoded here. Without `--hdr` there is no later pass
        // to do it, and clamping instead of tonemapping would turn the whole
        // sky white wherever the sun is — 6.12's subject, arriving as a
        // consequence rather than a demonstration.
        engine::tonemap_settings local = tone_;
        draw_sky_into(target, [&](engine::framebuffer& fbuf, int x, int y,
                                  engine::linear_rgb c) {
            fbuf.put_pixel(x, y, engine::to_encoded(engine::apply_tonemap(c, local),
                                                    engine::encode_mode::fast));
        });
    }

    void draw_sky_hdr(engine::hdr_buffer& target) const
    {
        // NO TONEMAP HERE. The float target holds quantities of light and the
        // post stack converts the finished image once, over everything —
        // exactly the contract `skybox.frag.hlsl` documents on the GPU side.
        draw_sky_into(target, [](engine::hdr_buffer& buf, int x, int y,
                                 engine::linear_rgb c) {
            buf.put_pixel(x, y, c);
        });
    }

    [[nodiscard]] engine::vec3 orbit_eye() const
    {
        return {centre_.x + distance_ * 0.86f * SDL_cosf(t_),
                centre_.y + distance_ * 0.42f,
                centre_.z + distance_ * 0.86f * SDL_sinf(t_)};
    }

    const char* shot_path_ = nullptr;
    const char* model_name_ = "shapes.glb";
    float t_ = 0.0f;
    float pose_ = 3.0f;   ///< the orbit angle a --shot freezes at
    int bump_cells_ = 6;  ///< 6.7: cells across the generated normal map; 0 = off

    // ---- Lesson 6.8 --------------------------------------------------------
    int shadow_res_ = 1024;        ///< the map's side in texels; 0 = no shadows
    int cascades_ = 0;          // 6.9: 0 = 6.8's single map
    bool mips_ = false;         // 6.10

    /// Maps taken away by `--without`. Lesson 6.19.
    struct
    {
        bool mr = false;
        bool occlusion = false;
        bool emissive = false;
        bool normal = false;
        bool factors = false;
    } without_;
    bool hdr_ = false;                       ///< 6.12: render into a float buffer
    float ev100_ = engine::k_reference_ev100;///< 6.12: the exposure, as an EV
    float polish_ = -1.0f;                   ///< 6.12: override every roughness
    engine::tonemap_settings tone_{};        ///< 6.12: curve, white point, per-channel
    std::unique_ptr<engine::hdr_buffer> hdr_fb_;   ///< 6.12: allocated on first use
    engine::bloom_settings bloom_{};         ///< 6.13: threshold, knee, intensity
    engine::bloom_pyramid bloom_py_;         ///< 6.13: allocated once, reused every frame
    bool alpha_demo_ = false;      ///< 6.11: build the glass and the leaf card
    bool sort_blended_ = true;     ///< 6.11: --no-sort makes the failure reachable
    bool blend_encoded_ = false;   ///< 6.11: composite on stored bytes, wrongly
    std::vector<engine::draw_key> order_;   ///< 6.11: rebuilt every frame
    engine::order_report order_stats_{};    ///< 6.11: what the sort was worth
    int floor_tex_ = 0;         // checker side, 0 = untextured ground
    int aniso_ = 1;
    engine::filter mip_filter_ = engine::filter::linear;
    std::vector<engine::mip_chain> chains_;
    std::vector<std::pair<const engine::texture*, std::size_t>> chain_of_;
    float csm_lambda_ = 0.5f;   // uniform <-> logarithmic blend
    float csm_blend_ = 0.0f;    // 0 shows the seam, which is the point
    bool csm_snap_ = true;
    int pcf_ = 1;                  ///< kernel radius: 0 = one tap, 1 = 3x3
    int caster_count_ = 0;         ///< objects_ before the ground was appended
    bool ground_ = true;
    bool ground_casts_ = true;    ///< is the ground in the map? See casters().
    float constant_bias_ = 0.0f;
    engine::shadow_bias bias_ = engine::shadow_bias::slope_scaled;

    // ---- Lesson 6.17b ------------------------------------------------------
    bool lamps_ = false;                        ///< --lights: a point and a spot
    bool lamp_shadows_ = true;                  ///< --lamp-shadows 0 drops their maps
    std::vector<engine::local_light> locals_;   ///< the fill borrows these as a span
    engine::local_shadow_set local_shadows_;    ///< 1 spot map + 6 cube faces
    engine::shadow_stats lamp_stats_{};
    engine::cull_mode shadow_cull_ = engine::cull_mode::none;
    engine::shadow_map shadows_;
    engine::cascaded_shadow_map cascade_;   // 6.9
    engine::shadow_stats shadow_stats_;

    static constexpr float k_fov_y = 50.0f * 3.14159265f / 180.0f;

    engine::asset_store assets_;
    std::vector<engine::scene_object> objects_;
    engine::lighting lights_;

    // ---- Lesson 6.15 --------------------------------------------------------
    //
    // Baked once, on first use, because the bake is SECONDS and not
    // milliseconds: the irradiance convolution alone is 6 x 32^2 output texels
    // each integrating 6 x 128^2 input texels, which is 6.0e8 cosine
    // evaluations. That is the right cost for an offline step and the wrong one
    // for a frame, which is the whole reason the technique precomputes.
    bool env_enabled_ = false;
    int env_size_ = 128;
    float env_intensity_ = 1.0f;
    engine::environment env_{};

    /// World-space bounds of everything loaded, and what the camera derives from
    /// them.
    ///
    /// **LESSON 6.8 REPLACED TWO LOOSE `vec3` WITH ONE `aabb`**, and the reason
    /// is not tidiness: the shadow map needs exactly this quantity to fit its
    /// orthographic box, so the pattern acquired its third caller and moved into
    /// the engine (`math/bounds.hpp`). The inside-out default that used to be
    /// spelled `1e30f` here by hand is now the type's own, which is what removes
    /// the first-vertex special case.
    engine::aabb bounds_;
    engine::vec3 centre_{};
    float distance_ = 4.0f;

    // LESSON 6.14. The projector is no longer `const`, because supersampling
    // changes the VIEWPORT and nothing else: the same camera, the same clip
    // matrix, more pixels. That is worth noticing — supersampling is not a
    // different projection, it is the same projection sampled more densely, which
    // is exactly why it fixes aliasing and why it costs N^2.
    engine::projector projector_{
        engine::perspective(k_fov_y,
                            static_cast<float>(k_width) / static_cast<float>(k_height),
                            0.1f, 100.0f),
        engine::viewport{0.0f, 0.0f, static_cast<float>(k_width),
                         static_cast<float>(k_height), 0.0f, 1.0f},
        engine::near_mode::clip};

    /// How many pixels the SCENE's bounding sphere spans, as a radius.
    ///
    /// Used only for the specular-AA estimate above, and deliberately crude: it
    /// is one number for the whole scene, derived from the bounds the demo
    /// already tracks for framing. A real implementation is per fragment and the
    /// lesson says so in as many words.
    [[nodiscard]] float scene_radius_px() const
    {
        const engine::vec3 ext = (bounds_.max - bounds_.min) * 0.5f;
        const float r = engine::length(ext);
        if (!(r > 0.0f) || !(distance_ > 1e-4f)) { return 0.0f; }

        // The half-angle the sphere subtends, over the angle one pixel subtends.
        const float half_angle = std::atan(r / distance_);
        const float per_pixel = k_fov_y / static_cast<float>(k_height * aa_.factor);
        return half_angle / per_pixel;
    }

    engine::aa_settings aa_{};              ///< 6.14: factor and the specular flag
    bool aa_encoded_ = false;               ///< 6.14: the wrong resolve, selectable
    int aa_built_ = 0;                      ///< the factor the buffers were built at
    std::unique_ptr<engine::framebuffer> aa_fb_;    ///< the supersampled target
    std::unique_ptr<engine::depth_buffer> aa_depth_;

    engine::depth_buffer depth_{k_width, k_height};

    std::vector<engine::raster_triangle> triangles_;
    engine::projection_scratch scratch_;
};

}   // namespace

ENGINE_MAIN(gltf_app)
