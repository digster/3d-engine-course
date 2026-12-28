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
//     ./build/demos/world --scene mine.scene another level, from where the assets are (Lesson 9.8)
//     ./build/demos/world --save out.scene   write the world down when it has been read
//     ./build/demos/world --edit             begin in the editor (Lesson 9.10)
//
// While it runs, change assets/world.scene, a model, a picture or a shader, and look (Lesson 9.9).
// Or press F1 and change it where you see it (Lesson 9.10): click on a thing, and pull at its
// arrows (9.11). W, E and R move, turn and scale; Ctrl goes in steps, Esc puts it back.
//
// Lesson 9.5. For six modules every technique has had a program of its own. This one has all of
// them, and it is shorter than most: it fills a registry, and `world_renderer` draws it. There is
// no command buffer in this file, no pipeline, no shader and no texture format. It includes the
// engine's public headers and nothing else, like the game that 5.12 could not write.
//
// Since Lesson 9.8 it does not say what stands where, either. That is in assets/world.scene, and
// here is only what a file cannot say: how things move, and who walks about.
#include <engine/anim/clip.hpp>
#include <engine/anim/import.hpp>
#include <engine/anim/skin.hpp>
#include <engine/asset/asset_store.hpp>
#include <engine/asset/search_path.hpp>
#include <engine/core/jobs.hpp>
#include <engine/core/user_files.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/font.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/math/quat.hpp>
#include <engine/platform/app.hpp>
#include <engine/platform/main.hpp>
#include <engine/scene/live_reload.hpp>
#include <engine/scene/scene_file.hpp>
#include <engine/ui/debug_ui.hpp>
#include <engine/ui/edit_session.hpp>
#include <engine/ui/world_editor.hpp>
#include <engine/ui/world_hands.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using engine::transform;
using engine::vec3;

constexpr int k_width = 1280;
constexpr int k_height = 720;
constexpr int k_shot_steps = 150;   // two and a half seconds of world before the picture

