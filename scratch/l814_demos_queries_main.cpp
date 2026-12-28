// demos/queries/main.cpp — a level made of triangles, and the questions a game asks it.
//
// Lesson 8.14. Every physics demo before this one built its world out of boxes. This
// one loads a courtyard from Blender (assets/courtyard.glb, authored by
// scratch/make_level.py), builds a `mesh_collider` over its twelve thousand
// triangles, and lets 8.13's character walk about on it.
//
// WHAT TO WATCH FOR, IN ORDER.
//
//   [1] COURTYARD. Walk with [W][A][S][D], turn with the arrows, or press [O] for
//     the autopilot: up the stairs, over the landing, down the ramp, into the house.
//     Everything on screen is asking the level something, every frame:
//       the CAMERA is on the end of a shape cast — a 20 cm ball pushed back from the
//         character's head — so that it never ends up inside a wall. [B] cuts the
//         boom, and in the house the camera is somewhere in the masonry;
//       the SENTRY on the roof has a line of sight, one ray: green when it sees you,
//         red when it does not, stopping where it was stopped;
//       [L] is a FAN of forty-eight rays, each drawn to its hit, with the normal;
//       the MOUSE is a ray through the cursor. Hold the left button over a crate to
//         shove it; the panel names what is under the cursor, triangle and all.
//     [G] drops a crate in front of you. Crates rest on the mesh through
//     `collide_mesh`, on 8.10's solver.
//   [2] THE SAME VIEW, MADE OF RAYS. No rasterizer: one raycast per pixel of a
//     quarter-size picture, thirty-two thousand a frame, and each pixel is the normal
//     that came back. It is the same picture, which is a good test of both. [H] shows
//     what each pixel COST: the number of tree boxes its ray opened.
//   [3] SEAMS. Six frictionless crates a side, pushed across the same flat floor of
//     one-metre squares. On the left the narrow phase is believed, and the seams stop
//     them. On the right its normals are clamped to what the surface can really do.
//
//   [1]..[3] scenes   [O] autopilot   [B] boom   [L] fan   [G] crate   [H] heat
//   [Space] jump      [Shift] run     [R] reset  [Esc] quit
//
//     cmake --build build --target queries
//     ./build/demos/queries
//     ./build/demos/queries --scene 1 --auto --t 5 --shot out.ppm
//     ./build/demos/queries --scene 2 --auto --t 5 --shot out.ppm

