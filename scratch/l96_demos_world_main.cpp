// demos/world/main.cpp — everything at once.
//
//     ./build/demos/world                    a window; drag to look round
//     ./build/demos/world --shot out.ppm     one frame, no window, the same every time
//     ./build/demos/world --without sky,shadows,lamps,glass,sparks,bloom,aa,culling,instancing
//     ./build/demos/world --graph            the passes of the first frame, in the log
//     ./build/demos/world --bench 200        frames without a window, and what one costs
//     ./build/demos/world --passes           what each pass costs the card (Lesson 9.6)
//     ./build/demos/world --many 20000       so many more things, to see what gets slow
//     ./build/demos/world --shadow-size 1024 half of what it is, in each direction
//
// Lesson 9.5. For six modules every technique has had a program of its own. This one has all of
// them, and it is shorter than most: it fills a registry, and `world_renderer` draws it. There is
// no command buffer in this file, no pipeline, no shader and no texture format. It includes the
// engine's public headers and nothing else, like the game that 5.12 could not write.
#include <engine/anim/clip.hpp>
#include <engine/anim/import.hpp>
#include <engine/anim/skin.hpp>
#include <engine/asset/asset_store.hpp>
#include <engine/asset/search_path.hpp>
#include <engine/core/jobs.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/font.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/math/quat.hpp>
#include <engine/platform/app.hpp>
#include <engine/platform/main.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string_view>
#include <vector>

namespace {

using engine::material;
using engine::transform;
using engine::vec3;

constexpr int k_width = 1280;
constexpr int k_height = 720;
constexpr float k_pi = 3.14159265f;
constexpr int k_shot_steps = 150;   // two and a half seconds of world before the picture

/// This one turns, slowly.
struct spin
{
    vec3 axis{0.0f, 1.0f, 0.0f};
    float speed = 0.5f;   // radians a second
};

material paint(engine::linear_rgb colour, float roughness, float metallic = 0.0f)
{
    material m;
    m.tint = engine::to_encoded(colour);
    m.surface.roughness = roughness;
    m.surface.metallic = metallic;
    return m;
}

class world_app final : public engine::app
{
public:
    [[nodiscard]] engine::app_config configure(int argc, char* argv[]) override
    {
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view a = argv[i];
            const char* const next = i + 1 < argc ? argv[i + 1] : nullptr;
            if (a == "--graph") { log_graph_ = true; }
            else if (a == "--passes") { passes_ = true; }
            else if (a == "--shadow-size" && next != nullptr) { shadow_size_ = std::max(16, SDL_atoi(argv[++i])); }
            else if (a == "--many" && next != nullptr) { many_ = std::max(0, SDL_atoi(argv[++i])); }
            else if (a == "--shot" && next != nullptr) { shot_ = argv[++i]; }
            else if (a == "--bench" && next != nullptr) { bench_ = std::max(1, SDL_atoi(argv[++i])); }
            else if (a == "--without" && next != nullptr) { without_ = argv[++i]; }
        }
        if (passes_ && bench_ == 0) { bench_ = 1; }
        const bool window = shot_ == nullptr && bench_ == 0;
        return {.title = "The Renderer, Assembled - Lesson 9.5",
                .window_width = k_width,
                .window_height = k_height,
                .draw_to = window ? engine::surface::gpu : engine::surface::headless};
    }

