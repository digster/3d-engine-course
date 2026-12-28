// engine/include/engine/phys/mesh_collider.hpp — a level, as something to stand on.
//
// Lesson 8.14. A `mesh_collider` is a list of triangles that never moves, and two
// structures over it: a TREE, so that a question about one place does not read all
// of them, and the NEIGHBOURS of each triangle, so that the seams between them can
// be told apart from the edges of the world.
//
// ---- STATIC, AND WHY THAT IS A FEATURE -------------------------------------
//
// The vertices are world space and the mesh has no pose. A level does not move,
// and saying so buys the tree: 8.8 rebuilds its grid every step because every body
// in it moved, and a tree of twelve thousand triangles takes milliseconds to
// build, which is fine once and ruinous sixty times a second. A door is a box on a
// kinematic body (8.13 §10), not a piece of this.
//
// ---- A MESH IS NOT A SOLID ---------------------------------------------------
//
// Every shape before this one was convex and had an inside. A mesh is a SHEET. No
// function here can say how deep a body is in a wall made of triangles, only how
// far through ONE triangle it is, and that has two answers: out the front and out
// the back. This collider is ONE-SIDED: a triangle pushes toward its front, and a
// body whose centre is behind it is not touching it. So
//
//   * a body in front is pushed out, however lopsided the overlap;
//   * a body that got past the sheet between two steps is on the other side, and
//     nothing pulls it back. 8.10 §6's odds of tunnelling, with a wall of
//     thickness zero. 8.14 §10 measures them.
//
// ---- THE EDGE THAT IS NOT THERE ----------------------------------------------
//
// Slide a crate across a floor made of two triangles and it can stop dead at the
// diagonal. Nothing is there. But the narrow phase is shown one triangle at a
// time, and to somebody who has only been shown the far one, its near edge is the
// edge of a plate, and a crate that has settled 5 mm into the floor (8.10's slop)
// is hitting that plate from the side. The answer it gives is right and the
// question was wrong. `clamp_normal` asks the better question, with the
// neighbours: could a body outside the SURFACE be pushed that way here? See its
// comment; 8.14 §9 derives it and counts what it is worth.

#pragma once

