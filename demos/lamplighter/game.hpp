// demos/lamplighter/game.hpp — the rules of Lamplighter, and nothing that needs a window.
//
// Lesson 9.14. It is night. You carry a flame, and it burns down. In a courtyard and round it stand lanterns, and none
// of them is lit. Whoever stands in front of one lights it, and takes a new flame from it. Light all of them, and it is morning.
//
// In here is all that happens. It reads a level, it moves people and crates, it counts, and it says what there is to be
// heard. It knows no key, no camera, no loudspeaker and no graphics card, so tests/lamplighter.cpp can play it from the
// beginning to the end in a fraction of a second. main.cpp is the rest.
#pragma once

#include <engine/asset/asset_store.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/math/vec3.hpp>
#include <engine/scene/component_types.hpp>
#include <engine/scene/figure.hpp>
#include <engine/scene/physics_scene.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace lamplighter {

using engine::vec3;

/// A component: a lantern, which can be lit. In the level it says how long that takes and from how far.
struct wick
{
    float reach = 1.7f;      ///< metres, from the middle of whoever stands before it
    float seconds = 0.35f;   ///< as long as one has to stay
};

/// What somebody wants to do, whoever that is: a hand on the keys, or a test.
struct controls
{
    vec3 wish{};             ///< metres a second, in the world, along the ground
    bool jump = false;
};

enum class phase
{
    waiting,   ///< nothing burns down until somebody moves
    playing,
    won,
    lost
};

enum class heard
{
    step,
    jump,
    lit,       ///< `strength` is how many burn now, of all: 0 to 1
    knock,     ///< a crate, and `strength` is its speed
    won,
    lost
};

struct happening
{
    heard what{};
    vec3 at{};
    float strength = 1.0f;
};

/// How the game is balanced. In one place, because one changes it a hundred times.
struct balance
{
    float flame_seconds = 22.0f;    ///< how long a full flame lasts
    float walk_speed = 4.2f;
    float run_speed = 6.5f;
    float jump_height = 1.0f;
    float quickness = 12.0f;        ///< how fast the speed follows the wish: 1 / seconds
    float dawn_seconds = 6.0f;
    float edge = 21.0f;             ///< the world is 24 metres in each direction, and there it ends
};

class game
{
public:
    /// The store must live longer than this.
    explicit game(engine::asset_store& assets, const balance& b = {});

    /// Read a level. False, with the reason in the log, if it cannot be played: it must have a `player` and lanterns.
    [[nodiscard]] bool load(const char* scene);

    /// From the beginning. The level is read again, so crates stand where they stood.
    [[nodiscard]] bool again() { return load(scene_.c_str()); }

    /// One sixtieth of a second.
    void step(const controls& c, float h);

    /// Put everybody where they are for a picture, and resolve the hierarchy. `alpha` as in 1.4.
    void place(float alpha, engine::world_renderer* view);

    // ---- What there is to be seen and heard

    [[nodiscard]] phase now() const { return phase_; }
    [[nodiscard]] float flame() const { return flame_; }                ///< 1 is full, 0 is out
    [[nodiscard]] int lit() const;
    [[nodiscard]] bool lighting() const;                                ///< somebody stands before a dark one, and it will burn in a moment
    [[nodiscard]] int lanterns() const { return static_cast<int>(lanterns_.size()); }
    [[nodiscard]] float seconds() const { return seconds_; }            ///< since the first step
    [[nodiscard]] float dawn() const { return dawn_; }                  ///< 0 is night, 1 is morning
    [[nodiscard]] vec3 player(float alpha = 1.0f) const { return physics_.feet(me_, alpha); }
    [[nodiscard]] vec3 last_lit() const { return last_lit_; }
    [[nodiscard]] float since_lit() const { return since_lit_; }        ///< seconds, for the sparks
    [[nodiscard]] std::span<const happening> heard_now() const { return heard_; }

    /// The way through the level, as its author has laid it with entities called `way 1`, `way 2`, ... For a test, and
    /// for a demonstration.
    [[nodiscard]] std::span<const vec3> way() const { return way_; }

    [[nodiscard]] engine::ecs::registry& world() { return world_; }
    [[nodiscard]] engine::physics_scene& physics() { return physics_; }
    [[nodiscard]] std::uint32_t my_body() const { return physics_.body_of_walker(me_); }
    [[nodiscard]] const balance& rules() const { return b_; }

private:
    struct lantern
    {
        engine::ecs::entity e{};
        vec3 at{};
        float held = 0.0f;       ///< how long somebody has been standing here
        float glow = 0.0f;       ///< 0 dark, 1 burning; it takes a moment
        bool burning = false;
        float intensity = 0.0f;  ///< of its lamp, when it burns, as the level says
        std::vector<engine::ecs::entity> parts;   ///< what one sees of it: its glass shines, too
    };

    void light_lanterns(float h);
    void shine();
    void say(heard what, vec3 at, float strength = 1.0f) { heard_.push_back({what, at, strength}); }

    engine::asset_store& assets_;
    balance b_;
    std::string scene_;
    engine::component_types types_;
    engine::ecs::registry world_;
    engine::ecs::hierarchy tree_;
    engine::physics_scene physics_{world_, assets_};
    engine::figure body_;

    std::vector<lantern> lanterns_;
    std::vector<vec3> way_;
    std::vector<happening> heard_;
    engine::ecs::entity player_{};
    std::size_t me_ = 0;
    float my_intensity_ = 0.0f;
    vec3 start_{};

    phase phase_ = phase::waiting;
    vec3 speed_{};
    float flame_ = 1.0f;
    float seconds_ = 0.0f;
    float dawn_ = 0.0f;
    float time_ = 0.0f;          ///< for flickering, and never set back
    float facing_ = 0.0f;
    float facing_before_ = 0.0f;
    float stride_ = 0.0f;        ///< where in the walk, in seconds of the clip
    float moving_ = 0.0f;        ///< 0 stands, 1 walks: how much of the walk one sees
    bool was_grounded_ = true;
    int feet_down_ = 0;
    vec3 last_lit_{};
    float since_lit_ = 1.0e6f;
};

/// Somebody who plays by the author's way: for the test, and for `--bot`.
class pilot
{
public:
    [[nodiscard]] controls next(const game& g);

private:
    std::size_t at_ = 0;
    vec3 before_{};
    int stuck_ = 0;
};

} // namespace lamplighter