/// This one turns, slowly.
struct spin
{
    vec3 axis{0.0f, 1.0f, 0.0f};
    float speed = 0.5f;   // radians a second
};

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
            else if (a == "--scene" && next != nullptr) { scene_ = argv[++i]; }
            else if (a == "--save" && next != nullptr) { save_ = argv[++i]; }
            else if (a == "--edit") { edit_ = true; }
        }
        if (passes_ && bench_ == 0) { bench_ = 1; }
        const bool window = shot_ == nullptr && bench_ == 0;
        return {.title = "The Editor - Lesson 9.11 (F1)",
                .window_width = k_width,
                .window_height = k_height,
                .draw_to = window ? engine::surface::gpu : engine::surface::headless};
    }

    [[nodiscard]] bool on_start() override
    {
        jobs_ = std::make_unique<engine::job_system>();
        const engine::world_renderer_config config{.samples = with("aa") ? 4 : 1, .shadow_resolution = shadow_size_, .sparks = with("sparks") ? 1u << 14 : 0u, .width = k_width, .height = k_height};
        if (!view_.create(window(), config)) { return false; }

        settings_.sun.ambient = {0.03f, 0.035f, 0.06f};
        settings_.tone.exposure = 1.1f;
        settings_.bloom = {.enabled = with("bloom"), .threshold = 1.2f, .intensity = 0.06f};
        settings_.shadows.strength = with("shadows") ? 1.0f : 0.0f;
        settings_.specular_aa = with("aa");
        settings_.culling = with("culling");
        settings_.instancing = with("instancing");

        load_font();
        // Shapes that are calculated and not loaded. The level refers to them by name.
        cube_ = assets_.insert_mesh("cube", engine::with_normals(engine::cube_mesh(), engine::normal_style::flat));
        (void)assets_.insert_mesh("torus", engine::make_torus(64, 32, 0.55f, 0.16f));
        (void)assets_.insert_mesh("pane", engine::with_normals(engine::quad_mesh(), engine::normal_style::flat));
        // What a level may contain: the engine's components, and one of ours.
        engine::add_engine_components(types_);
        types_.add<spin>("spin", {engine::field<&spin::axis>("axis"), engine::field<&spin::speed>("speed")});

        session_.on_new_world = [this] { (void)settle(); };
        if (!load_level()) { return false; }
        if (save_ != nullptr && !engine::save_scene(save_, world_, assets_, types_)) { return false; }
        if (shot_ == nullptr && bench_ == 0 && live_.start()) { live_.watch(scene_, assets_); }
        if (window() != nullptr) { (void)ui_.start(window(), view_.device().handle(), view_.display_format()); }
        editor_.handles = &hands_.handles;
        edit(edit_);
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
        (void)ui_.handle_event(e);
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !ui_.wants_text())
        {
            if (e.key.scancode == SDL_SCANCODE_F1) { edit(!edit_); }
            if (e.key.scancode == SDL_SCANCODE_ESCAPE)
            {
                if (hands_.handles.dragging()) { mouse_.cancel = true; }
                else if (edit_) { edit(false); }   // out of the editor, and not out of the program
                else { request_quit(); }
            }
        }
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) { mouse_.pressed = true; }
        if (ui_.wants_mouse() || busy_) { return; }   // a hand on a panel, or on a handle, does not turn the world
        if (e.type == SDL_EVENT_MOUSE_MOTION && (e.motion.state & SDL_BUTTON_LMASK) != 0)
        {
            yaw_ -= 0.005f * e.motion.xrel;
            pitch_ = std::clamp(pitch_ + 0.005f * e.motion.yrel, 0.03f, 1.4f);
            looking_ = true;
        }
        if (e.type == SDL_EVENT_MOUSE_WHEEL) { distance_ = std::clamp(distance_ * (1.0f - 0.08f * e.wheel.y), 3.0f, 40.0f); }
    }

    void on_input() override { ui_.begin_frame(); }

    void on_fixed_step(float h) override
    {
        if (ready_ || !session_.playing()) { return; }   // the picture is of one moment, and who edits wants it to stand still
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
        look_for_changes();
        if (edit_ && ui_.running()) { editor_.draw(assets_.paths().resolve(scene_).path); }   // the world may be another one after this
        walk();
        (void)tree_.rebuild_and_resolve(world_);
        look_from_here();
        if (edit_ && ui_.running()) { take_hold(); }

        write_hud();
        ui_.send();
        report_ = view_.draw(world_, assets_, settings_, &hud_, [this](SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* pass) { ui_.record(cb, pass); }, &lines_);
        if (!ready_) { return; }

        if (shot_ != nullptr)
        {
            engine::framebuffer picture(1, 1);
            request_quit(view_.read_back(picture) && engine::save_ppm(picture, shot_));
        }
        else if (bench_ > 0) { bench(); }
        print_report();
    }

    /// Somebody has closed the window, and there is something that they have not saved. Asking is not
    /// possible any more. So keep it for them, where a program may write (Lesson 9.12).
    void on_stop() override
    {
        if (!session_.unsaved()) { return; }
        const std::string file = engine::user_file("unsaved.scene");
        if (!file.empty() && session_.save(file.c_str())) { SDL_Log("world: your changes are in %s", file.c_str()); }
    }

