// demos/lamplighter/main.cpp — Lamplighter: a small game, made only of what everybody else may use.
//
//     ./build/demos/lamplighter              W A S D, Shift to run, Space to jump, the mouse to look, R once more
//     ./build/demos/lamplighter --bot        it plays by itself
//     ./build/demos/lamplighter --shot out.ppm --at 12    a picture after twelve seconds of that, without a window
//     ./build/demos/lamplighter --scene mine.scene        another level (Lesson 9.8; build it with `world --edit`)
//
// Lesson 9.14, the capstone. game.cpp has the rules. Here are the hands, the eyes and the ears: from keys to wishes, a
// camera that does not go through walls, sounds, and words on the screen. This file includes the engine's
// public headers and nothing else of it, and so does game.cpp.
#include "game.hpp"

#include <engine/audio/mixer.hpp>
#include <engine/audio/sound.hpp>
#include <engine/audio/spatial.hpp>
#include <engine/core/actions.hpp>
#include <engine/core/jobs.hpp>
#include <engine/core/log.hpp>
#include <engine/core/save_file.hpp>
#include <engine/core/user_files.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/font.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/image.hpp>
#include <engine/gfx/overlay.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/phys/query.hpp>
#include <engine/platform/app.hpp>
#include <engine/platform/main.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace {

namespace ecs = engine::ecs;
namespace audio = engine::audio;
namespace phys = engine::phys;
using engine::transform;
using engine::vec3;
using lamplighter::heard;
using lamplighter::phase;

constexpr float k_h = 1.0f / 60.0f;
constexpr float k_two_pi = 6.2831853f;

// ---- Sounds, out of arithmetic (7.8). A file would do as well: `audio::load_wav`.

/// So many seconds of what `f` says for each moment, loud from the start and then dying away.
[[nodiscard]] audio::sound synth(const char* name, float seconds, float dies, const std::function<float(float)>& f)
{
    audio::sound s;
    s.name = name;
    s.channels = 1;
    s.freq = 48000;
    s.samples.resize(static_cast<std::size_t>(seconds * 48000.0f));
    for (std::size_t i = 0; i < s.samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / 48000.0f;
        const float attack = std::fmin(t * 400.0f, 1.0f);                         // or it clicks
        const float end = std::fmin((seconds - t) * 100.0f, 1.0f);
        s.samples[i] = std::clamp(f(t) * std::exp(-t * dies) * attack * end, -1.0f, 1.0f);
    }
    return s;
}

[[nodiscard]] float wave(float hz, float t) { return std::sin(k_two_pi * hz * t); }

/// Dull noise: each value is a little of a new one and much of the last. The smaller `sharp`, the duller.
struct dull_noise
{
    float sharp;
    std::uint32_t seed = 0x9E3779B9u;
    float last = 0.0f;
    float operator()()
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        last += (static_cast<float>(seed) / 2147483648.0f - 1.0f - last) * sharp;
        return last;
    }
};

struct sounds
{
    audio::sound step = synth("step", 0.12f, 38.0f, [n = dull_noise{0.10f}](float) mutable { return 1.4f * n(); });
    audio::sound jump = synth("jump", 0.18f, 16.0f, [n = dull_noise{0.05f}](float) mutable { return 1.2f * n(); });
    audio::sound knock = synth("knock", 0.25f, 24.0f, [n = dull_noise{0.2f}](float t) mutable { return 0.5f * wave(96.0f, t) + 0.35f * wave(171.0f, t) + 0.5f * n(); });
    audio::sound lit = synth("lit", 1.6f, 3.2f, [](float t) { return 0.22f * wave(440.0f, t) + 0.14f * wave(660.0f, t) + 0.09f * wave(1320.0f, t) * std::exp(-4.0f * t); });
    audio::sound won = synth("won", 3.2f, 1.0f, [](float t) {
        constexpr float tune[] = {392.0f, 494.0f, 587.0f, 784.0f};
        float sum = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float since = t - 0.16f * static_cast<float>(i);
            if (since > 0.0f) { sum += 0.13f * wave(tune[i], since) * std::fmin(since * 200.0f, 1.0f); }
        }
        return sum;
    });
    audio::sound lost = synth("lost", 1.8f, 1.6f, [](float t) { return 0.3f * wave(220.0f - 45.0f * t, t) + 0.15f * wave(110.0f - 22.0f * t, t); });
};

