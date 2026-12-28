// engine/include/engine/phys/query.hpp — asking the whole world a question.
//
// Lesson 8.14. Gameplay asks three things of a physics world, and none of them is
// about physics:
//
//   raycast     what is the first thing along this line?      (sight, picking, bullets)
//   shapecast   how far can this shape go before it stops?    (movers, thick bullets, cameras)
//   overlap     what is touching this shape right now?        (triggers, blasts, placing a building)
//
// Each is the same three steps: ask the broadphase which bodies could matter, ask
// the narrow phase about each of them, and keep the nearest answer. The narrow
// phases were written already — `raycast.hpp`, `cast.hpp`, `gjk.hpp` — and so was
// the broadphase (8.8). This file is the join.
//
// ---- THE WORLD AS A QUERY SEES IT --------------------------------------------
//
// `query_world` owns nothing. It is a bundle of views: the bodies, their shapes in
// the same order, the static meshes, and — if the caller has one — the grid that
// 8.8 built over them. Without a grid every body is tested, which is the right
// answer below about a hundred of them (8.8 §10) and 8.13's behaviour exactly.
//
// ---- WHEN THE GRID WAS BUILT ---------------------------------------------------
//
// A grid is a photograph. If it was taken before the bodies moved, a query against
// it can miss a body that has since moved into the way, silently, which is the one
// thing a broadphase may not do. Two ways out, and both are here:
//
//   * BUILD IT AT THE END OF THE STEP, after `integrate_positions`. It costs
//     nothing extra: `integrate_velocities`, which opens the next step, does not
//     move anything, so the same grid is the one that step's pairs come from.
//   * Or say how far things may have moved since, in `grid_slack`, and every
//     question is widened by it. `step_report::max_travel` is that number for
//     bodies that did not turn.
//
// 8.14 §6 counts the misses without either.

#pragma once

#include <engine/math/ray.hpp>
#include <engine/math/vec3.hpp>
#include <engine/phys/broadphase.hpp>
#include <engine/phys/cast.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/mesh_collider.hpp>
#include <engine/phys/rigid_body.hpp>
#include <engine/phys/shape.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace engine::phys
{

/// No body: a query that found nothing, a character standing on nothing.
/// (Lesson 8.13 declared this in `character.hpp`, which includes this file now.)
inline constexpr std::uint32_t k_no_body = 0xFFFFFFFFu;

/// The shape of a body that has none: a level's mesh is a `fixed` body whose
/// geometry is in a `mesh_collider`, and the array of shapes still needs an entry
/// for it. A negative radius is the engine's spelling of an empty sphere (6.8), its
/// box is empty, and the grid skips it.
[[nodiscard]] inline shape no_shape() { return sphere_shape(-1.0f); }

/// A mesh in the world, and the fixed body that stands for it — the one the solver
/// pushes against and a hit reports.
struct static_mesh
{
    const mesh_collider* collider = nullptr;
    std::uint32_t body = k_no_body;
};

/// Everything a query can hit.
struct query_world
{
    std::span<const rigid_body> bodies{};
    std::span<const shape> shapes{};          ///< One per body, in the same order.
    std::span<const static_mesh> meshes{};

    /// A grid whose proxies' indices are indices into `bodies`. Null tests them all.
    const uniform_grid* grid = nullptr;

    /// How far, in metres, any body's box may have moved since the grid was built.
    float grid_slack = 0.0f;
};

/// Which bodies count.
struct query_filter
{
    /// One body to leave out: the one asking, usually. A gun that can hit its owner
    /// always does.
    std::uint32_t ignore = k_no_body;

    /// Called for each candidate body, if set; `false` leaves it out. A plain
    /// function and a pointer rather than a `std::function`, as in `convex`, so that
    /// a filter costs a call and never an allocation.
    bool (*accept)(const void* data, std::uint32_t body) = nullptr;
    const void* data = nullptr;

    bool meshes = true;       ///< Test the static meshes.

    /// Stop at the first thing found, near or not. The answer is then only good for
    /// "is anything there" — line of sight — and costs less (8.14 §11).
    bool any = false;

    [[nodiscard]] bool passes(std::uint32_t body) const
    {
        return body != ignore && (accept == nullptr || accept(data, body));
    }
};

/// What it cost.
struct query_stats
{
    int candidates = 0;       ///< Bodies that got past the broadphase and the filter.
    int cast_iterations = 0;  ///< Newton steps (8.13), summed.
    int gjk_iterations = 0;
    grid_query_stats grid{};
    mesh_query_stats mesh{};  ///< Summed over the meshes.
};

/// The nearest thing a ray or a shape met.
struct query_hit
{
    /// `clear`, `hit`, or `started_inside` when the only things found were already
    /// overlapping where the motion began.
    cast_status status = cast_status::clear;
    float t = 1.0f;                            ///< Fraction of the displacement that is free.
    vec3 normal{};                             ///< Unit, out of what was hit.
    vec3 point{};                              ///< On its surface, world space.
    std::uint32_t body = k_no_body;            ///< Which body; for a mesh, the body that stands for it.
    std::uint32_t triangle = k_no_triangle;    ///< Which triangle, if it was a mesh.

    [[nodiscard]] bool hit() const { return body != k_no_body; }
};

/// The first thing along a ray.
[[nodiscard]] query_hit raycast(const query_world& w, const ray& r, const query_filter& filter = {},
                                query_stats* stats = nullptr);

/// The first thing a convex shape meets on its way along `displacement`.
[[nodiscard]] query_hit shapecast(const query_world& w, const convex& mover, vec3 displacement,
                                  const cast_config& cfg = {}, const query_filter& filter = {},
                                  query_stats* stats = nullptr);

/// Every body touching a volume, once each. `out` is cleared.
///
/// A mesh has no inside, so a volume wholly within a wall's thickness touches
/// nothing. Ask with a volume that reaches the surface.
int overlap(const query_world& w, const convex& volume, std::vector<std::uint32_t>& out,
            const query_filter& filter = {}, query_stats* stats = nullptr);

/// Can `from` see `to`? Nothing between them, for a filter that leaves out both.
[[nodiscard]] bool visible(const query_world& w, vec3 from, vec3 to, const query_filter& filter = {});

/// Call `visit(body)` for every body whose box could overlap `box`: the grid if
/// there is one, every body if not. The filter has NOT been applied. For code with a
/// question of its own, such as 8.13's `recover`.
template <class Visit>
void for_each_near(const query_world& w, const aabb& box, Visit&& visit)
{
    if (w.grid != nullptr)
    {
        aabb wider = box;
        wider.grow(w.grid_slack);
        w.grid->for_each_in(wider, visit);
        return;
    }
    const std::size_t n = w.bodies.size() < w.shapes.size() ? w.bodies.size() : w.shapes.size();
    for (std::size_t i = 0; i < n; ++i) { visit(static_cast<std::uint32_t>(i)); }
}

} // namespace engine::phys