private:
    [[nodiscard]] bool with(std::string_view what) const { return without_.find(what) == std::string_view::npos; }

    /// Read the level into a world of its own, and move in when it is there. If it cannot be read
    /// we stay where we are: at the start that is nowhere, and later it is the level as it was.
    [[nodiscard]] bool load_level()
    {
        engine::ecs::registry fresh;
        const engine::scene_report report = engine::load_scene(scene_, fresh, assets_, types_);
        if (report.entities == 0) { return false; }
        const bool playing = session_.playing();
        world_ = std::move(fresh);
        session_.begin(report.problems);
        if (playing) { session_.play(); }
        return settle();
    }

    /// The world is new: read from the file, or as it was some steps ago. Add what is not in it.
    [[nodiscard]] bool settle()
    {
        if (!furnish()) { return false; }
        world_.view<engine::directional_light>().each([&](const engine::directional_light& sun) { settings_.sun.key = sun; });
        world_.view<engine::sky_settings>().each([&](const engine::sky_settings& sky) {
            // Baking the light of a sky takes longer than everything else here (6.15).
            if (!with("sky") || (sky_ && std::memcmp(&*sky_, &sky, sizeof sky) == 0)) { return; }
            sky_ = sky;
            (void)view_.set_sky(sky, jobs_.get());
        });
        return true;
    }

    /// The editor, or the world by itself.
    void edit(bool on)
    {
        edit_ = on && ui_.running();
        lines_.clear();
        busy_ = false;
        if (edit_) { session_.stop(); }
        else { session_.play(); }
    }

    /// The mouse in the picture: select, and pull at the handles of what is selected.
    void take_hold()
    {
        const engine::ecs::entity eye = engine::ecs::find_active_camera(world_);
        int w = k_width;
        int h = k_height;
        SDL_GetWindowSizeInPixels(window(), &w, &h);
        const engine::lens view = engine::lens_of(*world_.get<engine::ecs::world_transform>(eye), *world_.get<engine::ecs::camera>(eye), static_cast<float>(w), static_cast<float>(h));

        float x = 0.0f;
        float y = 0.0f;
        const SDL_MouseButtonFlags down = SDL_GetMouseState(&x, &y);
        const float dense = SDL_GetWindowPixelDensity(window());   // the mouse counts in the window's units, and we in pixels
        mouse_.at = {x * dense, y * dense};
        mouse_.held = (down & SDL_BUTTON_LMASK) != 0;
        mouse_.snap = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
        busy_ = hands_.update(view, mouse_, !ui_.wants_mouse());
        mouse_.pressed = false;
        mouse_.cancel = false;
        if (hands_.handles.dragging())   // or everything that hangs on it comes one frame late
        {
            (void)tree_.rebuild_and_resolve(world_);
            look_from_here();
        }

        lines_.clear();
        hands_.draw(lines_, view);
    }

    /// Turn the active camera to where the mouse has turned it. Its place in the world, and not
    /// its `transform`: that is the level's, and would be saved.
    void look_from_here()
    {
        engine::ecs::entity eye = engine::ecs::find_active_camera(world_);
        if (!eye.valid() || !world_.has<engine::ecs::world_transform>(eye))
        {
            // Somebody has removed it in the editor. We still want to see what we are doing.
            eye = world_.create();
            world_.add(eye, engine::generated{});
            engine::ecs::add_hierarchy_components(world_, eye, {});
            world_.add(eye, engine::ecs::camera{});
            (void)engine::ecs::set_active_camera(world_, eye);
        }
        const vec3 out{std::cos(yaw_) * std::cos(pitch_), std::sin(pitch_), std::sin(yaw_) * std::cos(pitch_)};
        world_.get<engine::ecs::world_transform>(eye)->matrix = engine::parent_from_local(engine::ecs::look_along(focus_ + out * distance_, focus_, {0.0f, 1.0f, 0.0f}));
    }

    /// Take out what the command line does not want, and add what no file can hold.
    [[nodiscard]] bool furnish()
    {
        if (!with("lamps")) { world_.storage<engine::local_light>().clear(); }
        if (!with("glass"))
        {
            std::vector<engine::ecs::entity> panes;
            world_.view<engine::renderable>().each([&](engine::ecs::entity e, const engine::renderable& r) {
                if (r.mat.mode == engine::alpha_mode::blend) { panes.push_back(e); }
            });
            for (const engine::ecs::entity e : panes) { (void)world_.destroy(e); }
        }

        // Somebody walks here, if the level has a place for them. Their skin is new in every frame,
        // so it is no part of a level.
        if (const engine::ecs::entity walker = engine::ecs::find_named(world_, "walker"); walker.valid() && !dress(walker)) { return false; }

        // A crowd of pebbles on the floor, small enough not to change the picture much and many
        // enough to change the time (9.6).
        for (int i = 0; i < many_; ++i)
        {
            const float a = 2.39996f * static_cast<float>(i);   // the golden angle: no two in a line
            const float r = 12.0f * std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(many_));
            engine::material stone;
            stone.tint = engine::to_encoded(i % 3 == 0 ? engine::linear_rgb{0.24f, 0.27f, 0.33f} : i % 3 == 1 ? engine::linear_rgb{0.36f, 0.24f, 0.18f}
                                                                                                              : engine::linear_rgb{0.40f, 0.40f, 0.42f});
            stone.surface.roughness = 0.85f;
            put(cube_, stone, {.position = {r * std::cos(a), 0.02f, r * std::sin(a)}, .scale = {0.04f, 0.04f, 0.04f}});
        }

        return true;
    }

    engine::ecs::entity put(engine::mesh_handle mesh, const engine::material& m, const transform& at)
    {
        const engine::ecs::entity e = world_.create();
        engine::ecs::add_hierarchy_components(world_, e, at);
        world_.add(e, engine::renderable{.mesh = mesh, .mat = m});
        world_.add(e, engine::generated{});
        return e;
    }

    /// Hang the meshes of the character on an entity.
    [[nodiscard]] bool dress(engine::ecs::entity walker)
    {
        const engine::resolved_path body = engine::search_path::standard().resolve("mannequin.glb");
        engine::gltf_scene_data file;
        if (!body.ok() || !engine::load_gltf(body.path.c_str(), file).ok() || !engine::anim::import_rig(file, 0, {}, rig_).ok()) { return false; }
        skin_.clear();
        for (std::size_t m = 0; m < rig_.meshes.size(); ++m)
        {
            skin_.push_back(assets_.insert_mesh("walker " + std::to_string(m), rig_.meshes[m].bind));
            const int from = rig_.mesh_material[m];
            const engine::gltf_material_desc desc = from >= 0 ? file.materials[static_cast<std::size_t>(from)] : engine::gltf_default_material();
            (void)engine::ecs::set_parent(world_, put(skin_.back(), {.tint = engine::to_encoded(desc.base_colour), .surface = desc.surface}, {}), walker);
        }
        return true;
    }

    /// Whatever somebody has saved since the last frame. The world is whole here: nobody is in the
    /// middle of it.
    void look_for_changes()
    {
        const engine::live_news& news = live_.update(world_, assets_, &view_);
        if (!news.any()) { return; }
        message_ = news.trouble;
        for (const std::string& name : news.assets) { message_ += name + " "; }
        if (news.shaders) { message_ += "shaders "; }
        if (!news.others.empty()) { message_ += level_changed(); }
        message_until_ = SDL_GetTicks() + (news.trouble.empty() ? 2000u : 8000u);
    }

    /// The file of the level is another one. It may have been us.
    std::string level_changed()
    {
        std::size_t size = 0;
        void* const data = SDL_LoadFile(assets_.paths().resolve(scene_).path.c_str(), &size);
        const bool ours = data != nullptr && session_.is_saved({static_cast<const char*>(data), size});
        SDL_free(data);
        if (ours) { return {}; }
        if (session_.unsaved()) { return "the file has changed, and so has the world here: save, or undo everything"; }
        return load_level() ? scene_ : "the level cannot be read; see the log";
    }

    /// Pose the character (7.6) and tell the renderer that its meshes are new.
    void walk()
    {
        if (rig_.clips.empty() || !engine::ecs::find_named(world_, "walker").valid()) { return; }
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
        if (hands_.handles.dragging() && hands_.handles.mode == engine::gizmo_mode::turn)
        {
            SDL_snprintf(line, sizeof line, "%.1f degrees", static_cast<double>(hands_.handles.turned()) * 57.2957795);
            hud_.text_top_left(font_, line, {mouse_.at.x + 18.0f, mouse_.at.y - 8.0f}, 0xFFFFD648u);
        }
        if (SDL_GetTicks() < message_until_) { hud_.text_top_left(font_, message_.c_str(), {16.0f, 40.0f}, 0xFFFFC060u); }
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

    engine::component_types types_;
    engine::live_reload live_;
    std::string message_;
    Uint64 message_until_ = 0;
    std::optional<engine::sky_settings> sky_;
    engine::mesh_handle cube_{};

    engine::debug_ui ui_;
    engine::edit_session session_{world_, assets_, types_};
    engine::world_editor editor_{world_, assets_, types_, session_};
    engine::world_hands hands_{world_, assets_, session_};
    engine::gizmo_mouse mouse_;
    engine::debug_lines lines_;
    bool busy_ = false;   ///< the mouse, with a handle
    bool edit_ = false;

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
    const char* scene_ = "world.scene";
    const char* save_ = nullptr;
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