#include <engine/math/bounds.hpp>
#include <engine/math/ray.hpp>
#include <engine/math/vec3.hpp>
#include <engine/phys/cast.hpp>
#include <engine/phys/collide.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/manifold.hpp>
#include <engine/phys/raycast.hpp>
#include <engine/phys/triangle.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace engine::phys
{

/// No triangle: the hit was on something that is not a mesh.
inline constexpr std::uint32_t k_no_triangle = 0xFFFFFFFFu;

// ---------------------------------------------------------------------------
// Building one
// ---------------------------------------------------------------------------

/// How the tree chooses where to cut.
enum class split_rule : std::uint8_t
{
    surface_area,   ///< Where the boxes that result are least likely to be entered. The default.
    median,         ///< Half the triangles each side. Simpler, and 8.14 §7 says by how much worse.
};

/// How to build a `mesh_collider`. The defaults are right for a level.
struct mesh_build_config
{
    /// Merge vertices that are at the same position before looking for neighbours.
    ///
    /// **Without this there are no neighbours to find.** A file format stores one
    /// normal per vertex, so an exporter splits the vertices along every hard edge
    /// and the two triangles either side of it share no index. By index, a cube
    /// from Blender is six separate squares. The merge is by exact value: a split
    /// vertex is a copy, and copies are equal to the last bit.
    bool weld = true;

    split_rule split = split_rule::surface_area;

    /// The tree stops cutting at this many triangles, or before if cutting would
    /// cost more than it saves.
    int max_leaf = 4;
};

/// What the builder found, and what it had to do. **Print this for a level you did
/// not make**: a mesh with holes in it, or with no shared edges at all, builds and
/// runs and is wrong in ways that look like physics bugs.
struct mesh_report
{
    int triangles = 0;        ///< Kept.
    int degenerate = 0;       ///< Dropped: no area, so no normal and nothing to hit.
    int vertices = 0;         ///< As given.
    int positions = 0;        ///< Distinct ones, after the weld.

    int shared_edges = 0;     ///< Two triangles, wound the same way round. Seams.
    int ridges = 0;           ///< ...of which these are convex: a body can really hit them.
    int open_edges = 0;       ///< One triangle. The border of the sheet, or a hole in it.
    int tangled_edges = 0;    ///< Three or more, or two wound opposite ways. Treated as open.

    int nodes = 0;
    int depth = 0;
    int largest_leaf = 0;

    /// Expected box tests plus triangle tests for a ray that crosses the mesh's
    /// box: the number the surface-area rule minimises (8.14 §7).
    float expected_cost = 0.0f;
};

// ---------------------------------------------------------------------------
// Asking it things
// ---------------------------------------------------------------------------

/// What one query touched.
struct mesh_query_stats
{
    int boxes = 0;            ///< Tree boxes tested.
    int triangles = 0;        ///< Triangles tested.
    int gjk_iterations = 0;   ///< Summed over every cast.
    int repaired = 0;         ///< Normals `clamp_normal` changed.
};

/// The nearest triangle a ray or a cast found.
struct mesh_hit
{
    /// `started_inside` when something was already overlapping and nothing else was
    /// hit. A mover that starts in the sheet has the same non-answer as in `cast`.
    cast_status status = cast_status::clear;
    float t = 1.0f;
    vec3 normal{};                             ///< Unit, out of the surface.
    vec3 point{};                              ///< On the mesh.
    std::uint32_t triangle = k_no_triangle;    ///< Index into the caller's index buffer, over three.

    [[nodiscard]] bool hit() const { return triangle != k_no_triangle; }
};

/// **A static triangle mesh, ready to be asked things.**
///
///     mesh_collider level;
///     const mesh_report r = level.build(vertices, indices);
///     const mesh_hit h = level.raycast(ray_between(eye, target));
///
/// Every query is `const` and keeps no scratch, so any number of threads may ask at
/// once. `build` copies what it needs; the spans may go away afterwards.
class mesh_collider
{
public:
    mesh_report build(std::span<const vec3> vertices, std::span<const std::uint32_t> indices,
                      const mesh_build_config& cfg = {});

    /// The 16-bit indices a `mesh_data` carries.
    mesh_report build(std::span<const vec3> vertices, std::span<const std::uint16_t> indices,
                      const mesh_build_config& cfg = {});

    void clear();

    [[nodiscard]] bool empty() const { return triangles_.empty(); }
    [[nodiscard]] std::size_t size() const { return triangles_.size(); }
    [[nodiscard]] aabb bounds() const { return nodes_.empty() ? aabb{} : nodes_[0].box; }

    /// The nearest triangle the ray meets before `t_max`. Triangles seen from
    /// behind are passed through unless `backfaces` is set.
    [[nodiscard]] mesh_hit raycast(const ray& r, float t_max = 1.0f, bool backfaces = false,
                                   mesh_query_stats* stats = nullptr) const;

    /// Sweep a convex shape through the mesh: 8.13's `cast`, against each triangle
    /// whose box the sweep crosses, nearest box first. Triangles the motion is
    /// leaving are skipped, and the normal is clamped (see below).
    [[nodiscard]] mesh_hit cast(const convex& mover, vec3 displacement, const cast_config& cfg = {},
                                float t_max = 1.0f, mesh_query_stats* stats = nullptr) const;

    /// Call `visit(slot)` for every triangle whose box overlaps `box`. A SLOT is a
    /// triangle's place in the tree's own order; the functions below take one, and
    /// `source` turns it into the caller's index.
    template <class Visit>
    void for_each_in(const aabb& box, Visit&& visit) const;

    /// **Is this body touching this triangle, and which way out?** Like
    /// `collide(convex, convex)`: the axis points from the body into the triangle
    /// and the depth is positive when they overlap. One-sided, and clamped. When
    /// `repaired` is given it is set to whether the clamp changed anything.
    [[nodiscard]] separation contact(const convex& body, std::uint32_t slot, bool* repaired = nullptr) const;

    /// **The nearest direction to `n` that the surface can really push in here.**
    ///
    /// `n` points out of the triangle. Which feature of the triangle faces that way
    /// is a support query (8.5): three vertices tie and it is the face, two and it
    /// is an edge, one and it is a corner. On an edge, everything that is legal lies
    /// in the wedge between this triangle's normal and its neighbour's, because
    /// outside the wedge one of the two faces is in the way. Fold the neighbour up
    /// to a flat floor and the wedge closes to a single direction, straight up —
    /// which is how a seam stops being an edge.
    [[nodiscard]] vec3 clamp_normal(std::uint32_t slot, vec3 n) const;

    [[nodiscard]] const triangle& face(std::uint32_t slot) const { return triangles_[slot].corners; }
    [[nodiscard]] vec3 normal(std::uint32_t slot) const { return triangles_[slot].normal; }
    [[nodiscard]] std::uint32_t source(std::uint32_t slot) const { return triangles_[slot].source; }

    /// The slot across edge `e` (from vertex `e` to `e + 1`), or `k_no_triangle`.
    [[nodiscard]] std::uint32_t neighbour(std::uint32_t slot, int e) const
    {
        return triangles_[slot].neighbour[e];
    }

private:
    /// Thirty-two bytes: two to a cache line, and a node's children are adjacent, so
    /// testing both is usually one trip to memory. `count` is zero for an interior
    /// node, whose children are `first` and `first + 1`.
    struct node
    {
        aabb box{};
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    /// Sixty-four bytes, one line, and everything any query asks about a triangle.
    struct record
    {
        triangle corners{};
        vec3 normal{};
        std::uint32_t neighbour[3] = {k_no_triangle, k_no_triangle, k_no_triangle};
        std::uint32_t source = 0;
    };

    /// Depth of the traversal stacks. The builder guarantees it: past forty levels
    /// it cuts at the median, which halves, and there are not 2²⁴ triangles left.
    static constexpr int k_stack = 64;

    void link_neighbours(std::span<const std::uint32_t> corner_ids, mesh_report& report);
    void build_tree(std::vector<std::uint32_t>& order, const mesh_build_config& cfg, mesh_report& report);

    /// Visit the leaves a (possibly fattened) ray crosses, nearest box first.
    /// `leaf(first, count, t_max)` returns the new `t_max`.
    template <class Leaf>
    void walk(const ray& r, vec3 half, float t_max, Leaf&& leaf, mesh_query_stats& stats) const;

    std::vector<node> nodes_;
    std::vector<record> triangles_;   ///< In tree order, so that a leaf is a contiguous run.
};

// ---------------------------------------------------------------------------
// Contacts, for the solver
// ---------------------------------------------------------------------------

/// One triangle's worth of contact.
struct mesh_contact
{
    contact_manifold manifold{};
    std::uint32_t triangle = 0;       ///< The caller's index, for the cache key and the material.
    bool repaired = false;
};

/// **Every triangle a body is touching, as manifolds the solver takes as they are.**
///
/// `body` is the manifold's first shape, so add the pair to the solver as (the
/// body, the mesh's fixed body). `out` is appended to. Returns how many.
int collide_mesh(const convex& body, const mesh_collider& mesh, std::vector<mesh_contact>& out,
                 const manifold_config& cfg = {});

/// The cache key of one body against one triangle, for 8.7's `manifold_cache`.
///
/// `pair_key` names a pair of bodies, and one body on a mesh touches several
/// triangles at once: keyed by the pair alone, they would overwrite one another and
/// none would ever be warm. The top bit keeps these apart from every `pair_key`.
/// Room for a million bodies and eight million triangles.
[[nodiscard]] std::uint64_t mesh_pair_key(std::uint32_t body, std::uint32_t mesh_body, std::uint32_t triangle);

// ---------------------------------------------------------------------------

template <class Visit>
void mesh_collider::for_each_in(const aabb& box, Visit&& visit) const
{
    if (nodes_.empty()) { return; }
    std::uint32_t stack[k_stack];
    int top = 0;
    stack[top++] = 0;
    while (top > 0)
    {
        const node& n = nodes_[stack[--top]];
        if (!overlaps(n.box, box)) { continue; }
        if (n.count == 0)
        {
            stack[top++] = n.first + 1;
            stack[top++] = n.first;
            continue;
        }
        for (std::uint32_t slot = n.first; slot < n.first + n.count; ++slot)
        {
            if (overlaps(bounds_of(triangles_[slot].corners), box)) { visit(slot); }
        }
    }
}

} // namespace engine::phys