    [[nodiscard]] bool on_start() override
    {
        jobs_ = std::make_unique<engine::job_system>();
        const engine::world_renderer_config config{.samples = with("aa") ? 4 : 1, .shadow_resolution = shadow_size_, .sparks = with("sparks") ? 1u << 14 : 0u, .width = k_width, .height = k_height};
        if (!view_.create(window(), config)) { return false; }

        engine::sky_settings dusk;
        dusk.zenith = {0.02f, 0.05f, 0.16f};
        dusk.horizon = {0.17f, 0.105f, 0.10f};
        dusk.ground = {0.010f, 0.010f, 0.012f};
        dusk.ground_horizon = {0.06f, 0.04f, 0.035f};
        dusk.sun_direction = {-0.55f, 0.28f, -0.60f};
        dusk.sun_radiance = {900.0f, 520.0f, 260.0f};
        if (with("sky")) { (void)view_.set_sky(dusk, jobs_.get()); }
        settings_.sun.key.direction = engine::normalised(-dusk.sun_direction);
        settings_.sun.key.colour = {1.0f, 0.80f, 0.60f};
        settings_.sun.key.irradiance = 1.9f;
        settings_.sun.ambient = {0.03f, 0.035f, 0.06f};
        settings_.tone.exposure = 1.1f;
        settings_.bloom = {.enabled = with("bloom"), .threshold = 1.2f, .intensity = 0.06f};
        settings_.shadows.strength = with("shadows") ? 1.0f : 0.0f;
        settings_.specular_aa = with("aa");
        settings_.culling = with("culling");
        settings_.instancing = with("instancing");

        load_font();
        if (!furnish()) { return false; }
        if (shot_ != nullptr || bench_ > 0)
        {
            for (int i = 0; i < k_shot_steps; ++i)
            {
                on_fixed_step(1.0f / 60.0f);
                if (i % 8 == 7) { on_frame(1.0f); }   // the sparks are simulated by the card, a few steps a frame
            }
            ready_ = true;
        }
        if (log_graph_) { view_.log_next_frame(); }
        return true;
    }

    void on_event(const SDL_Event& e) override
    {
        if (e.type == SDL_EVENT_MOUSE_MOTION && (e.motion.state & SDL_BUTTON_LMASK) != 0)
        {
            yaw_ -= 0.005f * e.motion.xrel;
            pitch_ = std::clamp(pitch_ + 0.005f * e.motion.yrel, 0.03f, 1.4f);
            looking_ = true;
        }
        if (e.type == SDL_EVENT_MOUSE_WHEEL) { distance_ = std::clamp(distance_ * (1.0f - 0.08f * e.wheel.y), 3.0f, 40.0f); }
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) { request_quit(); }
    }

    void on_fixed_step(float h) override
    {
        if (ready_) { return; }   // the picture is of one moment
        time_ += h;
        if (!looking_) { yaw_ += 0.05f * h; }
        world_.view<transform, spin>().each([&](transform& t, const spin& s) {
            t.rotation = engine::normalised(engine::quat_from_axis_angle(s.axis, s.speed * h) * t.rotation);
        });
        if (with("sparks"))
        {
            engine::emitter_settings fire;
            fire.origin = {-2.7f, 0.62f, 0.9f};
            fire.rate = 700.0f;
            fire.speed_min = 1.6f;
            fire.speed_max = 3.2f;
            fire.cone = 0.5f;
            fire.life_min = 0.8f;
            fire.life_max = 2.2f;
            fire.gravity = {0.4f, -2.0f, 0.0f};
            view_.step_sparks(fire, h);
        }
    }

    void on_frame(float alpha) override
    {
        (void)alpha;
        walk();
        *world_.get<transform>(eye_) = engine::ecs::look_along(focus_ + vec3{std::cos(yaw_) * std::cos(pitch_), std::sin(pitch_), std::sin(yaw_) * std::cos(pitch_)} * distance_, focus_, {0.0f, 1.0f, 0.0f});
        (void)tree_.rebuild_and_resolve(world_);

        write_hud();
        report_ = view_.draw(world_, assets_, settings_, &hud_);
        if (!ready_) { return; }

        if (shot_ != nullptr)
        {
            engine::framebuffer picture(1, 1);
            request_quit(view_.read_back(picture) && engine::save_ppm(picture, shot_));
        }
        else if (bench_ > 0) { bench(); }
        print_report();
    }