// ---- The program

class lamplighter_app final : public engine::app
{
    engine::app_config configure(int argc, char* argv[]) override
    {
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view a = argv[i];
            const char* const next = i + 1 < argc ? argv[i + 1] : nullptr;
            if (a == "--bot") { bot_ = true; }
            else if (a == "--shot" && next != nullptr) { shot_ = argv[++i]; }
            else if (a == "--at" && next != nullptr) { at_ = static_cast<float>(SDL_atof(argv[++i])); }
            else if (a == "--scene" && next != nullptr) { scene_ = argv[++i]; }
        }
        return {.title = "Lamplighter", .draw_to = shot_ == nullptr ? engine::surface::gpu : engine::surface::headless};
    }

    bool on_start() override
    {
        if (!view_.create(window(), {.sparks = 1u << 12})) { return false; }
        if (!begin()) { return false; }

        const engine::resolved_path font = assets_.paths().resolve("fonts/Karla-Regular.ttf");
        if (engine::load_font(font.path.c_str(), {.pixel_height = 34.0f}, font_) == engine::font_status::ok) { (void)view_.set_font(font_); }
        else { ENGINE_LOG_WARN(engine::log_core, "no font: there will be nothing to read"); }

        settings_.tone.exposure = 1.25f;
        settings_.bloom = {.enabled = true, .threshold = 1.3f, .intensity = 0.07f};
        bind_keys();
        read_best();
        if (shot_ != nullptr) { return take_picture(); }

        // Without a loudspeaker it is a quiet game, and not a broken one.
        if (!mixer_.open({})) { ENGINE_LOG_WARN(engine::log_audio, "no sound: %s", SDL_GetError()); }
        if (!bot_) { (void)SDL_SetWindowRelativeMouseMode(window(), true); }
        return true;
    }

    bool begin()
    {
        if (!game_.load(scene_)) { return false; }
        pilot_ = {};
        yaw_ = 0.0f;
        pitch_ = 0.24f;
        boom_ = k_boom;
        morning_ = false;
        game_.world().view<engine::directional_light>().each([&](const engine::directional_light& moon) { moon_ = moon; });
        game_.world().view<engine::sky_settings>().each([&](const engine::sky_settings& sky) { night_ = sky; });
        settings_.sun.key = moon_;
        return view_.set_sky(night_, &jobs_);
    }

    // ---- Hands

    void bind_keys()
    {
        const auto keys = [&](const char* name, std::initializer_list<std::pair<SDL_Scancode, float>> which) {
            const engine::action_id a = keys_.declare(name);
            for (const auto& [key, scale] : which) { (void)keys_.bind_key(a, key, scale); }
            return a;
        };
        ahead_ = keys("ahead", {{SDL_SCANCODE_W, 1.0f}, {SDL_SCANCODE_UP, 1.0f}, {SDL_SCANCODE_S, -1.0f}, {SDL_SCANCODE_DOWN, -1.0f}});
        aside_ = keys("aside", {{SDL_SCANCODE_D, 1.0f}, {SDL_SCANCODE_RIGHT, 1.0f}, {SDL_SCANCODE_A, -1.0f}, {SDL_SCANCODE_LEFT, -1.0f}});
        turn_ = keys("turn", {{SDL_SCANCODE_E, 1.0f}, {SDL_SCANCODE_Q, -1.0f}});
        run_ = keys("run", {{SDL_SCANCODE_LSHIFT, 1.0f}, {SDL_SCANCODE_RSHIFT, 1.0f}});
        jump_ = keys("jump", {{SDL_SCANCODE_SPACE, 1.0f}});
        again_ = keys("again", {{SDL_SCANCODE_R, 1.0f}, {SDL_SCANCODE_RETURN, 1.0f}});
        leave_ = keys("leave", {{SDL_SCANCODE_ESCAPE, 1.0f}});
    }

    void on_event(const SDL_Event& e) override
    {
        if (e.type != SDL_EVENT_MOUSE_MOTION || bot_) { return; }
        yaw_ += 0.0032f * e.motion.xrel;
        pitch_ = std::clamp(pitch_ + 0.0026f * e.motion.yrel, -0.15f, 1.2f);
    }

    void on_input() override
    {
        keys_.update(in());
        if (keys_.pressed(jump_)) { wants_jump_ = 0.12f; }      // remember it for a moment: a step may be on its way only now
        if (keys_.pressed(leave_)) { request_quit(); }
        if (keys_.pressed(again_) && game_.now() != phase::waiting && !begin()) { request_quit(false); }
    }

    [[nodiscard]] lamplighter::controls wishes()
    {
        if (bot_) { return pilot_.next(game_); }
        lamplighter::controls c;
        const vec3 ahead{std::sin(yaw_), 0.0f, -std::cos(yaw_)};
        const vec3 aside{std::cos(yaw_), 0.0f, std::sin(yaw_)};
        const vec3 way = ahead * keys_.value(ahead_) + aside * keys_.value(aside_);
        const lamplighter::balance& b = game_.rules();
        c.wish = engine::normalised(way) * (keys_.held(run_) ? b.run_speed : b.walk_speed);
        c.jump = wants_jump_ > 0.0f;
        return c;
    }

    void on_fixed_step(float h) override
    {
        if (taken_) { return; }
        yaw_ += keys_.value(turn_) * 2.2f * h;
        const lamplighter::controls c = wishes();
        const bool stood = game_.physics().on_the_ground(0);
        game_.step(c, h);
        wants_jump_ = c.jump && stood ? 0.0f : wants_jump_ - h;
        hear();
        if (game_.now() == phase::won && !morning_) { sunrise(); }
        // Sparks from the lantern that has just been lit. There is one fountain, and it is always the last one's.
        engine::emitter_settings fire;
        fire.origin = game_.last_lit();
        fire.rate = game_.since_lit() < 0.6f ? 900.0f : 0.0f;
        fire.speed_min = 0.8f;
        fire.speed_max = 2.6f;
        fire.cone = 0.9f;
        fire.life_min = 0.5f;
        fire.life_max = 1.4f;
        fire.gravity = {0.2f, -1.6f, 0.0f};
        fire.ground = game_.last_lit().y - 0.6f;
        view_.step_sparks(fire, h);
    }

    // ---- Ears

    void hear()
    {
        if (!mixer_.is_open()) { return; }
        const auto play = [&](const audio::sound& s, vec3 at, float gain, float pitch = 1.0f) {
            audio::emitter from;
            from.position = at;
            from.gain = gain;
            from.ref_distance = 3.0f;
            from.max_distance = 40.0f;
            (void)mixer_.play_spatial(s, ears_, from, {.pitch = pitch});
        };
        for (const lamplighter::happening& h : game_.heard_now())
        {
            switch (h.what)
            {
            case heard::step:  play(sounds_.step, h.at, 0.35f + 0.4f * h.strength, 0.92f + 0.16f * std::fmod(h.at.x * 7.13f + 100.0f, 1.0f)); break;
            case heard::jump:  play(sounds_.jump, h.at, 0.5f); break;
            case heard::knock: play(sounds_.knock, h.at, std::fmin(0.12f * h.strength, 0.8f), 0.9f + 0.2f * std::fmod(h.at.z * 5.31f + 100.0f, 1.0f)); break;
            case heard::lit:   play(sounds_.lit, h.at, 0.9f, std::exp2(h.strength * 0.75f)); break;   // each one a little higher than the last
            case heard::won:   (void)mixer_.play(sounds_.won, {.gain = 0.9f}); break;
            case heard::lost:  (void)mixer_.play(sounds_.lost, {.gain = 0.9f}); break;
            }
        }
    }

    // ---- Eyes

    /// Behind the player, and never inside anything: a ball is pushed back from the head, as far as it can go (8.14).
    void look(float alpha, float dt)
    {
        const vec3 head = game_.player(alpha) + vec3{0.0f, 1.55f, 0.0f};
        if (bot_)
        {
            // Nobody holds the camera, so it follows by itself, slowly.
            const vec3 v = head - before_;
            if (length(vec3{v.x, 0.0f, v.z}) > 1.0e-3f && dt > 0.0f)
            {
                const float want = std::atan2(v.x, -v.z);
                yaw_ += std::remainder(want - yaw_, k_two_pi) * (1.0f - std::exp(-1.6f * dt));
            }
            before_ = head;
        }
        const vec3 back{-std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_), std::cos(yaw_) * std::cos(pitch_)};
        const engine::sphere ball{head, 0.2f};
        phys::query_filter others;
        others.ignore = game_.my_body();
        const phys::query_hit h = phys::shapecast(game_.physics().view(), phys::as_convex(ball), back * k_boom, {}, others);
        const float room = k_boom * h.t;
        boom_ = room < boom_ ? room : boom_ + (room - boom_) * (1.0f - std::exp(-4.0f * dt));   // in at once, out again gently
        const vec3 eye = head + back * boom_;
        const ecs::entity e = ecs::find_active_camera(game_.world());
        *game_.world().get<transform>(e) = ecs::look_along(eye, head + vec3{0.0f, 0.1f, 0.0f}, {0.0f, 1.0f, 0.0f});
        ears_ = audio::listener_from(*game_.world().get<transform>(e));
    }

    void on_frame(float alpha) override
    {
        if (shot_ != nullptr && taken_)
        {
            engine::framebuffer picture(1280, 720);
            request_quit(view_.read_back(picture) && engine::save_ppm(picture, shot_));
            return;
        }
        look(alpha, time().dt());
        light();
        game_.place(alpha, &view_);
        write();
        (void)view_.draw(game_.world(), assets_, settings_, &hud_);
        mixer_.update();
    }

    /// The new sky takes a moment to calculate, and nobody notices, because just then everybody hears the tune.
    void sunrise()
    {
        morning_ = true;
        engine::sky_settings dawn = night_;
        dawn.zenith = {0.10f, 0.16f, 0.34f};
        dawn.horizon = {0.85f, 0.42f, 0.22f};
        dawn.ground = {0.05f, 0.04f, 0.04f};
        dawn.ground_horizon = {0.35f, 0.2f, 0.12f};
        dawn.sun_direction = engine::normalised(vec3{-0.6f, 0.22f, -0.75f});
        dawn.sun_radiance = {900.0f, 560.0f, 260.0f};
        (void)view_.set_sky(dawn, &jobs_);
        const float t = game_.seconds();
        if (!bot_ && (best_ <= 0.0f || t < best_))
        {
            best_ = t;
            if (const std::string file = engine::user_file("best.txt"); !file.empty()) { (void)engine::save_file(file.c_str(), std::to_string(best_) + "\n"); }
        }
    }

    void light()
    {
        const float d = game_.dawn() * game_.dawn() * (3.0f - 2.0f * game_.dawn());
        engine::directional_light sun = moon_;
        if (morning_)
        {
            sun.direction = engine::normalised(vec3{0.6f, -0.12f - 0.2f * d, 0.75f});
            sun.colour = {1.0f, 0.68f, 0.42f};
            sun.irradiance = 3.2f * d;
        }
        settings_.sun.key = sun;
        settings_.sky_intensity = morning_ ? 0.15f + 0.85f * d : 1.0f;
    }

    // ---- Words

    void write()
    {
        int w = 1280;
        int h = 720;
        if (window() != nullptr) { SDL_GetWindowSizeInPixels(window(), &w, &h); }
        hud_.begin(w, h);
        if (!font_.valid()) { return; }
        const float middle = 0.5f * static_cast<float>(w);
        const float high = static_cast<float>(h);
        // By day the letters are dark on something light, and at night the other way round.
        const bool day = game_.dawn() > 0.35f;
        const auto centred = [&](const std::string& s, float y, Uint32 colour) {
            const float half = 0.5f * engine::measure_text(font_, s).width;
            hud_.rect(font_, middle - half - 18.0f, y - 4.0f, middle + half + 18.0f, y + font_.line_height() + 6.0f, day ? 0x60FFE8D0u : 0x80060810u);
            (void)hud_.text_top_left(font_, s, {middle - half, y}, colour);
        };
        const Uint32 bright = day ? 0xFF2A1A10u : 0xFFFFE9C8u;
        const Uint32 quiet = day ? 0xE0402A1Cu : 0xC0C8D0E0u;
        const std::string count = std::to_string(game_.lit()) + " of " + std::to_string(game_.lanterns());

        if (game_.now() == phase::waiting)
        {
            centred("L A M P L I G H T E R", 0.2f * high, bright);
            centred("Light the " + std::to_string(game_.lanterns()) + " lanterns before your flame burns down.", 0.2f * high + 52.0f, quiet);
            centred("W A S D walk    Shift runs    Space jumps    the mouse looks", 0.84f * high, quiet);
            return;
        }
        if (game_.now() == phase::playing)
        {
            // The flame, as a bar that gets shorter from both ends, and red when it is time to worry.
            const float half = 0.17f * static_cast<float>(w) * game_.flame();
            const float y = high - 46.0f;
            const bool low = game_.flame() < 0.3f;
            const float edge = 0.17f * static_cast<float>(w);
            hud_.rect(font_, middle - edge - 3.0f, y - 3.0f, middle + edge + 3.0f, y + 11.0f, 0x70000000u);
            hud_.rect(font_, middle - half, y, middle + half, y + 8.0f, low ? 0xFFFF5A30u : 0xFFFFC060u);
            (void)hud_.text_top_left(font_, count, {26.0f, 20.0f}, bright);
            return;
        }
        const auto seconds = [](float t) {
            char text[32];
            SDL_snprintf(text, sizeof text, "%.1f", static_cast<double>(t));
            return std::string(text);
        };
        if (game_.now() == phase::won)
        {
            centred("It is morning.", 0.16f * high, bright);
            centred(std::to_string(game_.lanterns()) + " lanterns in " + seconds(game_.seconds()) + " seconds" + (best_ > 0.0f ? ", and the best was " + seconds(best_) : ""), 0.16f * high + 52.0f, quiet);
        }
        else
        {
            centred("It is dark.", 0.4f * high, bright);
            centred(count + " were burning.", 0.4f * high + 52.0f, quiet);
        }
        centred("R: once more", 0.84f * high, quiet);
    }

    // ----

    void read_best()
    {
        const std::string file = engine::user_file("best.txt");
        std::size_t size = 0;
        void* const text = file.empty() ? nullptr : SDL_LoadFile(file.c_str(), &size);
        if (text != nullptr) { best_ = static_cast<float>(SDL_atof(static_cast<const char*>(text))); }
        SDL_free(text);
    }

    /// The same picture every time: the pilot plays, with the camera behind him, and at `at_` seconds we look.
    [[nodiscard]] bool take_picture()
    {
        bot_ = true;
        for (float t = 0.0f; t < at_; t += k_h)
        {
            on_fixed_step(k_h);
            look(1.0f, k_h);
            if (at_ - t < 1.5f) { on_frame(1.0f); }        // the sparks live on the card, and it wants to see each step
        }
        on_frame(1.0f);
        taken_ = true;
        return true;
    }

    static constexpr float k_boom = 4.2f;

    const char* shot_ = nullptr;
    const char* scene_ = "lamplighter.scene";
    float at_ = 6.0f;
    bool taken_ = false;
    bool bot_ = false;

    engine::job_system jobs_;
    engine::asset_store assets_;
    lamplighter::game game_{assets_};
    lamplighter::pilot pilot_;
    engine::world_renderer view_;
    engine::frame_settings settings_;
    engine::directional_light moon_;
    engine::sky_settings night_;
    bool morning_ = false;

    engine::action_map keys_;
    engine::action_id ahead_, aside_, turn_, run_, jump_, again_, leave_;
    float wants_jump_ = 0.0f;
    float yaw_ = 0.0f;
    float pitch_ = 0.24f;
    float boom_ = k_boom;
    vec3 before_{};

    engine::font_atlas font_;
    engine::overlay_batch hud_;
    float best_ = 0.0f;

    sounds sounds_;
    audio::listener ears_;
    audio::mixer mixer_;         // after the sounds: it must stop before they are gone
};

} // namespace

ENGINE_MAIN(lamplighter_app)
