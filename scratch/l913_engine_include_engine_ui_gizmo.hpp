// engine/include/engine/ui/gizmo.hpp — handles to take hold of: move, turn, scale.
//
// Lesson 9.11. A mouse has two numbers and a place in the world has three. So a mouse can never say
// where something should go. But it can if there is only one thing left to say: along THIS arrow, how
// far? In this plane, where? Round this ring, by how much? Each handle asks one such question, and
// the answer is a piece of geometry between a ray and a line, or a ray and a plane.
//
// Nothing in here knows a window. What the mouse does comes in, and lines go out.
#pragma once

#include <engine/gfx/debug_lines.hpp>
#include <engine/gfx/lens.hpp>
#include <engine/math/transform.hpp>
#include <engine/math/vec2.hpp>

namespace engine {

/// The nearest points of a ray and an endless line, as one number for each. Lesson 9.11 §4.
struct nearest_on_line
{
    float along_ray = 0.0f;    ///< `ray::at` of this
    float along_line = 0.0f;   ///< `origin + direction` times this
    bool good = false;         ///< false if they run side by side: then every point is as near as another
};
[[nodiscard]] nearest_on_line nearest(const ray& r, vec3 origin, vec3 direction);

/// Where a ray goes through a plane. False if it runs beside it, or meets it behind the eye.
[[nodiscard]] bool meets_plane(const ray& r, vec3 on_it, vec3 normal, vec3& where);

/// What pulling does: arrows, rings, or boxes at the ends of lines.
enum class gizmo_mode
{
    move,
    turn,
    scale
};

/// What the mouse is over, or has hold of.
enum class gizmo_part
{
    none,
    x,
    y,
    z,
    yz,    ///< the plane without x, and so on
    zx,
    xy,
    all    ///< the middle: the plane of the screen, or all three directions at once
};

/// The mouse as `gizmo::update` wants it: no window, so that a test can be the hand.
struct gizmo_mouse
{
    vec2 at{};              ///< in pixels, from the top left
    bool pressed = false;   ///< in this frame
    bool held = false;
    bool cancel = false;    ///< Esc, or the other button: put it back
    bool snap = false;      ///< Ctrl: whole steps
};

/// The handles on a thing in the picture. See the top of this file.
class gizmo
{
public:
    gizmo_mode mode = gizmo_mode::move;
    bool own_axes = false;            ///< along the thing's own axes, and not the world's. To scale, always.
    float step_metres = 0.25f;        ///< with `snap`
    float step_degrees = 15.0f;
    float step_scale = 0.1f;

    /// Once a frame. `t` belongs to a thing that hangs on something with the matrix `world_from_parent`, and
    /// is written to while somebody pulls. True as long as the mouse is ours.
    bool update(const lens& view, const gizmo_mouse& mouse, const mat4& world_from_parent, transform& t);

    /// True once, in the frame in which somebody has let go of something that they have moved.
    [[nodiscard]] bool finished();

    [[nodiscard]] bool dragging() const { return held_ != gizmo_part::none; }

    /// By how much the last ring was turned, in radians, and it may be more than once round.
    [[nodiscard]] float turned() const { return shown_; }
    [[nodiscard]] gizmo_part hot() const { return dragging() ? held_ : hot_; }

    /// Queue its lines. As large on the screen wherever it stands, and the part under the mouse in another colour.
    void draw(debug_lines& lines, const lens& view, const mat4& world_from_parent, const transform& t) const;

private:
    struct frame
    {
        vec3 centre;
        vec3 axis[3];
        float size;   ///< of an arrow, in metres: always as many pixels
    };
    [[nodiscard]] frame frame_of(const lens& view, const mat4& world_from_parent, const transform& t) const;
    [[nodiscard]] gizmo_part part_at(const lens& view, const frame& f, vec2 mouse) const;
    [[nodiscard]] bool measure(const lens& view, vec2 mouse, float& amount, vec3& point) const;
    void pull(const lens& view, const gizmo_mouse& mouse, const mat4& world_from_parent, transform& t);

    gizmo_part hot_ = gizmo_part::none;
    gizmo_part held_ = gizmo_part::none;
    bool finished_ = false;

    // As it was when somebody took hold. Everything is worked out from there and not from the last
    // frame, so that nothing adds up, and so that going back is going back.
    transform before_{};
    frame start_{};
    float amount_ = 0.0f;
    vec3 point_{};
    float turned_ = 0.0f;       ///< since then, and it may be more than once round
    float shown_ = 0.0f;        ///< the same in half degrees or in steps: what the thing has turned
    float last_angle_ = 0.0f;
};

} // namespace engine