private:
    [[nodiscard]] bool with(std::string_view what) const { return without_.find(what) == std::string_view::npos; }

    engine::ecs::entity place(const transform& at)
    {
        const engine::ecs::entity e = world_.create();
        engine::ecs::add_hierarchy_components(world_, e, at);
        return e;
    }

    engine::ecs::entity put(engine::mesh_handle mesh, const material& m, const transform& at, bool closed = true)
    {
        const engine::ecs::entity e = place(at);
        world_.add(e, engine::renderable{.mesh = mesh, .mat = m, .closed = closed});
        return e;
    }

    /// Fill the world. This is the whole of what a level is: entities, and what they have.
    [[nodiscard]] bool furnish()
    {
        const engine::mesh_handle cube = assets_.insert_mesh("cube", engine::with_normals(engine::cube_mesh(), engine::normal_style::flat));
        const engine::mesh_handle torus = assets_.insert_mesh("torus", engine::make_torus(64, 32, 0.55f, 0.16f));
        const engine::mesh_handle pane = assets_.insert_mesh("pane", engine::with_normals(engine::quad_mesh(), engine::normal_style::flat));

        // A floor, and a hundred and twenty-one posts round it: one mesh and three materials.
        put(cube, paint({0.17f, 0.18f, 0.20f}, 0.5f), {.position = {0.0f, -0.1f, 0.0f}, .scale = {26.0f, 0.2f, 26.0f}});
        const material stone[] = {paint({0.40f, 0.40f, 0.42f}, 0.85f), paint({0.24f, 0.27f, 0.33f}, 0.8f), paint({0.36f, 0.24f, 0.18f}, 0.9f)};
        int n = 0;
        for (int z = -5; z <= 5; ++z)
        {
            for (int x = -5; x <= 5; ++x)
            {
                if (std::max(std::abs(x), std::abs(z)) < 3 || (z > 0 && std::abs(x) < 4)) { continue; }   // room to stand, and to look in
                const float height = 0.6f + 0.9f * static_cast<float>((x * 7 + z * 13) & 3);
                put(cube, stone[++n % 3], {.position = {2.2f * static_cast<float>(x), 0.5f * height, 2.2f * static_cast<float>(z)}, .scale = {0.55f, height, 0.55f}});
            }
        }

        // The lantern of 6.19 on a plinth, and a lamp inside it. The lamp hangs on the lantern.
        put(cube, stone[0], {.position = {-2.7f, 0.3f, 0.9f}, .scale = {0.8f, 0.6f, 0.8f}});
        put(cube, stone[1], {.position = {1.5f, 0.3f, 1.2f}, .scale = {1.0f, 0.6f, 1.0f}});
        const engine::model_load lantern = assets_.load_model("lantern.glb");
        if (!lantern.ok()) { return false; }
        const engine::ecs::entity light = engine::spawn_model(world_, assets_, lantern, {.position = {1.5f, 0.6f, 1.2f}, .scale = {0.8f, 0.8f, 0.8f}});
        if (with("lamps"))
        {
            world_.add(light, engine::local_light{.position = {0.0f, 0.85f, 0.0f}, .colour = {1.0f, 0.62f, 0.25f}, .intensity = 7.0f, .range = 9.0f, .casts_shadow = true, .clear = 0.45f});
            // A spot that goes round, high up.
            const engine::ecs::entity mast = place({.position = {0.0f, 5.5f, -1.0f}});
            world_.add(mast, engine::local_light{.kind = engine::local_light_kind::spot, .direction = engine::normalised(vec3{0.45f, -1.0f, 0.15f}), .colour = {0.45f, 0.65f, 1.0f}, .intensity = 70.0f, .range = 14.0f, .inner_angle = 0.22f, .outer_angle = 0.34f, .casts_shadow = true});
            world_.add(mast, spin{.speed = 0.6f});
        }

        // Metal, in three finishes, each turning about its own axis.
        for (int i = 0; i < 3; ++i)
        {
            const float at = static_cast<float>(i - 1);
            const engine::ecs::entity ring = put(torus, paint({0.95f, 0.72f, 0.38f}, 0.08f + 0.22f * static_cast<float>(i), 1.0f), {.position = {1.5f * at - 0.4f, 0.72f, -1.6f}, .rotation = engine::quat_from_axis_angle({1.0f, 0.0f, 0.0f}, 0.5f * k_pi)});
            world_.add(ring, spin{.speed = 0.7f + 0.3f * at});
        }

        // Three panes of glass, one behind the other, so that their order matters.
        if (with("glass"))
        {
            const engine::linear_rgb colours[] = {{0.9f, 0.15f, 0.10f}, {0.15f, 0.7f, 0.25f}, {0.10f, 0.25f, 0.9f}};
            for (int i = 0; i < 3; ++i)
            {
                material glass = paint(colours[i], 0.08f);
                glass.mode = engine::alpha_mode::blend;
                glass.alpha = 0.42f;
                put(pane, glass, {.position = {2.7f + 0.4f * static_cast<float>(i), 0.92f, 0.2f - 0.55f * static_cast<float>(i)}, .rotation = engine::quat_from_axis_angle({0.0f, 1.0f, 0.0f}, 0.35f), .scale = {1.5f, 1.8f, 1.0f}}, false);
            }
        }

        const engine::resolved_path body = engine::search_path::standard().resolve("mannequin.glb");
        engine::gltf_scene_data file;
        if (!body.ok() || !engine::load_gltf(body.path.c_str(), file).ok() || !engine::anim::import_rig(file, 0, {}, rig_).ok()) { return false; }
        const engine::ecs::entity walker = place({.position = {-0.5f, 0.0f, 1.6f}, .rotation = engine::quat_from_axis_angle({0.0f, 1.0f, 0.0f}, 0.5f)});
        for (std::size_t m = 0; m < rig_.meshes.size(); ++m)
        {
            skin_.push_back(assets_.insert_mesh("walker " + std::to_string(m), rig_.meshes[m].bind));
            const int from = rig_.mesh_material[m];
            const engine::gltf_material_desc desc = from >= 0 ? file.materials[static_cast<std::size_t>(from)] : engine::gltf_default_material();
            (void)engine::ecs::set_parent(world_, put(skin_.back(), {.tint = engine::to_encoded(desc.base_colour), .surface = desc.surface}, {}), walker);
        }

        // A crowd of pebbles on the floor, small enough not to change the picture much and many
        // enough to change the time (9.6).
        for (int i = 0; i < many_; ++i)
        {
            const float a = 2.39996f * static_cast<float>(i);   // the golden angle: no two in a line
            const float r = 12.0f * std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(many_));
            put(cube, stone[i % 3], {.position = {r * std::cos(a), 0.02f, r * std::sin(a)}, .scale = {0.04f, 0.04f, 0.04f}});
        }

        eye_ = place({});
        world_.add(eye_, engine::ecs::camera{.fovy = 40.0f * k_pi / 180.0f, .near_plane = 0.1f, .far_plane = 80.0f});
        (void)engine::ecs::set_active_camera(world_, eye_);
        return true;
    }

    /// Pose the character (7.6) and tell the renderer that its meshes are new.
    void walk()
    {
        if (rig_.clips.empty()) { return; }
        engine::anim::sample_at(rig_.clips[0], rig_.sk, engine::anim::wrap_time(rig_.clips[0], time_), pose_);
        engine::anim::skinning_palette(rig_.sk, pose_, posed_, palette_);
        for (std::size_t m = 0; m < skin_.size(); ++m)
        {
            engine::anim::skin_into(rig_.meshes[m], palette_, *assets_.edit_mesh(skin_[m]));
            view_.changed(skin_[m]);
        }
    }

    void load_font()
    {
        const engine::resolved_path where = engine::search_path::standard().resolve("fonts/Karla-Regular.ttf");
        engine::font_bake_options how{};
        how.pixel_height = 18.0f;
        have_font_ = where.ok() && engine::load_font(where.path.c_str(), how, font_) == engine::font_status::ok && view_.set_font(font_);
    }

    void write_hud()
    {
        int w = k_width;
        int h = k_height;
        if (window() != nullptr) { SDL_GetWindowSizeInPixels(window(), &w, &h); }
        hud_.begin(w, h);
        if (!have_font_) { return; }
        char line[160];
        SDL_snprintf(line, sizeof line, "%d of %d things in view, %d draw calls, %u triangles, %d shadow draws, %d lamps, %d passes",
                     report_.visible, report_.renderables, report_.draw_calls, report_.triangles, report_.shadow_calls, report_.lamps, report_.passes);
        hud_.text_top_left(font_, line, {16.0f, 14.0f}, 0xFFE8E8F0u);
    }

    /// The same frame again and again. The card's part includes waiting for it, as the next frame
    /// does; ours is everything before that, in this function and in `draw`.
    void bench()
    {
        const Uint64 start = SDL_GetTicksNS();
        for (int i = 0; i < bench_; ++i) { report_ = view_.draw(world_, assets_, settings_, &hud_); }
        SDL_Log("world: %d frames, %.2f ms each", bench_, static_cast<double>(SDL_GetTicksNS() - start) * 1.0e-6 / bench_);
        if (passes_) { print_passes(); }
        request_quit();
    }

    /// The best of a few frames for each pass, because the machine is doing other things as well.
    void print_passes()
    {
        std::vector<engine::world_renderer::pass_cost> best;
        for (int i = 0; i < 9; ++i)
        {
            view_.time_next_frame();
            report_ = view_.draw(world_, assets_, settings_, &hud_);
            const auto now = view_.pass_costs();
            if (best.empty()) { best.assign(now.begin(), now.end()); }
            for (std::size_t k = 0; k < std::min(best.size(), now.size()); ++k) { best[k].ms = std::min(best[k].ms, now[k].ms); }
        }
        float all = 0.0f;
        for (const auto& p : best)
        {
            SDL_Log("pass: %7.3f ms  %s", static_cast<double>(p.ms), p.name);
            all += p.ms;
        }
        SDL_Log("pass: %7.3f ms  all of them, one by one", static_cast<double>(all));
    }

    void print_report()
    {
        if (printed_) { return; }
        printed_ = true;
        SDL_Log("world: %d renderables, %d visible, %d draw calls, %u triangles; %d shadow draws, %d lamps; %d passes, %d uploads",
                report_.renderables, report_.visible, report_.draw_calls, report_.triangles, report_.shadow_calls, report_.lamps, report_.passes, report_.uploads);
    }

    std::unique_ptr<engine::job_system> jobs_;
    engine::asset_store assets_;
    engine::ecs::registry world_;
    engine::ecs::hierarchy tree_;
    engine::world_renderer view_;
    engine::frame_settings settings_;
    engine::frame_report report_;
    engine::font_atlas font_;
    engine::overlay_batch hud_;
    bool have_font_ = false;

    engine::ecs::entity eye_{};
    vec3 focus_{0.2f, 0.9f, 0.0f};
    float yaw_ = 1.32f;
    float pitch_ = 0.20f;
    float distance_ = 9.0f;
    bool looking_ = false;
    float time_ = 0.0f;

    engine::anim::imported_rig rig_;
    std::vector<engine::mesh_handle> skin_;
    std::vector<transform> pose_;
    std::vector<engine::mat4> posed_;
    std::vector<engine::mat4> palette_;

    const char* shot_ = nullptr;
    std::string_view without_;
    bool log_graph_ = false;
    int bench_ = 0;
    bool passes_ = false;
    int many_ = 0;
    int shadow_size_ = 2048;
    bool ready_ = false;
    bool printed_ = false;
};

} // namespace

ENGINE_MAIN(world_app)
