// demos/lamplighter/game.cpp — see game.hpp. Lesson 9.14.
#include "game.hpp"

#include <engine/core/log.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/euler.hpp>
#include <engine/scene/scene_file.hpp>

#include <algorithm>
#include <cmath>

namespace lamplighter {
namespace {

using engine::transform;
namespace ecs = engine::ecs;
namespace phys = engine::phys;

constexpr float k_eyes = 1.5f;              // metres over the feet
constexpr float k_stride_speed = 1.5f;      // metres a second that the clip `walk` was made for
constexpr float k_two_pi = 6.2831853f;

/// A flame is never still. Three slow waves that do not fit together are enough for the eye.
[[nodiscard]] float flicker(float t, float who)
{
    const float a = std::sin(t * 11.3f + who * 1.7f);
    const float b = std::sin(t * 7.1f + who * 5.3f);
    const float c = std::sin(t * 23.9f + who * 2.9f);
    return 1.0f + 0.05f * a + 0.04f * b + 0.02f * c;
}

[[nodiscard]] vec3 flat(vec3 v) { return {v.x, 0.0f, v.z}; }

} // namespace

game::game(engine::asset_store& assets, const balance& b)
    : assets_(assets),
      b_(b)
{
    engine::add_engine_components(types_);
    engine::add_physics_components(types_);
    types_.add<wick>("wick", {engine::field<&wick::reach>("reach"), engine::field<&wick::seconds>("seconds")});
    if (!assets_.find_mesh("cube").valid()) { (void)assets_.insert_mesh("cube", engine::with_normals(engine::cube_mesh(), engine::normal_style::flat)); }
}

bool game::load(const char* scene)
{
    scene_ = scene;
    world_.clear();
    lanterns_.clear();
    way_.clear();
    heard_.clear();
    if (!engine::load_scene(scene, world_, assets_, types_).ok()) { return false; }
    (void)tree_.rebuild_and_resolve(world_);

    player_ = ecs::find_named(world_, "player");
    world_.view<ecs::world_transform, wick>().each([&](ecs::entity e, const ecs::world_transform& at, const wick&) {
        lantern l;
        l.e = e;
        l.at = xyz(at.matrix.c3);
        if (const engine::local_light* const lamp = world_.get<engine::local_light>(e)) { l.intensity = lamp->intensity; }
        world_.view<engine::renderable>().each([&](ecs::entity part, const engine::renderable&) {
            if (ecs::is_ancestor_of(world_, e, part)) { l.parts.push_back(part); }
        });
        lanterns_.push_back(std::move(l));
    });
    if (!player_.valid() || lanterns_.empty())
    {
        ENGINE_LOG_ERROR(engine::log_core, "%s: a level needs an entity called `player`, and lanterns with a `wick`", scene);
        return false;
    }
    for (int i = 1;; ++i)
    {
        const ecs::entity w = ecs::find_named(world_, "way " + std::to_string(i));
        if (!w.valid()) { break; }
        way_.push_back(world_.get<transform>(w)->position);
    }

    // The physics first: whoever is dressed afterwards is not in anybody's way.
    physics_.begin();
    start_ = world_.get<transform>(player_)->position;
    me_ = physics_.add_walker(start_);
    if (!body_.dress(world_, assets_, player_, "mannequin.glb")) { return false; }
    if (const engine::local_light* const lamp = world_.get<engine::local_light>(player_)) { my_intensity_ = lamp->intensity; }

    phase_ = phase::waiting;
    speed_ = {};
    flame_ = 1.0f;
    seconds_ = dawn_ = stride_ = moving_ = 0.0f;
    facing_ = facing_before_ = 0.5f * k_two_pi;             // away from whoever looks on
    was_grounded_ = true;
    since_lit_ = 1.0e6f;
    shine();
    return true;
}

bool game::lighting() const
{
    return std::any_of(lanterns_.begin(), lanterns_.end(), [](const lantern& l) { return !l.burning && l.held > 0.0f; });
}

int game::lit() const
{
    return static_cast<int>(std::count_if(lanterns_.begin(), lanterns_.end(), [](const lantern& l) { return l.burning; }));
}

void game::step(const controls& c, float h)
{
    heard_.clear();
    time_ += h;
    since_lit_ += h;
    if (phase_ == phase::waiting && (length(c.wish) > 0.1f || c.jump)) { phase_ = phase::playing; }
    const bool may_move = phase_ == phase::playing || phase_ == phase::won;

    // The speed goes after the wish, and does not jump there. In the air much less so.
    const bool grounded = physics_.on_the_ground(me_);
    const vec3 wish = may_move ? flat(c.wish) : vec3{};
    speed_ = speed_ + (wish - speed_) * (1.0f - std::exp(-(grounded ? b_.quickness : 0.25f * b_.quickness) * h));
    const bool jumps = may_move && c.jump && grounded;
    if (jumps) { say(heard::jump, player()); }

    const vec3 before = player();
    physics_.walk(me_, speed_, jumps ? b_.jump_height : 0.0f, h);
    physics_.step(h);
    vec3 here = player();
    if (std::fmax(std::fabs(here.x), std::fabs(here.z)) > b_.edge || here.y < -10.0f)
    {
        // Nobody falls off the world. One stops at its edge.
        here = {std::clamp(before.x, -b_.edge, b_.edge), before.y, std::clamp(before.z, -b_.edge, b_.edge)};
        if (here.y < -10.0f) { here = start_; }
        physics_.put_walker(me_, here);
    }
    for (const engine::knock& k : physics_.knocks()) { say(heard::knock, k.at, k.speed); }

    // Which way one looks, and where in the walk one is. The feet go as fast as the ground does.
    const float over_ground = length(flat(here - before)) / h;
    facing_before_ = facing_;
    if (over_ground > 0.4f)
    {
        const float want = std::atan2(speed_.x, speed_.z);
        facing_ += engine::shortest_angle_delta(facing_, want) * (1.0f - std::exp(-14.0f * h));
    }
    moving_ += ((over_ground > 0.4f && physics_.on_the_ground(me_) ? 1.0f : 0.0f) - moving_) * (1.0f - std::exp(-12.0f * h));
    const int walk = body_.clip("walk");
    const float cycle = std::fmax(body_.seconds(walk), 0.1f);
    stride_ += h * over_ground / k_stride_speed;
    const int feet = static_cast<int>(stride_ / (0.5f * cycle));                     // two to a cycle
    if (feet != feet_down_ && physics_.on_the_ground(me_) && over_ground > 0.4f) { say(heard::step, here, std::fmin(over_ground / b_.run_speed, 1.0f)); }
    if (physics_.on_the_ground(me_) && !was_grounded_) { say(heard::step, here, 1.0f); }
    feet_down_ = feet;
    was_grounded_ = physics_.on_the_ground(me_);

    if (phase_ == phase::playing)
    {
        seconds_ += h;
        flame_ = std::fmax(flame_ - h / b_.flame_seconds, 0.0f);
        light_lanterns(h);
        if (lit() == lanterns())
        {
            phase_ = phase::won;
            say(heard::won, here);
        }
        else if (flame_ <= 0.0f)
        {
            phase_ = phase::lost;
            say(heard::lost, here);
        }
    }
    if (phase_ == phase::won) { dawn_ = std::fmin(dawn_ + h / b_.dawn_seconds, 1.0f); }
    for (lantern& l : lanterns_) { l.glow += ((l.burning ? 1.0f : 0.0f) - l.glow) * (1.0f - std::exp(-5.0f * h)); }
}

/// Near enough, for long enough, and with nothing in between: a wall is a wall (8.14).
void game::light_lanterns(float h)
{
    const vec3 eyes = player() + vec3{0.0f, k_eyes, 0.0f};
    for (lantern& l : lanterns_)
    {
        const wick* const w = world_.get<wick>(l.e);
        if (l.burning || w == nullptr) { continue; }
        const vec3 flame = l.at + vec3{0.0f, 0.6f, 0.0f};
        const bool near = length(flat(l.at - eyes)) < w->reach && std::fabs(l.at.y - player().y) < 1.2f;
        phys::query_filter others;
        others.ignore = my_body();
        if (!near)
        {
            l.held = 0.0f;
            continue;
        }
        const phys::query_hit first = phys::raycast(physics_.view(), engine::ray_between(eyes, flame), others);
        const bool seen = !first.hit() || physics_.entity_of(first.body, first.triangle) == l.e;   // its own iron does not count
        l.held = seen ? l.held + h : 0.0f;
        if (l.held < w->seconds) { continue; }
        l.burning = true;
        flame_ = 1.0f;
        last_lit_ = flame;
        since_lit_ = 0.0f;
        say(heard::lit, flame, static_cast<float>(lit()) / static_cast<float>(lanterns()));
    }
}

/// Lamps as bright as their flames, and the glass of each lantern too.
void game::shine()
{
    float who = 0.0f;
    for (const lantern& l : lanterns_)
    {
        const float bright = l.glow * flicker(time_, who += 1.0f);
        if (engine::local_light* const lamp = world_.get<engine::local_light>(l.e)) { lamp->intensity = l.intensity * bright; }
        for (const ecs::entity part : l.parts)
        {
            if (engine::renderable* const what = world_.get<engine::renderable>(part)) { what->mat.emissive = {3.0f * bright, 3.0f * bright, 3.0f * bright}; }
        }
    }
    if (engine::local_light* const mine = world_.get<engine::local_light>(player_))
    {
        // It does not get darker evenly. Half burnt down it is still seven tenths as bright, and then it goes fast.
        const float left = phase_ == phase::won ? 1.0f : flame_;
        mine->intensity = my_intensity_ * std::sqrt(left) * (0.35f + 0.65f * std::fmin(left * 3.0f, 1.0f)) * flicker(time_, 0.0f);
    }
}

void game::place(float alpha, engine::world_renderer* view)
{
    physics_.place(alpha);
    transform& t = *world_.get<transform>(player_);
    t.position = player(alpha);
    t.rotation = engine::quat_y(facing_before_ + engine::shortest_angle_delta(facing_before_, facing_) * alpha);
    shine();
    (void)tree_.rebuild_and_resolve(world_);

    // Nobody has made a clip for standing. But halfway between two opposite moments of a walk both feet are
    // together and both arms hang down, and that is what somebody who stands looks like (7.7). Who has won waves.
    const int walk = body_.clip("walk");
    body_.pose(walk, 0.0f);
    body_.blend(walk, 0.5f * body_.seconds(walk), 0.5f);
    if (phase_ == phase::won) { body_.blend(body_.clip("wave"), time_, 0.8f * dawn_); }
    body_.blend(walk, stride_, moving_);
    body_.show(assets_, view);
}

// ---- Somebody who knows the way

controls pilot::next(const game& g)
{
    controls c;
    const auto way = g.way();
    if (way.empty() || g.now() == phase::won || g.now() == phase::lost) { return c; }
    if (g.lighting()) { return c; }          // stand still until it burns
    const vec3 here = g.player();
    if (at_ < way.size() && length(flat(way[at_] - here)) < 0.35f) { ++at_; }
    if (at_ >= way.size()) { return c; }
    c.wish = engine::normalised(flat(way[at_] - here)) * g.rules().walk_speed;
    // A crate in the way moves slowly, and sometimes not at all. Then jump, as anybody would.
    stuck_ = length(flat(here - before_)) < 0.01f ? stuck_ + 1 : 0;
    before_ = here;
    c.jump = stuck_ > 20;
    if (c.jump) { stuck_ = 0; }
    return c;
}

} // namespace lamplighter
