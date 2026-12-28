// engine/src/ui/edit_session.cpp — see edit_session.hpp. Lesson 9.10.
#include <engine/ui/edit_session.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/save_file.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/transform.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace engine {
namespace {

constexpr std::size_t k_most_steps = 200;

/// Where it is in the world, worked out from the parents and not from `world_transform`: that is as
/// old as the last `resolve`, and one may have been moved since.
[[nodiscard]] mat4 world_from_local(ecs::registry& world, ecs::entity e)
{
    mat4 m = mat4::identity();
    for (int guard = 0; world.alive(e) && guard < 1000; ++guard)
    {
        if (const transform* const t = world.get<transform>(e)) { m = parent_from_local(*t) * m; }
        const ecs::parent* const p = world.get<ecs::parent>(e);
        e = p != nullptr ? p->value : ecs::null_entity;
    }
    return m;
}

} // namespace

void edit_session::begin(std::vector<scene_problem> problems)
{
    steps_.clear();
    at_ = 0;
    steps_.push_back(now("as it was read"));
    saved_ = steps_[0].text;
    problems_ = std::move(problems);
    selected_ = {};
}

edit_session::step edit_session::now(std::string_view what)
{
    scene_report report;
    step s;
    s.what = what;
    // A copy, because that is exactly as long as it has to be, and this is kept. The string that
    // was written has grown by doubling. (`shrink_to_fit` is a wish, and GCC's library does not
    // grant it in a program without exceptions.)
    s.text = std::string(std::string_view(write_scene(world_, assets_, types_, report)));
    // By its place in the text. The number of an entity is another one after reading; its place
    // is not, because that is the order in which they are made.
    const auto it = std::find(report.order.begin(), report.order.end(), selected_);
    s.selected = it == report.order.end() ? 0 : static_cast<std::size_t>(it - report.order.begin()) + 1;
    return s;
}

void edit_session::commit(std::string_view what)
{
    if (playing_ || steps_.empty()) { return; }
    ENGINE_ZONE("remember a step");
    step s = now(what);
    if (s.text == steps_[at_].text) { return; }
    steps_.resize(at_ + 1);   // whatever was undone is gone when something else is done
    steps_.push_back(std::move(s));
    if (steps_.size() > k_most_steps) { steps_.erase(steps_.begin()); }
    at_ = steps_.size() - 1;
}

void edit_session::go_to(std::size_t i)
{
    ENGINE_ZONE("go to a step");
    at_ = i;
    ecs::registry fresh;
    const scene_report r = read_scene(steps_[i].text, fresh, assets_, types_);
    world_ = std::move(fresh);
    selected_ = steps_[i].selected != 0 && steps_[i].selected <= r.order.size() ? r.order[steps_[i].selected - 1] : ecs::null_entity;
    if (on_new_world) { on_new_world(); }
}

void edit_session::undo()
{
    if (!can_undo()) { return; }
    // What was selected when the change was made is what one wants to see changing back.
    const std::size_t was = steps_[at_].selected;
    if (steps_[at_ - 1].selected == 0) { steps_[at_ - 1].selected = was; }
    go_to(at_ - 1);
}

void edit_session::redo()
{
    if (can_redo()) { go_to(at_ + 1); }
}

std::size_t edit_session::memory() const
{
    std::size_t n = 0;
    for (const step& s : steps_) { n += s.text.capacity(); }
    return n;
}

std::string edit_session::free_name(std::string_view like) const
{
    // "post 3" and not "post 2 2": take off the number that is there.
    std::string base(like);
    const std::size_t space = base.rfind(' ');
    if (space != std::string::npos && space + 1 < base.size() && base.find_first_not_of("0123456789", space + 1) == std::string::npos) { base.resize(space); }
    std::string name = base;
    for (int k = 2; ecs::find_named(world_, name).valid(); ++k) { name = base + " " + std::to_string(k); }
    return name;
}

ecs::entity edit_session::create(ecs::entity below)
{
    const ecs::entity e = world_.create();
    if (!e.valid()) { return e; }
    ecs::add_hierarchy_components(world_, e, {});
    world_.add(e, ecs::name{free_name("thing")});
    if (below.valid()) { (void)ecs::set_parent(world_, e, below); }
    selected_ = e;
    commit("new thing");
    return e;
}

