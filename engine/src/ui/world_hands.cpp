// engine/src/ui/world_hands.cpp — see world_hands.hpp. Lesson 9.11.
#include <engine/ui/world_hands.hpp>

#include <engine/ecs/hierarchy.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/ui/pick.hpp>

namespace engine {

mat4 world_hands::parent_of(ecs::entity e) const
{
    const ecs::parent* const p = world_.get<ecs::parent>(e);
    const ecs::world_transform* const at = p != nullptr ? world_.get<ecs::world_transform>(p->value) : nullptr;
    return at != nullptr ? at->matrix : mat4::identity();
}

bool world_hands::update(const lens& view, const gizmo_mouse& mouse, bool mouse_is_free)
{
    const ecs::entity e = session_.selected();
    transform* const t = world_.get<transform>(e);
    bool busy = false;
    if (t != nullptr && !world_.has<generated>(e) && (mouse_is_free || handles.dragging()))
    {
        busy = handles.update(view, mouse, parent_of(e), *t);
        if (handles.finished()) { session_.commit(handles.mode == gizmo_mode::move ? "move" : handles.mode == gizmo_mode::turn ? "turn"
                                                                                                                               : "scale"); }
    }

    // A click is a press and a release at the same place. If the mouse has moved in between, somebody
    // was turning the camera.
    if (mouse.pressed)
    {
        may_be_a_click_ = mouse_is_free && !busy;
        pressed_at_ = mouse.at;
    }
    if (length(mouse.at - pressed_at_) > 4.0f) { may_be_a_click_ = false; }
    if (may_be_a_click_ && !mouse.held && !mouse.pressed)
    {
        may_be_a_click_ = false;
        session_.select(pick(world_, assets_, view.through(mouse.at)).owner);
    }
    return busy;
}

void world_hands::draw(debug_lines& lines, const lens& view) const
{
    const ecs::entity e = session_.selected();
    const transform* const t = world_.get<transform>(e);
    if (t == nullptr) { return; }
    const aabb round = bounds_in_world(world_, assets_, e);
    lines.pen(1.5f);
    if (round.radius() > 0.0f) { lines.box(round.centre(), round.extent() * 0.5f, 0xC0FFD648u); }
    if (!world_.has<generated>(e)) { handles.draw(lines, view, parent_of(e), *t); }
}

} // namespace engine
