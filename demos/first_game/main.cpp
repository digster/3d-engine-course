// demos/first_game/main.cpp — a whole game, as short as we could make it.
//
//     ./build/demos/first_game        W A S D or the arrow keys; collect the rings
//
// Lesson 9.13. The guide docs/guide.html explains this file, part by part, to somebody who has not
// read the course. Its code is cut out of here (tools/apidoc.py), so it cannot be older than this.
#include <engine/engine.hpp>
#include <engine/platform/main.hpp>

#include <cmath>
#include <string>

namespace {

namespace ecs = engine::ecs;
using engine::transform;
using engine::vec3;

// ---- The level ----
const char* const k_level = R"(scene 1

entity moon {
    sun { direction 0.5 -0.8 -0.35; colour 0.55 0.65 1; irradiance 0.5 }
    sky { zenith 0.01 0.015 0.05; horizon 0.05 0.05 0.09; ground 0.01 0.01 0.01 }
}
entity floor {
    transform { position 0 -0.1 0; scale 14 0.2 14 }
    renderable { mesh cube; tint #6a6a78 }
}
entity player {
    transform { position 0 0.25 0; scale 0.5 0.5 0.5 }
    renderable { mesh cube; tint #ffce80; emissive 1.2 0.7 0.25 }
    lamp { position 0 3 0; colour 1 0.7 0.4; intensity 14; range 9 }
}
entity eye {
    transform { position 0 7 8 }
    camera { fovy 42 }
    active_camera
}
)";
constexpr int k_rings = 7;
constexpr float k_edge = 6.5f;

// ---- The program ----
class first_game final : public engine::app
{
    engine::app_config configure(int, char*[]) override
    {
        return {.title = "A First Game", .draw_to = engine::surface::gpu};
    }

    bool on_start() override
    {
        if (!view_.create(window())) { return false; }
        settings_.sun.ambient = {0.02f, 0.02f, 0.04f};   // it is night

        (void)assets_.insert_mesh("cube", engine::with_normals(engine::cube_mesh(), engine::normal_style::flat));
        ring_ = assets_.insert_mesh("ring", engine::make_torus(48, 24, 0.35f, 0.1f));

        engine::component_types types;
        engine::add_engine_components(types);
        if (!engine::read_scene(k_level, world_, assets_, types).ok()) { return false; }
        player_ = ecs::find_named(world_, "player");

        begin_input();
        begin_text();
        put_rings();
        return true;
    }

    // ---- Moving ----
    void begin_input()
    {
        along_ = keys_.declare("along");
        across_ = keys_.declare("across");
        for (const SDL_Scancode k : {SDL_SCANCODE_W, SDL_SCANCODE_UP}) { keys_.bind_key(along_, k, -1.0f); }
        for (const SDL_Scancode k : {SDL_SCANCODE_S, SDL_SCANCODE_DOWN}) { keys_.bind_key(along_, k, 1.0f); }
        for (const SDL_Scancode k : {SDL_SCANCODE_A, SDL_SCANCODE_LEFT}) { keys_.bind_key(across_, k, -1.0f); }
        for (const SDL_Scancode k : {SDL_SCANCODE_D, SDL_SCANCODE_RIGHT}) { keys_.bind_key(across_, k, 1.0f); }
    }

    void on_input() override { keys_.update(in()); }

    void on_fixed_step(float h) override   // sixty times a second, on every computer
    {
        const vec3 wish{keys_.value(across_), 0.0f, keys_.value(along_)};
        speed_ = speed_ + (engine::normalised(wish) * 6.0f - speed_) * (1.0f - std::exp(-8.0f * h));

        transform& t = *world_.get<transform>(player_);
        t.position = t.position + speed_ * h;
        t.position.x = std::fmin(std::fmax(t.position.x, -k_edge), k_edge);
        t.position.z = std::fmin(std::fmax(t.position.z, -k_edge), k_edge);

        collect(t.position);
        if (left_ > 0) { seconds_ += h; }
    }

    // ---- Something to do ----
    struct ring
    {
    };

    void put_rings()
    {
        left_ = k_rings;
        seconds_ = 0.0f;
        for (int i = 0; i < k_rings; ++i)
        {
            const float a = 2.4f * static_cast<float>(i);   // never twice in the same direction
            const float r = 2.0f + 0.65f * static_cast<float>(i);
            const ecs::entity e = world_.create();
            ecs::add_hierarchy_components(world_, e, {.position = {r * std::cos(a), 0.5f, r * std::sin(a)}});
            world_.add(e, engine::renderable{.mesh = ring_, .mat = {.tint = 0xFFFFC05Au, .surface = {.roughness = 0.25f, .metallic = 1.0f}}});
            world_.add(e, ring{});
        }
    }

    void collect(vec3 from)
    {
        ecs::entity found;
        world_.view<transform, ring>().each([&](ecs::entity e, transform& t, ring&) {
            t.rotation = engine::normalised(engine::quat_y(0.03f) * t.rotation);
            if (length(t.position - from) < 0.75f) { found = e; }
        });
        if (found.valid())   // not inside the loop: it stands on what we would remove
        {
            world_.destroy(found);
            if (--left_ == 0) { best_ = best_ > 0.0f ? std::fmin(best_, seconds_) : seconds_; }
        }
        if (left_ == 0 && in().key_pressed(SDL_SCANCODE_SPACE)) { put_rings(); }
    }

    // ---- A picture ----
    void begin_text()
    {
        const engine::resolved_path file = assets_.paths().resolve("fonts/Karla-Regular.ttf");
        if (engine::load_font(file.path.c_str(), {.pixel_height = 30.0f}, font_) == engine::font_status::ok) { view_.set_font(font_); }
    }

    void on_frame(float) override
    {
        const vec3 p = world_.get<transform>(player_)->position;
        const vec3 eye = vec3{0.0f, 7.0f, 8.0f} + p * 0.5f;
        *world_.get<transform>(ecs::find_named(world_, "eye")) = ecs::look_along(eye, p, {0.0f, 1.0f, 0.0f});
        (void)tree_.rebuild_and_resolve(world_);   // from everybody's own place to a place in the world

        int w = 0;
        int h = 0;
        SDL_GetWindowSizeInPixels(window(), &w, &h);
        hud_.begin(w, h);
        const std::string text = left_ > 0 ? std::to_string(k_rings - left_) + " of " + std::to_string(k_rings)
                                           : "All of them, in " + std::to_string(static_cast<int>(best_)) + " seconds. Space: again";
        hud_.text_top_left(font_, text.c_str(), {24.0f, 20.0f}, 0xFFFFFFFFu);
        view_.draw(world_, assets_, settings_, &hud_);
    }

    // ---- What it consists of ----
    ecs::registry world_;
    ecs::hierarchy tree_;
    engine::asset_store assets_;
    engine::world_renderer view_;
    engine::frame_settings settings_;
    engine::font_atlas font_;
    engine::overlay_batch hud_;
    engine::action_map keys_;
    engine::action_id along_, across_;
    engine::mesh_handle ring_;
    ecs::entity player_;
    vec3 speed_{};
    int left_ = 0;
    float seconds_ = 0.0f;
    float best_ = 0.0f;
};

} // namespace

ENGINE_MAIN(first_game)