void edit_session::remove(ecs::entity e)
{
    if (!world_.alive(e) || world_.has<generated>(e)) { return; }
    const ecs::parent* const p = world_.get<ecs::parent>(e);
    const ecs::entity above = p != nullptr ? p->value : ecs::null_entity;
    (void)ecs::destroy_subtree(world_, e);
    selected_ = above;
    commit("remove");
}

std::string edit_session::copy(ecs::entity e)
{
    if (!world_.alive(e)) { return {}; }
    scene_report report;
    return write_scene(world_, assets_, types_, report, e);
}

ecs::entity edit_session::paste(std::string_view text, ecs::entity below)
{
    const scene_report r = read_scene(text, world_, assets_, types_, below);
    if (r.order.empty()) { return ecs::null_entity; }
    // Its own name, or "the lantern" would be two of them from now on. For the first: what is
    // below it is found through it.
    const ecs::entity e = r.order.front();
    if (const ecs::name* const n = world_.get<ecs::name>(e); n != nullptr && !n->text.empty())
    {
        const std::string wanted = n->text;
        world_.get<ecs::name>(e)->text.clear();
        std::string own = free_name(wanted);
        world_.get<ecs::name>(e)->text = std::move(own);
    }
    selected_ = e;
    commit("paste");
    return e;
}

ecs::entity edit_session::duplicate(ecs::entity e)
{
    if (!world_.alive(e) || world_.has<generated>(e)) { return ecs::null_entity; }
    const ecs::parent* const p = world_.get<ecs::parent>(e);
    return paste(copy(e), p != nullptr ? p->value : ecs::null_entity);
}

bool edit_session::hang(ecs::entity child, ecs::entity below)
{
    if (!world_.alive(child) || world_.has<generated>(child) || (below.valid() && world_.has<generated>(below))) { return false; }
    const mat4 where = world_from_local(world_, child);
    if (ecs::set_parent(world_, child, below) != ecs::parent_status::ok) { return false; }
    if (transform* const t = world_.get<transform>(child))
    {
        // The same place, seen from the new parent. If that one is scaled unevenly and turned, a
        // transform cannot say it exactly, and this is the nearest it can.
        const mat4 above = below.valid() ? world_from_local(world_, below) : mat4::identity();
        const mat3 turned = linear_of(above);
        if (std::fabs(determinant(turned)) > 1.0e-12f)   // flat parents have no way back
        {
            const mat3 back = inverse(turned);
            *t = transform_from_affine(affine(back, -(back * translation_of(above))) * where).value;
        }
    }
    selected_ = child;
    commit("hang on another");
    return true;
}

void edit_session::add_component(ecs::entity e, const component_type& type)
{
    if (!world_.alive(e) || type.find(world_, e) != nullptr) { return; }
    (void)type.add(world_, e);
    if (world_.has<transform>(e) && !world_.has<ecs::world_transform>(e)) { world_.add(e, ecs::world_transform{}); }
    commit("add " + std::string(type.name));
}

void edit_session::remove_component(ecs::entity e, const component_type& type)
{
    if (!world_.alive(e) || type.find(world_, e) == nullptr) { return; }
    if (type.id == ecs::component_id_of<model_instance>()) { remove_model_parts(world_, e); }
    (void)type.remove(world_, e);
    if (!world_.has<transform>(e)) { (void)world_.remove<ecs::world_transform>(e); }
    commit("remove " + std::string(type.name));
}

void edit_session::model_changed(ecs::entity e)
{
    const model_instance* const m = world_.get<model_instance>(e);
    if (m == nullptr) { return; }
    remove_model_parts(world_, e);
    if (m->file.empty()) { return; }
    if (const model_load model = assets_.load_model(m->file); model.ok()) { add_model_parts(world_, e, assets_, model); }
}

void edit_session::play()
{
    if (playing_ || steps_.empty()) { return; }
    commit("change");   // whatever nobody has committed is data, and must be there after `stop`
    playing_ = true;
}

void edit_session::stop()
{
    if (!playing_) { return; }
    playing_ = false;
    go_to(at_);
}

bool edit_session::save(const char* path)
{
    if (steps_.empty()) { return false; }
    if (!playing_) { commit("change"); }
    // Of the step and not of the world: while it plays the two are not the same, and a level that
    // was saved with its rings half turned is a level that somebody has to repair.
    if (!save_file(path, steps_[at_].text)) { return false; }
    saved_ = steps_[at_].text;
    problems_.clear();
    return true;
}

} // namespace engine