#include <engine/asset/search_path.hpp>
#include <engine/core/log.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/debug_draw.hpp>
#include <engine/gfx/debug_lines.hpp>
#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/projector.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/gfx/scene.hpp>
#include <engine/gfx/soft_renderer.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/quat.hpp>
#include <engine/math/ray.hpp>
#include <engine/math/vec3.hpp>
#include <engine/phys/character.hpp>
#include <engine/phys/mesh_collider.hpp>
#include <engine/phys/query.hpp>
#include <engine/phys/rigid_body.hpp>
#include <engine/phys/shape.hpp>
#include <engine/phys/solver.hpp>
#include <engine/platform/app.hpp>
#include <engine/platform/main.hpp>
#include <engine/ui/debug_ui.hpp>

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace {

using engine::quat;
using engine::ray;
using engine::vec3;
using namespace engine::phys;

constexpr int k_width = 960;
constexpr int k_height = 540;
constexpr int k_ray_scale = 4;          // scene [2]: one ray per 4 × 4 block

/// This demo's own log category, in the range Lesson 5.3 reserved for programs.
constexpr int log_demo = 74;

constexpr float k_g = 9.81f;
constexpr float k_fovy = 1.0f;          // radians
constexpr float k_boom = 4.5f;          // metres of camera boom
constexpr float k_eye_up = 0.55f;       // the character's eye, above its centre

constexpr Uint32 k_sky       = engine::pack_argb(30, 36, 48);
constexpr Uint32 k_level     = engine::pack_argb(168, 164, 154);
constexpr Uint32 k_floor     = engine::pack_argb(120, 124, 134);
constexpr Uint32 k_crate     = engine::pack_argb(196, 142, 84);
constexpr Uint32 k_picked    = engine::pack_argb(250, 214, 120);
constexpr Uint32 k_asleep    = engine::pack_argb(130, 104, 74);
constexpr Uint32 k_bad       = engine::pack_argb(214, 96, 84);
constexpr Uint32 k_good      = engine::pack_argb(112, 178, 122);
constexpr Uint32 k_grounded  = engine::pack_argb(255, 176, 96);
constexpr Uint32 k_airborne  = engine::pack_argb(120, 190, 250);
constexpr Uint32 k_seen      = engine::pack_argb(96, 220, 120);
constexpr Uint32 k_hidden    = engine::pack_argb(240, 80, 70);
constexpr Uint32 k_fan       = engine::pack_argb(96, 150, 220);
constexpr Uint32 k_normal    = engine::pack_argb(255, 226, 120);

enum class scene
{
    courtyard,
    rays,
    seams
};

const char* name_of(scene s)
{
    switch (s)
    {
    case scene::courtyard: return "courtyard";
    case scene::rays:      return "made of rays";
    case scene::seams:     return "seams";
    }
    return "?";
}

/// Where the camera is and which way it faces: enough to project with, and enough to
/// go back from a pixel to a ray.
struct view_point
{
    vec3 eye{};
    vec3 forward{0.0f, 0.0f, -1.0f};
    vec3 right{1.0f, 0.0f, 0.0f};
    vec3 up{0.0f, 1.0f, 0.0f};

    void aim(vec3 from, vec3 at)
    {
        eye = from;
        forward = engine::normalised(at - from);
        right = engine::normalised(engine::cross(forward, vec3{0.0f, 1.0f, 0.0f}));
        up = engine::cross(right, forward);
    }
    [[nodiscard]] ray through(float px, float py, float range) const
    {
        const float x = 2.0f * px / static_cast<float>(k_width) - 1.0f;
        const float y = 1.0f - 2.0f * py / static_cast<float>(k_height);
        return engine::ray_through(eye, forward, right, up, k_fovy,
                                   static_cast<float>(k_width) / static_cast<float>(k_height), x, y, range);
    }
};

class queries_app final : public engine::app
{
public:
    [[nodiscard]] engine::app_config configure(int argc, char** argv) override
    {
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view arg{argv[i]};
            if (arg == "--shot" && i + 1 < argc) { shot_path_ = argv[++i]; }
            else if (arg == "--t" && i + 1 < argc) { shot_at_ = static_cast<float>(std::atof(argv[++i])); }
            else if (arg == "--scene" && i + 1 < argc)
            {
                scene_ = static_cast<scene>(std::clamp(std::atoi(argv[++i]) - 1, 0, 2));
            }
            else if (arg == "--auto") { autopilot_ = true; }
            else if (arg == "--no-boom") { boom_ = false; }
            else if (arg == "--fan") { fan_ = true; }
            else if (arg == "--heat") { heat_ = true; }
        }
        return {.title = "queries — what a game asks a level",
                .draw_to = (shot_path_ != nullptr) ? engine::surface::headless : engine::surface::renderer,
                .fb_width = k_width,
                .fb_height = k_height};
    }

    bool on_start() override
    {
        if (!load_level()) { return false; }
        cube_ = meshes_.insert(engine::to_mesh_data(engine::cube_mesh()));
        build_seam_floor();

        lights_.key.direction = engine::normalised(vec3{-0.45f, -0.80f, -0.40f});
        lights_.key.colour = {1.0f, 0.97f, 0.90f};
        lights_.key.irradiance = engine::k_reference_irradiance;
        lights_.ambient = {0.20f, 0.22f, 0.28f};

        reset_scene();
        return ui_.start(window(), renderer()) || shot_path_ != nullptr;
    }

    void on_event(const SDL_Event& event) override
    {
        (void)ui_.handle_event(event);
        if (event.type != SDL_EVENT_KEY_DOWN) { return; }
        switch (event.key.scancode)
        {
        case SDL_SCANCODE_ESCAPE: request_quit(); break;
        case SDL_SCANCODE_1: if (scene_ == scene::seams) { scene_ = scene::courtyard; reset_scene(); } scene_ = scene::courtyard; break;
        case SDL_SCANCODE_2: if (scene_ == scene::seams) { scene_ = scene::rays; reset_scene(); } scene_ = scene::rays; break;
        case SDL_SCANCODE_3: scene_ = scene::seams; reset_scene(); break;
        case SDL_SCANCODE_O: autopilot_ = !autopilot_; break;
        case SDL_SCANCODE_B: boom_ = !boom_; break;
        case SDL_SCANCODE_L: fan_ = !fan_; break;
        case SDL_SCANCODE_H: heat_ = !heat_; break;
        case SDL_SCANCODE_G: drop_crate(); break;
        case SDL_SCANCODE_R: reset_scene(); break;
        case SDL_SCANCODE_SPACE: jump_ = true; break;
        default: break;
        }
    }

    void on_input() override { ui_.begin_frame(); }

    void on_fixed_step(float h) override
    {
        t_ += h;
        if (scene_ == scene::seams) { step_seams(h); }
        else { step_courtyard(h); }
        jump_ = false;
    }

    void on_frame(float alpha) override
    {
        (void)alpha;
        // A headless run wants one picture. Nothing drawn feeds back into the
        // simulation, so the frames on the way there need not be drawn.
        if (shot_path_ != nullptr && t_ < shot_at_) { return; }

        fb().clear(k_sky);
        depth_.clear();
        debug_.clear();
        place_camera();

        if (scene_ != scene::seams) { ask(); }
        if (scene_ == scene::rays) { draw_by_rays(); }
        else { draw_by_triangles(); }

        const engine::mat4 view = engine::look_at(view_.eye, view_.eye + view_.forward, vec3{0.0f, 1.0f, 0.0f});
        (void)engine::draw_debug_lines(fb(), view, projector(), debug_);

        if (shot_path_ != nullptr && t_ >= shot_at_) { request_quit(engine::save_ppm(fb(), shot_path_)); }
    }

    void on_overlay() override
    {
        if (ui_.running()) { panel(); }
        ui_.render();
    }

    void on_stop() override { ui_.stop(); }

private:
    // -----------------------------------------------------------------------
    // The level
    // -----------------------------------------------------------------------

    /// One file, used twice. The renderer gets each mesh with the normals the artist
    /// chose; the collider gets every triangle in one list, in world space, and does
    /// its own welding, because the renderer's vertices are split.
    bool load_level()
    {
        const engine::resolved_path where = engine::search_path::standard().resolve("courtyard.glb");
        if (!where.ok())
        {
            SDL_Log("queries: 'courtyard.glb' not found beside the executable");
            return false;
        }
        engine::gltf_scene_data file;
        const engine::gltf_report r = engine::load_gltf(where.path.c_str(), file);
        if (!r.ok())
        {
            SDL_Log("queries: %s: %s", where.path.c_str(), engine::name_of(r.status));
            return false;
        }

        std::vector<vec3> vertices;
        std::vector<std::uint32_t> indices;
        for (const engine::gltf_primitive& p : file.primitives)
        {
            engine::mesh_data baked = p.geometry;
            const engine::mat3 turn = engine::normal_matrix(p.world_from_local);
            const auto base = static_cast<std::uint32_t>(vertices.size());
            for (vec3& v : baked.vertices)
            {
                const engine::vec4 w = p.world_from_local * engine::point(v);
                v = {w.x, w.y, w.z};
                vertices.push_back(v);
            }
            for (vec3& n : baked.normals) { n = engine::normalised(turn * n); }
            for (const std::uint16_t i : baked.indices) { indices.push_back(base + i); }
            level_meshes_.push_back(meshes_.insert(std::move(baked)));
        }

        report_ = level_.build(vertices, std::span<const std::uint32_t>{indices});
        ENGINE_LOG_INFO(log_demo, "courtyard: %d triangles (%d dropped), %d of %d vertices distinct, %d open edges, %d tangled",
                        report_.triangles, report_.degenerate, report_.positions, report_.vertices, report_.open_edges,
                        report_.tangled_edges);
        return true;
    }

    void build_seam_floor()
    {
        // One-metre squares, two triangles each, front up.
        std::vector<vec3> v;
        std::vector<std::uint32_t> i;
        constexpr std::uint32_t nx = 14;
        constexpr std::uint32_t nz = 16;
        for (std::uint32_t z = 0; z <= nz; ++z)
        {
            for (std::uint32_t x = 0; x <= nx; ++x) { v.push_back({static_cast<float>(x) - 3.0f, 0.0f, static_cast<float>(z) - 8.0f}); }
        }
        for (std::uint32_t z = 0; z < nz; ++z)
        {
            for (std::uint32_t x = 0; x < nx; ++x)
            {
                const std::uint32_t a = z * (nx + 1) + x;
                for (const std::uint32_t k : {a, a + nx + 1, a + nx + 2, a, a + nx + 2, a + 1}) { i.push_back(k); }
            }
        }
        (void)seams_.build(v, std::span<const std::uint32_t>{i});
    }

    // -----------------------------------------------------------------------
    // Scenes
    // -----------------------------------------------------------------------

    std::uint32_t add(const rigid_body& b, const shape& s)
    {
        world_.add(b);
        shapes_.push_back(s);
        return static_cast<std::uint32_t>(shapes_.size() - 1);
    }

    std::uint32_t add_crate(vec3 at, float half, float mass, quat q = quat{})
    {
        rigid_body b = make_box(at, mass, vec3{half, half, half});
        b.orientation = q;
        return add(b, box_shape(vec3{half, half, half}));
    }

    void reset_scene()
    {
        t_ = 0.0f;
        world_.clear();
        shapes_.clear();
        cache_.clear();
        solver_.clear();
        player_ = {};
        velocity_ = {};
        waypoint_ = 0;
        picked_ = {};

        // The mesh's body comes first and has no shape of its own: it is what the
        // solver pushes against and what a hit names.
        (void)add(make_fixed(vec3{}), no_shape());
        statics_ = {static_mesh{scene_ == scene::seams ? &seams_ : &level_, 0}};

        if (scene_ == scene::seams)
        {
            for (int k = 0; k < 12; ++k)
            {
                // Six a side, the same six: x apart by an odd fraction of a step, so that
                // each meets the seams at its own phase, and settled a little into the
                // floor, where 8.10's slop leaves a crate.
                const int lane = k % 6;
                const float side = k < 6 ? -1.0f : 1.0f;
                const std::uint32_t i = add_crate(vec3{-2.2f + 0.043f * static_cast<float>(lane), 0.3455f,
                                                       side * (1.4f + 1.05f * static_cast<float>(lane))},
                                                  0.35f, 20.0f);
                body(i).state.velocity = vec3{2.0f, 0.0f, 0.0f};
                body(i).allow_sleep = false;
            }
        }
        else
        {
            player_.position = vec3{0.0f, 0.1f + foot(), 3.0f};
            player_.grounded = true;
            proxy_ = add(make_kinematic(player_.position, vec3{}), capsule_shape(cfg_.radius, cfg_.half_height));
            for (int k = 0; k < 6; ++k)
            {
                (void)add_crate(vec3{-1.2f + 0.75f * static_cast<float>(k % 3), 0.45f + 0.75f * static_cast<float>(k / 3), -0.6f},
                                0.35f, 20.0f);
            }
            yaw_ = 0.0f;
        }
        index_bodies();
    }

    [[nodiscard]] rigid_body& body(std::uint32_t i) { return world_.bodies()[i]; }
    [[nodiscard]] float foot() const { return cfg_.skin + cfg_.radius + cfg_.half_height; }
    [[nodiscard]] vec3 head() const { return player_.position + vec3{0.0f, k_eye_up, 0.0f}; }

    void drop_crate()
    {
        if (scene_ == scene::seams) { return; }
        const vec3 ahead{std::sin(yaw_), 0.0f, -std::cos(yaw_)};
        (void)add_crate(player_.position + ahead * 1.6f + vec3{0.0f, 1.2f, 0.0f}, 0.35f, 20.0f, engine::quat_y(yaw_ + 0.3f));
        index_bodies();
    }

    // -----------------------------------------------------------------------
    // The step
    // -----------------------------------------------------------------------

    /// The bodies, as the queries and the next step's broadphase will both see them.
    /// Called at the END of a step: see `query.hpp`.
    void index_bodies()
    {
        proxies_.clear();
        const auto bodies = world_.bodies();
        for (std::size_t i = 0; i < bodies.size(); ++i)
        {
            proxies_.push_back(proxy{bounds_of(shapes_[i], bodies[i].state.position, bodies[i].orientation),
                                     static_cast<std::uint32_t>(i)});
        }
        broadphase_config cfg;
        cfg.cell_size = 1.0f;
        grid_.build(proxies_, cfg);
    }

    [[nodiscard]] query_world world_view() const
    {
        return {world_.bodies(), shapes_, statics_, &grid_, 0.0f};
    }

    struct pair_contact
    {
        std::uint32_t a = 0;
        std::uint32_t b = 0;
        std::uint64_t key = 0;
        contact_manifold manifold{};
    };

    /// 8.10's pipeline, with the level in it. `believe` is scene [3]'s left lane:
    /// bodies for which the narrow phase's normals are taken as they come.
    void physics_step(float h, float friction, bool (*believe)(std::uint32_t))
    {
        world_.integrate_velocities(h);
        const auto bodies = world_.bodies();
        contacts_.clear();
        cache_.begin_frame();

        // Body against body: the pairs of the grid built at the end of the last step.
        // Nothing has moved since.
        for (const broadphase_pair& p : grid_.pairs())
        {
            if (bodies[p.a].kind != body_kind::dynamic && bodies[p.b].kind != body_kind::dynamic) { continue; }
            const placed_shape x = place(shapes_[p.a], bodies[p.a].state.position, bodies[p.a].orientation);
            const placed_shape y = place(shapes_[p.b], bodies[p.b].state.position, bodies[p.b].orientation);
            contact_manifold m = collide_manifold(x.view(), y.view());
            if (m.count > 0) { contacts_.push_back({p.a, p.b, pair_key(p.a, p.b), m}); }
        }

        // Body against level: every triangle it is touching, each its own manifold.
        const static_mesh& level = statics_.front();
        for (std::uint32_t i = 0; i < bodies.size(); ++i)
        {
            if (bodies[i].kind != body_kind::dynamic || bodies[i].sleeping) { continue; }
            const placed_shape s = place(shapes_[i], bodies[i].state.position, bodies[i].orientation);
            const convex view = s.view();
            mesh_contacts_.clear();
            if (believe != nullptr && believe(i)) { believed_contacts(view, *level.collider); }
            else { (void)collide_mesh(view, *level.collider, mesh_contacts_); }
            for (const mesh_contact& c : mesh_contacts_)
            {
                contacts_.push_back({i, level.body, mesh_pair_key(i, level.body, c.triangle), c.manifold});
            }
        }

        for (pair_contact& c : contacts_)
        {
            if (const contact_manifold* old = cache_.find(c.key)) { (void)carry_impulses(c.manifold, *old); }
        }
        solver_.begin(world_.bodies());
        for (pair_contact& c : contacts_) { solver_.add(c.a, c.b, c.manifold, contact_material{0.0f, friction}); }
        solver_config cfg;
        cfg.restitution_bias = world_.gravity() * h;
        cfg.friction = friction > 0.0f ? friction_model::cone : friction_model::none;
        (void)solver_.solve(h, cfg);
        for (const pair_contact& c : contacts_) { cache_.store(c.key, c.manifold); }
        cache_.end_frame();

        world_.integrate_positions(h);
        index_bodies();
    }

    /// What `collide_mesh` would be without `clamp_normal`. One-sided, like it, so that
    /// the seams are the only difference between the lanes.
    void believed_contacts(const convex& view, const mesh_collider& mesh)
    {
        mesh.for_each_in(bounds_of(view), [&](std::uint32_t slot) {
            if (engine::dot(view.origin - mesh.face(slot).a, mesh.normal(slot)) <= 0.0f) { return; }
            const convex tri = as_convex(mesh.face(slot));
            const separation s = collide(view, tri);
            if (!s.hit()) { return; }
            mesh_contact c;
            c.manifold = build_manifold(view, tri, s.axis, s.depth);
            c.triangle = mesh.source(slot);
            if (c.manifold.count > 0) { mesh_contacts_.push_back(c); }
        });
    }

    void step_seams(float h)
    {
        physics_step(h, 0.0f, +[](std::uint32_t i) { return i <= 6; });
    }

    /// The stick: the keyboard, or a walk through the interesting parts.
    [[nodiscard]] vec3 wish()
    {
        if (autopilot_)
        {
            static constexpr vec3 path[] = {{0.0f, 0, 1.0f}, {1.0f, 0, -6.0f}, {7.0f, 0, -6.0f}, {7.0f, 0, 1.0f}, {2.0f, 0, 4.5f},
                                            {-4.0f, 0, 0.0f}, {-4.0f, 0, -5.5f}, {-4.0f, 0, 0.0f}};
            const int count = static_cast<int>(sizeof(path) / sizeof(path[0]));
            vec3 to = path[waypoint_ % count] - player_.position;
            to.y = 0.0f;
            if (engine::length(to) < 0.4f) { ++waypoint_; }
            const vec3 dir = engine::normalised(to);
            // The camera swings round to follow, the short way.
            const float want = std::atan2(dir.x, -dir.z);
            float turn = std::remainder(want - yaw_, 6.2831853f);
            yaw_ += std::clamp(turn, -0.05f, 0.05f);
            return dir * 3.0f;
        }
        const vec3 fwd{std::sin(yaw_), 0.0f, -std::cos(yaw_)};
        const vec3 right{-fwd.z, 0.0f, fwd.x};
        vec3 w{};
        if (in().key_down(SDL_SCANCODE_W)) { w += fwd; }
        if (in().key_down(SDL_SCANCODE_S)) { w -= fwd; }
        if (in().key_down(SDL_SCANCODE_D)) { w += right; }
        if (in().key_down(SDL_SCANCODE_A)) { w -= right; }
        if (in().key_down(SDL_SCANCODE_RIGHT)) { yaw_ += 0.035f; }
        if (in().key_down(SDL_SCANCODE_LEFT)) { yaw_ -= 0.035f; }
        return engine::normalised(w) * (in().key_down(SDL_SCANCODE_LSHIFT) ? 6.0f : 3.0f);
    }

    void step_courtyard(float h)
    {
        steer_proxy(body(proxy_), player_.position, h);   // 8.13 §11

        // The shove: a query's answer used by the physics. The ray under the cursor
        // named a body and a point on it; push there, along the ray.
        if (in().mouse_down(SDL_BUTTON_LEFT) && picked_.hit() && picked_.triangle == k_no_triangle && !ui_.wants_mouse())
        {
            rigid_body& b = body(picked_.body);
            wake(b);
            add_impulse_at(b, cursor_ray(1.0f).displacement * (60.0f * h), picked_.point);
        }

        physics_step(h, 0.6f, nullptr);

        const vec3 stick = wish();
        if (player_.grounded) { velocity_.y = jump_ ? jump_speed(k_g, 1.1f) : 0.0f; }
        velocity_.x = stick.x;
        velocity_.z = stick.z;
        velocity_.y -= k_g * h;

        character_world w;
        w.bodies = world_.bodies();
        w.shapes = shapes_;
        w.meshes = statics_;
        w.grid = &grid_;
        w.self = proxy_;
        w.spin = world_.spin();
        const auto t0 = std::chrono::steady_clock::now();
        last_move_ = move_character(player_, velocity_ * h, h, w, cfg_);
        move_us_ = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        if (player_.grounded && velocity_.y < 0.0f) { velocity_.y = 0.0f; }
        if (last_move_.hit_ceiling && velocity_.y > 0.0f) { velocity_.y = 0.0f; }
        // Off the edge of the world: a sheet has one.
        if (player_.position.y < -20.0f) { player_.position = vec3{0.0f, 2.0f, 3.0f}; velocity_ = {}; }
    }

    // -----------------------------------------------------------------------
    // The questions
    // -----------------------------------------------------------------------

    /// The ray under the cursor. The mouse is in WINDOW coordinates and the picture is
    /// this demo's own 960 × 540, stretched; skip the scaling and the pick is right at
    /// the top left of the window and wrong by a third at the bottom right.
    [[nodiscard]] ray cursor_ray(float range)
    {
        int w = k_width;
        int h = k_height;
        if (window() != nullptr) { SDL_GetWindowSize(window(), &w, &h); }
        return view_.through(in().mouse_x() * static_cast<float>(k_width) / static_cast<float>(std::max(1, w)),
                             in().mouse_y() * static_cast<float>(k_height) / static_cast<float>(std::max(1, h)), range);
    }

    /// The boom: push a ball back from the head and put the eye where it stops.
    void place_camera()
    {
        if (scene_ == scene::seams)
        {
            view_.aim(vec3{3.0f, 12.5f, 11.5f}, vec3{3.6f, 0.0f, 1.0f});
            return;
        }
        const vec3 back = engine::normalised(vec3{-std::sin(yaw_), 0.42f, std::cos(yaw_)});
        const engine::sphere ball{head(), 0.2f};
        cast_config cc;
        cc.skin = 0.02f;
        query_filter f;
        f.ignore = proxy_;
        const query_hit h = shapecast(world_view(), as_convex(ball), back * k_boom, cc, f);
        boom_length_ = k_boom * h.t;
        view_.aim(head() + back * (boom_ ? boom_length_ : k_boom), head() + vec3{0.0f, 0.15f, 0.0f});
    }

    void ask()
    {
        const query_world w = world_view();
        query_filter f;
        f.ignore = proxy_;

        // The sentry on the roof.
        const vec3 post{-1.2f, 4.6f, -3.0f};
        const ray sight = engine::ray_between(post, head());
        const query_hit seen = raycast(w, sight, f);
        sentry_sees_ = !seen.hit();
        debug_.line(post, sight.at(seen.t), sentry_sees_ ? k_seen : k_hidden);
        debug_.sphere(post, 0.12f, sentry_sees_ ? k_seen : k_hidden, engine::k_debug_this_frame, 10);
        debug_.line(post - vec3{0.0f, 0.9f, 0.0f}, post, sentry_sees_ ? k_seen : k_hidden);

        if (fan_)
        {
            for (int k = 0; k < 48; ++k)
            {
                const float a = 6.2831853f * static_cast<float>(k) / 48.0f;
                const ray r{player_.position, vec3{std::cos(a), 0.0f, std::sin(a)} * 9.0f};
                const query_hit h = raycast(w, r, f);
                debug_.line(r.origin + r.displacement * (0.35f / 9.0f), r.at(h.t), k_fan);
                if (h.hit()) { debug_.line(h.point, h.point + h.normal * 0.35f, k_normal); }
            }
        }

        picked_ = {};
        if (shot_path_ == nullptr && !ui_.wants_mouse())
        {
            picked_ = raycast(w, cursor_ray(60.0f), f);
            if (picked_.hit()) { debug_.line(picked_.point, picked_.point + picked_.normal * 0.4f, k_picked); }
        }

        // The character: its capsule, and the ground it stands on.
        const Uint32 c = player_.grounded ? k_grounded : k_airborne;
        const vec3 up{0.0f, cfg_.half_height, 0.0f};
        debug_.sphere(player_.position + up, cfg_.radius, c, engine::k_debug_this_frame, 20);
        debug_.sphere(player_.position - up, cfg_.radius, c, engine::k_debug_this_frame, 20);
        for (int k = 0; k < 8; ++k)
        {
            const float a = 0.7853982f * static_cast<float>(k);
            const vec3 o{cfg_.radius * std::cos(a), 0.0f, cfg_.radius * std::sin(a)};
            debug_.line(player_.position + o - up, player_.position + o + up, c);
        }
        if (player_.grounded) { debug_.line(player_.ground_point, player_.ground_point + player_.ground_normal * 0.6f, k_normal); }
    }

    // -----------------------------------------------------------------------
    // Two ways to make the picture
    // -----------------------------------------------------------------------

    [[nodiscard]] engine::projector projector() const
    {
        return {engine::perspective(k_fovy, static_cast<float>(k_width) / static_cast<float>(k_height), 0.05f, 120.0f),
                engine::viewport{0.0f, 0.0f, static_cast<float>(k_width), static_cast<float>(k_height), 0.0f, 1.0f},
                engine::near_mode::clip};
    }

    [[nodiscard]] Uint32 colour_of(std::uint32_t i) const
    {
        if (scene_ == scene::seams) { return i <= 6 ? k_bad : k_good; }
        if (picked_.hit() && picked_.body == i) { return k_picked; }
        return world_.bodies()[i].sleeping ? k_asleep : k_crate;
    }

    /// Module 3's way: for each triangle, which pixels?
    void draw_by_triangles()
    {
        objects_.clear();
        if (scene_ != scene::seams)
        {
            for (const engine::mesh_handle m : level_meshes_)
            {
                objects_.push_back({engine::transform{}, m, "level", engine::material{.tint = k_level}, true});
            }
        }
        const auto bodies = world_.bodies();
        for (std::uint32_t i = 1; i < bodies.size(); ++i)
        {
            if (shapes_[i].kind != shape_kind::box) { continue; }
            engine::transform t;
            t.position = bodies[i].state.position;
            t.rotation = bodies[i].orientation;
            t.scale = shapes_[i].half_extents * 2.0f;   // `cube_mesh` is one unit across
            objects_.push_back({t, cube_, "crate", engine::material{.tint = colour_of(i)}, true});
        }

        const engine::mat4 view = engine::look_at(view_.eye, view_.eye + view_.forward, vec3{0.0f, 1.0f, 0.0f});
        const engine::render_options opts{.cull = engine::cull_choice::back,
                                          .normals = engine::normal_source::vertex,
                                          .shading = engine::shade_eval::gouraud,
                                          .specular = engine::specular_model::none};
        engine::collect_triangles(triangles_, scratch_, objects_, meshes_, {view, view_.eye}, projector(), lights_, opts);
        const engine::fill_style style{.shade = engine::shading::vertex_colour, .cull = engine::cull_mode::back, .eye = view_.eye};
        engine::draw_triangles(fb(), &depth_, triangles_, false, style);

        if (scene_ == scene::seams)
        {
            for (std::uint32_t slot = 0; slot < seams_.size(); ++slot)
            {
                const triangle& f = seams_.face(slot);
                debug_.line(f.a, f.b, k_floor);
                debug_.line(f.b, f.c, k_floor);
                debug_.line(f.c, f.a, k_floor);
            }
        }
    }

    /// This lesson's way: for each pixel, which triangle?
    void draw_by_rays()
    {
        const query_world w = world_view();
        query_filter f;
        f.ignore = proxy_;
        const auto t0 = std::chrono::steady_clock::now();
        rays_cast_ = 0;
        long long boxes = 0;
        for (int y = 0; y < k_height; y += k_ray_scale)
        {
            for (int x = 0; x < k_width; x += k_ray_scale)
            {
                const float half = 0.5f * static_cast<float>(k_ray_scale);
                const ray r = view_.through(static_cast<float>(x) + half, static_cast<float>(y) + half, 60.0f);
                query_stats st;
                const query_hit h = raycast(w, r, f, &st);
                ++rays_cast_;
                boxes += st.mesh.boxes;

                Uint32 c = k_sky;
                if (heat_)
                {
                    // Black through red and yellow to white, a hundred boxes at the top.
                    const float k = std::clamp(static_cast<float>(st.mesh.boxes) / 100.0f, 0.0f, 1.0f) * 3.0f;
                    const auto channel = [](float v) { return static_cast<Uint8>(255.0f * std::clamp(v, 0.0f, 1.0f)); };
                    c = engine::pack_argb(channel(k), channel(k - 1.0f), channel(k - 2.0f));
                }
                else if (h.hit())
                {
                    const engine::linear_rgb base =
                        engine::to_linear(h.triangle != k_no_triangle ? k_level : colour_of(h.body));
                    const float lit = std::max(0.0f, -engine::dot(h.normal, lights_.key.direction));
                    c = engine::to_encoded(engine::linear_rgb{base.r * (lit * lights_.key.colour.r + lights_.ambient.r),
                                                              base.g * (lit * lights_.key.colour.g + lights_.ambient.g),
                                                              base.b * (lit * lights_.key.colour.b + lights_.ambient.b)});
                }
                fb().fill_rect(x, y, k_ray_scale, k_ray_scale, c);
            }
        }
        rays_ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        boxes_per_ray_ = static_cast<double>(boxes) / static_cast<double>(rays_cast_);
    }

    // -----------------------------------------------------------------------
    // Panel
    // -----------------------------------------------------------------------

    void panel()
    {
        ImGui::SetNextWindowPos(ImVec2(static_cast<float>(k_width) - 316.0f, 8.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(308.0f, 430.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("queries");
        ImGui::Text("scene: %s   t = %.2f s", name_of(scene_), static_cast<double>(t_));
        ImGui::Separator();
        if (scene_ == scene::seams)
        {
            float slow[2] = {1e9f, 1e9f};
            for (std::uint32_t i = 1; i <= 12; ++i)
            {
                const vec3 v = world_.bodies()[i].state.velocity;
                float& s = slow[i <= 6 ? 0 : 1];
                s = std::min(s, std::sqrt(v.x * v.x + v.z * v.z));
            }
            ImGui::TextWrapped("Twelve frictionless crates pushed at 2 m/s over flat ground. Nothing on this floor can stop them.");
            ImGui::Text("slowest, believed    %.3f m/s", static_cast<double>(slow[0]));
            ImGui::Text("slowest, clamped     %.3f m/s", static_cast<double>(slow[1]));
        }
        else
        {
            ImGui::Text("level                %d triangles", report_.triangles);
            ImGui::Text("vertices             %d, %d distinct", report_.vertices, report_.positions);
            ImGui::Text("bodies               %d", static_cast<int>(world_.size()));
            ImGui::Separator();
            ImGui::Text("camera boom          %s  %.2f m", boom_ ? "on " : "OFF", static_cast<double>(boom_length_));
            ImGui::Text("sentry               %s", sentry_sees_ ? "sees you" : "blocked");
            ImGui::Text("move                 %.1f us, %d casts", move_us_, last_move_.casts);
            if (picked_.hit())
            {
                ImGui::Text("under the cursor     body %u", picked_.body);
                if (picked_.triangle != k_no_triangle) { ImGui::Text("  triangle %u", picked_.triangle); }
                ImGui::Text("  %.2f m away", static_cast<double>(engine::length(picked_.point - view_.eye)));
            }
            if (scene_ == scene::rays)
            {
                ImGui::Separator();
                ImGui::Text("rays                 %d in %.1f ms", rays_cast_, rays_ms_);
                ImGui::Text("  %.0f ns each, %.1f boxes", rays_ms_ * 1e6 / std::max(1, rays_cast_), boxes_per_ray_);
            }
        }
        ImGui::Separator();
        ImGui::TextWrapped("[1] courtyard  [2] made of rays  [3] seams");
        ImGui::TextWrapped("[WASD] walk  [arrows] turn  [Shift] run  [Space] jump  [O] autopilot");
        ImGui::TextWrapped("[B] boom  [L] fan  [G] crate  [H] heat  [R] reset  [Esc] quit");
        ImGui::End();
    }

    // -----------------------------------------------------------------------
    // State
    // -----------------------------------------------------------------------

    engine::debug_ui ui_{};

    mesh_collider level_{};
    mesh_collider seams_{};
    mesh_report report_{};
    std::vector<static_mesh> statics_{};

    body_world world_{};
    std::vector<shape> shapes_{};
    std::vector<proxy> proxies_{};
    uniform_grid grid_{};
    manifold_cache cache_{};
    constraint_solver solver_{};
    std::vector<pair_contact> contacts_{};
    std::vector<mesh_contact> mesh_contacts_{};

    character player_{};
    character_config cfg_{};
    move_report last_move_{};
    vec3 velocity_{};
    std::uint32_t proxy_ = k_no_body;
    int waypoint_ = 0;
    double move_us_ = 0.0;

    view_point view_{};
    float yaw_ = 0.0f;
    float boom_length_ = k_boom;
    bool sentry_sees_ = false;
    query_hit picked_{};

    engine::mesh_pool meshes_{};
    engine::mesh_handle cube_{};
    std::vector<engine::mesh_handle> level_meshes_{};
    std::vector<engine::scene_object> objects_{};
    std::vector<engine::raster_triangle> triangles_{};
    engine::projection_scratch scratch_{};
    engine::depth_buffer depth_{k_width, k_height};
    engine::lighting lights_{};
    engine::debug_lines debug_{8192};

    int rays_cast_ = 0;
    double rays_ms_ = 0.0;
    double boxes_per_ray_ = 0.0;

    scene scene_ = scene::courtyard;
    bool autopilot_ = false;
    bool boom_ = true;
    bool fan_ = false;
    bool heat_ = false;
    bool jump_ = false;
    float t_ = 0.0f;

    const char* shot_path_ = nullptr;
    float shot_at_ = 2.0f;
};

}  // namespace

ENGINE_MAIN(queries_app)
