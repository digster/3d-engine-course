// engine/include/engine/ui/world_hands.hpp — selecting and pulling, in the picture itself.
//
// Lesson 9.11. It joins `pick` and `gizmo` with an `edit_session` (9.10): a click selects, the
// handles appear on what is selected, and letting go of one is a step that can be undone.
#pragma once

#include <engine/gfx/debug_lines.hpp>
#include <engine/ui/edit_session.hpp>
#include <engine/ui/gizmo.hpp>

namespace engine {

/// A click in the picture selects, and the handles of what is selected can be pulled.
class world_hands
{
public:
    world_hands(ecs::registry& world, const asset_store& assets, edit_session& session)
        : world_(world),
          assets_(assets),
          session_(session)
    {}

    gizmo handles;

    /// Once a frame while somebody edits, after `hierarchy::resolve`. `mouse_is_free`: no panel is under
    /// it. True if the mouse is busy with a handle, and must not turn the camera as well.
    bool update(const lens& view, const gizmo_mouse& mouse, bool mouse_is_free);

    /// The handles, and a box round what is selected.
    void draw(debug_lines& lines, const lens& view) const;

private:
    [[nodiscard]] mat4 parent_of(ecs::entity e) const;

    ecs::registry& world_;
    const asset_store& assets_;
    edit_session& session_;
    vec2 pressed_at_{};
    bool may_be_a_click_ = false;
};

} // namespace engine
