// engine/src/phys/mesh_collider.cpp — weld, link, cut, and answer.
//
// Lesson 8.14. Read `mesh_collider.hpp` first. Three parts, in the order a mesh
// goes through them: finding out which triangles are neighbours, building the
// tree, and the queries that use both.

#include <engine/phys/mesh_collider.hpp>

#include <engine/phys/epa.hpp>   // depth_along

#include <algorithm>   // std::sort, std::partition, std::nth_element
#include <cmath>       // std::atan2, std::sqrt
#include <numeric>     // std::iota

namespace engine::phys
{
namespace
{

[[nodiscard]] constexpr float component(vec3 v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

/// Half the surface of a box. The factor of two cancels everywhere it is used.
[[nodiscard]] float half_area(const aabb& box)
{
    if (box.empty()) { return 0.0f; }
    const vec3 e = box.extent();
    return e.x * e.y + e.y * e.z + e.z * e.x;
}

/// A triangle thinner than this, in metres, is dropped. Its normal is rounding
/// noise, and a body would be pushed by the noise.
constexpr float k_thinnest = 1e-6f;

/// The surface-area rule prices a leaf's triangle against a node's pair of boxes.
/// Equal, because on this engine they nearly are — and because it hardly matters:
/// doubling or halving the ratio moves 8.14 §7's times by a percent or two.
constexpr float k_triangle_cost = 1.0f;
constexpr float k_node_cost = 1.0f;

/// Candidate cuts per axis. Sixteen is where Wald (2007) stopped seeing gains.
constexpr int k_bins = 16;

} // namespace

// ---------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------

mesh_report mesh_collider::build(std::span<const vec3> vertices, std::span<const std::uint16_t> indices,
                                 const mesh_build_config& cfg)
{
    const std::vector<std::uint32_t> wide(indices.begin(), indices.end());
    return build(vertices, std::span<const std::uint32_t>{wide}, cfg);
}

mesh_report mesh_collider::build(std::span<const vec3> vertices, std::span<const std::uint32_t> indices,
                                 const mesh_build_config& cfg)
{
    clear();
    mesh_report report;
    report.vertices = static_cast<int>(vertices.size());

    // ---- 1. Weld: one name per position -------------------------------------
    //
    // Sort the vertices by position and give every run of equal ones the same
    // number. `+ 0.0f` folds −0 into +0, which compare equal and are different
    // bits; a mirrored half of a model arrives with one on its seam and the other
    // half with the other.
    std::vector<std::uint32_t> name(vertices.size());
    std::iota(name.begin(), name.end(), 0u);
    report.positions = report.vertices;
    if (cfg.weld)
    {
        std::vector<std::uint32_t> by_position = name;
        const auto at = [&](std::uint32_t i) { return vertices[i] + vec3{0.0f, 0.0f, 0.0f}; };
        std::sort(by_position.begin(), by_position.end(), [&](std::uint32_t i, std::uint32_t j) {
            const vec3 p = at(i);
            const vec3 q = at(j);
            if (p.x != q.x) { return p.x < q.x; }
            if (p.y != q.y) { return p.y < q.y; }
            if (p.z != q.z) { return p.z < q.z; }
            return i < j;
        });
        report.positions = 0;
        for (std::size_t k = 0; k < by_position.size(); ++k)
        {
            const bool same = k > 0 && at(by_position[k]) == at(by_position[k - 1]);
            name[by_position[k]] = same ? name[by_position[k - 1]] : by_position[k];
            report.positions += same ? 0 : 1;
        }
    }

    // ---- 2. Keep the triangles that are triangles -----------------------------
    std::vector<record> kept;
    std::vector<std::uint32_t> corner_ids;   // three per kept triangle
    kept.reserve(indices.size() / 3);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        const std::uint32_t ia = indices[i];
        const std::uint32_t ib = indices[i + 1];
        const std::uint32_t ic = indices[i + 2];
        if (ia >= vertices.size() || ib >= vertices.size() || ic >= vertices.size())
        {
            ++report.degenerate;
            continue;
        }
        record r;
        r.corners = {vertices[ia], vertices[ib], vertices[ic]};
        r.source = static_cast<std::uint32_t>(i / 3);

        // Twice the area over the longest side is the height above it: how thin the
        // triangle is, in metres, whatever its size.
        const vec3 n = r.corners.cross_product();
        const float longest = std::sqrt(std::max({length_squared(r.corners.b - r.corners.a),
                                                  length_squared(r.corners.c - r.corners.b),
                                                  length_squared(r.corners.a - r.corners.c)}));
        if (!(length(n) > k_thinnest * longest))
        {
            ++report.degenerate;
            continue;
        }
        r.normal = normalised(n);
        kept.push_back(r);
        corner_ids.push_back(name[ia]);
        corner_ids.push_back(name[ib]);
        corner_ids.push_back(name[ic]);
    }
    report.triangles = static_cast<int>(kept.size());
    if (kept.empty()) { return report; }

    triangles_ = std::move(kept);
    link_neighbours(corner_ids, report);

    // ---- 3. The tree, then the triangles in its order --------------------------
    std::vector<std::uint32_t> order(triangles_.size());
    std::iota(order.begin(), order.end(), 0u);
    build_tree(order, cfg, report);

    std::vector<record> sorted(triangles_.size());
    std::vector<std::uint32_t> moved_to(triangles_.size());
    for (std::uint32_t slot = 0; slot < order.size(); ++slot) { moved_to[order[slot]] = slot; }
    for (std::uint32_t slot = 0; slot < order.size(); ++slot)
    {
        sorted[slot] = triangles_[order[slot]];
        for (std::uint32_t& other : sorted[slot].neighbour)
        {
            if (other != k_no_triangle) { other = moved_to[other]; }
        }
    }
    triangles_ = std::move(sorted);
    return report;
}

void mesh_collider::clear()
{
    nodes_.clear();
    triangles_.clear();
}

/// Two triangles are neighbours when they use the same edge. Write every edge down
/// with its two ends in a fixed order, sort, and neighbours are next to each other.
void mesh_collider::link_neighbours(std::span<const std::uint32_t> corner_ids, mesh_report& report)
{
    struct side
    {
        std::uint32_t lo, hi;        // the two corner names, smaller first
        std::uint32_t slot;
        std::uint8_t edge;
        bool forward;                // does this triangle walk it from `lo` to `hi`?
    };
    std::vector<side> sides;
    sides.reserve(corner_ids.size());
    for (std::uint32_t slot = 0; slot < triangles_.size(); ++slot)
    {
        for (std::uint8_t e = 0; e < 3; ++e)
        {
            const std::uint32_t p = corner_ids[3 * slot + e];
            const std::uint32_t q = corner_ids[3 * slot + static_cast<std::uint32_t>((e + 1) % 3)];
            sides.push_back({std::min(p, q), std::max(p, q), slot, e, p < q});
        }
    }
    std::sort(sides.begin(), sides.end(), [](const side& x, const side& y) {
        if (x.lo != y.lo) { return x.lo < y.lo; }
        if (x.hi != y.hi) { return x.hi < y.hi; }
        return x.slot < y.slot;
    });

    for (std::size_t i = 0; i < sides.size();)
    {
        std::size_t end = i + 1;
        while (end < sides.size() && sides[end].lo == sides[i].lo && sides[end].hi == sides[i].hi) { ++end; }

        const side& x = sides[i];
        if (end - i == 1) { ++report.open_edges; }
        else if (end - i > 2 || x.forward == sides[i + 1].forward)
        {
            // Three sheets meeting at one edge, or two that disagree about which side
            // is the front. There is no wedge between those, so leave both open.
            ++report.tangled_edges;
        }
        else
        {
            const side& y = sides[i + 1];
            triangles_[x.slot].neighbour[x.edge] = y.slot;
            triangles_[y.slot].neighbour[y.edge] = x.slot;
            ++report.shared_edges;

            // Convex when the neighbour falls away below this triangle's plane: its
            // normal then leans outward, across the edge. A tenth of a degree of
            // slack, so that a flat floor's rounding does not count as a ridge.
            const record& tx = triangles_[x.slot];
            const vec3 along = tx.corners.vertex((x.edge + 1) % 3) - tx.corners.vertex(x.edge);
            const vec3 outward = normalised(cross(along, tx.normal));
            if (dot(triangles_[y.slot].normal, outward) > 0.0017f) { ++report.ridges; }
        }
        i = end;
    }
}

/// Top down: put all the triangles in one box, cut the set in two, repeat.
void mesh_collider::build_tree(std::vector<std::uint32_t>& order, const mesh_build_config& cfg,
                               mesh_report& report)
{
    const std::size_t n = triangles_.size();
    std::vector<aabb> boxes(n);
    std::vector<vec3> centres(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        boxes[i] = bounds_of(triangles_[i].corners);
        centres[i] = boxes[i].centre();
    }

    struct job
    {
        std::uint32_t node, first, count;
        int depth;
    };
    std::vector<job> todo;
    nodes_.reserve(2 * n);
    nodes_.push_back({});
    todo.push_back({0, 0, static_cast<std::uint32_t>(n), 0});

    while (!todo.empty())
    {
        const job j = todo.back();
        todo.pop_back();
        report.depth = std::max(report.depth, j.depth);

        const auto begin = order.begin() + j.first;
        const auto end = begin + j.count;
        aabb box;
        aabb spread;   // of the centres: what a cut can actually separate
        for (auto it = begin; it != end; ++it)
        {
            box.expand(boxes[*it]);
            spread.expand(centres[*it]);
        }

        std::uint32_t left = 0;   // how many go left; zero means "stop here"
        if (j.count > 1)
        {
            const vec3 e = spread.extent();
            const int widest = e.x > e.y ? (e.x > e.z ? 0 : 2) : (e.y > e.z ? 1 : 2);

            if (cfg.split == split_rule::surface_area && j.depth < 40)
            {
                // THE SURFACE-AREA RULE. A random line that enters a box enters a
                // smaller box inside it with probability equal to the ratio of their
                // surfaces. So a cut's expected cost is
                //
                //     node + (area_left · count_left + area_right · count_right) / area
                //
                // and stopping costs `count`. Try sixteen cuts on each axis; the
                // counts and boxes on either side of every one come from a single
                // pass over the triangles and one sweep each way over the bins.
                float best = k_triangle_cost * static_cast<float>(j.count);
                const float forced = 1e30f;
                if (j.count > static_cast<std::uint32_t>(cfg.max_leaf)) { best = forced; }
                int best_axis = -1;
                int best_bin = 0;
                for (int axis = 0; axis < 3; ++axis)
                {
                    const float lo = component(spread.min, axis);
                    const float width = component(e, axis);
                    if (!(width > 0.0f)) { continue; }
                    const float to_bin = static_cast<float>(k_bins) / width;

                    aabb bin_box[k_bins];
                    int bin_count[k_bins] = {};
                    for (auto it = begin; it != end; ++it)
                    {
                        const int b = std::min(k_bins - 1,
                                               static_cast<int>((component(centres[*it], axis) - lo) * to_bin));
                        bin_box[b].expand(boxes[*it]);
                        ++bin_count[b];
                    }

                    float cost_right[k_bins] = {};
                    aabb sweep;
                    int count = 0;
                    for (int b = k_bins - 1; b > 0; --b)
                    {
                        sweep.expand(bin_box[b]);
                        count += bin_count[b];
                        cost_right[b] = half_area(sweep) * static_cast<float>(count);
                    }
                    sweep = {};
                    count = 0;
                    for (int b = 0; b < k_bins - 1; ++b)
                    {
                        sweep.expand(bin_box[b]);
                        count += bin_count[b];
                        if (count == 0 || count == static_cast<int>(j.count)) { continue; }
                        const float cost = k_node_cost
                                           + k_triangle_cost
                                                 * (half_area(sweep) * static_cast<float>(count) + cost_right[b + 1])
                                                 / half_area(box);
                        if (cost < best) { best = cost; best_axis = axis; best_bin = b; }
                    }
                }
                if (best_axis >= 0)
                {
                    const float lo = component(spread.min, best_axis);
                    const float to_bin = static_cast<float>(k_bins) / component(e, best_axis);
                    const auto middle = std::partition(begin, end, [&](std::uint32_t i) {
                        return std::min(k_bins - 1,
                                        static_cast<int>((component(centres[i], best_axis) - lo) * to_bin)) <= best_bin;
                    });
                    left = static_cast<std::uint32_t>(middle - begin);
                }
            }

            // The median, when it was asked for, when the rule above found nothing to
            // cut (every centre in one place), or when the tree is getting too deep.
            if (left == 0 && j.count > static_cast<std::uint32_t>(cfg.max_leaf))
            {
                left = j.count / 2;
                std::nth_element(begin, begin + left, end, [&](std::uint32_t p, std::uint32_t q) {
                    const float cp = component(centres[p], widest);
                    const float cq = component(centres[q], widest);
                    return cp != cq ? cp < cq : p < q;
                });
            }
        }

        node& here = nodes_[j.node];
        here.box = box;
        if (left == 0)
        {
            here.first = j.first;
            here.count = j.count;
            report.largest_leaf = std::max(report.largest_leaf, static_cast<int>(j.count));
            continue;
        }
        here.first = static_cast<std::uint32_t>(nodes_.size());
        here.count = 0;
        const std::uint32_t child = here.first;
        nodes_.push_back({});   // `here` may dangle from this line on
        nodes_.push_back({});
        todo.push_back({child + 1, j.first + left, j.count - left, j.depth + 1});
        todo.push_back({child, j.first, left, j.depth + 1});
    }

    report.nodes = static_cast<int>(nodes_.size());
    const float whole = half_area(nodes_[0].box);
    for (const node& k : nodes_)
    {
        const float p = whole > 0.0f ? half_area(k.box) / whole : 1.0f;
        report.expected_cost += p * (k.count == 0 ? k_node_cost : k_triangle_cost * static_cast<float>(k.count));
    }
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

template <class Leaf>
void mesh_collider::walk(const ray& r, vec3 half, float t_max, Leaf&& leaf, mesh_query_stats& stats) const
{
    if (nodes_.empty()) { return; }
    const slab_ray slabs{r};
    const auto enters = [&](const node& n, float& t) {
        ++stats.boxes;
        return ray_hits_box(slabs, aabb{n.box.min - half, n.box.max + half}, t_max, t);
    };

    struct pending
    {
        std::uint32_t node;
        float t;
    };
    pending stack[k_stack];
    int top = 0;
    float t = 0.0f;
    if (enters(nodes_[0], t)) { stack[top++] = {0, t}; }

    while (top > 0)
    {
        const pending p = stack[--top];
        if (p.t > t_max) { continue; }   // something nearer turned up since this was pushed
        const node& n = nodes_[p.node];
        if (n.count > 0)
        {
            t_max = leaf(n.first, n.count, t_max);
            continue;
        }

        // The nearer child goes on top, so it is walked first and its hit can rule
        // the farther one out without a visit.
        float t0 = 0.0f;
        float t1 = 0.0f;
        const bool in0 = enters(nodes_[n.first], t0);
        const bool in1 = enters(nodes_[n.first + 1], t1);
        if (in0 && in1)
        {
            const bool first_nearer = t0 <= t1;
            stack[top++] = first_nearer ? pending{n.first + 1, t1} : pending{n.first, t0};
            stack[top++] = first_nearer ? pending{n.first, t0} : pending{n.first + 1, t1};
        }
        else if (in0) { stack[top++] = {n.first, t0}; }
        else if (in1) { stack[top++] = {n.first + 1, t1}; }
    }
}

mesh_hit mesh_collider::raycast(const ray& r, float t_max, bool backfaces, mesh_query_stats* stats) const
{
    mesh_hit out;
    mesh_query_stats local;
    const triangle_ray prepared{r};
    std::uint32_t best = k_no_triangle;
    bool front = true;

    walk(r, vec3{}, t_max, [&](std::uint32_t first, std::uint32_t count, float limit) {
        for (std::uint32_t slot = first; slot < first + count; ++slot)
        {
            ++local.triangles;
            const triangle_hit h = phys::raycast(prepared, triangles_[slot].corners, limit);
            if (!h.hit || (!h.front && !backfaces)) { continue; }
            // A ray through a shared edge hits both triangles at the same `t`. Take
            // the lower index, so that the answer does not depend on the tree.
            if (best != k_no_triangle && h.t == limit && triangles_[slot].source > triangles_[best].source) { continue; }
            limit = h.t;
            best = slot;
            front = h.front;
        }
        return limit;
    }, local);

    // `limit` lived inside the walk; the winning triangle is asked again for its `t`.
    if (best != k_no_triangle)
    {
        const triangle_hit h = phys::raycast(prepared, triangles_[best].corners, t_max);
        out.status = cast_status::hit;
        out.t = h.t;
        out.normal = front ? triangles_[best].normal : -triangles_[best].normal;
        out.point = r.at(h.t);
        out.triangle = triangles_[best].source;
    }
    if (stats != nullptr) { *stats = local; }
    return out;
}

mesh_hit mesh_collider::cast(const convex& mover, vec3 displacement, const cast_config& cfg, float t_max,
                             mesh_query_stats* stats) const
{
    mesh_hit out;
    out.t = t_max;
    mesh_query_stats local;

    // The mover's box, grown by the skin, and the tree walked by its centre.
    aabb box = bounds_of(mover);
    box.grow(cfg.skin);
    const vec3 half = box.extent() * 0.5f;
    const ray centre{box.centre(), displacement};
    const slab_ray slabs{centre};
    bool inside = false;

    walk(centre, half, t_max, [&](std::uint32_t first, std::uint32_t count, float limit) {
        for (std::uint32_t slot = first; slot < first + count; ++slot)
        {
            const record& m = triangles_[slot];
            const float closing = -dot(displacement, m.normal);
            if (closing <= 0.0f) { continue; }                                    // leaving it, or along it
            if (dot(mover.origin - m.corners.a, m.normal) <= 0.0f) { continue; }   // behind it: one-sided
            const aabb b = bounds_of(m.corners);
            float t = 0.0f;
            if (!ray_hits_box(slabs, aabb{b.min - half, b.max + half}, limit, t)) { continue; }

            // The cast's own first Newton step (8.13 §3), taken for the price of one
            // support point. The triangle lies in its plane, so the mover cannot reach
            // the one before the other; if the plane is out of reach, so is it.
            const float gap = dot(mover.world_support(-m.normal) - m.corners.a, m.normal) - cfg.skin;
            if (gap > closing * limit) { continue; }

            ++local.triangles;
            const cast_result h = phys::cast(mover, displacement, as_convex(m.corners), cfg);
            local.gjk_iterations += h.gjk_iterations;
            if (h.status == cast_status::started_inside) { inside = true; continue; }
            if (!h.hit() || h.t > limit) { continue; }
            if (out.triangle != k_no_triangle && h.t == limit && m.source > out.triangle) { continue; }

            // A seam is as much of a trap for a cast as for a contact. Keep the raw
            // normal if clamping it would say the motion is not into the surface.
            const vec3 clamped = clamp_normal(slot, h.surface_normal);
            const bool use = dot(displacement, clamped) < 0.0f;
            if (use && clamped != h.surface_normal) { ++local.repaired; }

            limit = h.t;
            out.t = h.t;
            out.normal = use ? clamped : h.surface_normal;
            out.point = h.point;
            out.triangle = m.source;
        }
        return limit;
    }, local);

    out.status = out.hit() ? cast_status::hit : inside ? cast_status::started_inside : cast_status::clear;
    if (out.status != cast_status::hit) { out.t = inside ? 0.0f : 1.0f; }
    if (stats != nullptr) { *stats = local; }
    return out;
}

vec3 mesh_collider::clamp_normal(std::uint32_t slot, vec3 n) const
{
    const record& m = triangles_[slot];
    const float up = dot(n, m.normal);
    const vec3 lean = n - m.normal * up;   // the part of `n` that lies in the triangle's plane
    if (up > 0.0f && length_squared(lean) < 1e-8f) { return n; }   // the face itself

    // Which vertices are farthest along `n`? One is always; a second ties with it
    // when `n` is square to the edge between them. The tolerance is an angle, for
    // `support_face`'s reason: a length would mean different things on a kerb and
    // on a field.
    float along[3];
    for (int i = 0; i < 3; ++i) { along[i] = dot(m.corners.vertex(i), n); }
    const float farthest = std::max({along[0], along[1], along[2]});

    // Of the edges with both ends on that supporting line — or, at a corner, the two
    // that meet there — the one `n` leans over most is the one being crossed.
    int edge = -1;
    float most = 0.0f;
    vec3 outward{};
    for (int pass = 0; pass < 2 && edge < 0; ++pass)
    {
        for (int e = 0; e < 3; ++e)
        {
            const vec3 p = m.corners.vertex(e);
            const vec3 q = m.corners.vertex((e + 1) % 3);
            const float slack = 1e-3f * length(q - p);
            const bool p_on = along[e] >= farthest - slack;
            const bool q_on = along[(e + 1) % 3] >= farthest - slack;
            if (pass == 0 ? !(p_on && q_on) : !(p_on || q_on)) { continue; }
            const vec3 o = normalised(cross(q - p, m.normal));   // in the plane, away from the triangle
            if (dot(lean, o) > most) { most = dot(lean, o); edge = e; outward = o; }
        }
    }
    if (edge < 0) { return m.normal; }   // leaning over no edge: pointing out the back

    const std::uint32_t other = m.neighbour[edge];
    if (other == k_no_triangle) { return n; }   // the border of the sheet: any direction is real

    // Both normals and `n`, as angles across the edge, measured from this
    // triangle's normal. The wedge runs from zero to the neighbour's angle; on a
    // flat or hollow seam that angle is not positive and the wedge is just zero.
    const vec3 across = triangles_[other].normal;
    const float limit = std::max(0.0f, std::atan2(dot(across, outward), dot(across, m.normal)));
    const float angle = std::atan2(most, up);
    if (angle <= limit + 1e-3f) { return n; }
    return limit > 0.0f ? across : m.normal;
}

separation mesh_collider::contact(const convex& body, std::uint32_t slot, bool* repaired) const
{
    const record& m = triangles_[slot];
    if (repaired != nullptr) { *repaired = false; }

    separation out;
    out.axis = -m.normal;
    out.depth = -1.0f;
    if (dot(body.origin - m.corners.a, m.normal) <= 0.0f) { return out; }   // behind it: one-sided

    const convex tri = as_convex(m.corners);
    out = collide(body, tri);
    if (!out.hit()) { return out; }

    const vec3 raw = -out.axis;   // `collide` points into the triangle; the clamp thinks outward
    const vec3 n = clamp_normal(slot, raw);
    if (n != raw)
    {
        // A different way out is a different distance out. Along a shared axis the
        // depth is one support query each side (8.6), and it can turn out that along
        // the REAL normal the two are not touching at all.
        out.axis = -n;
        out.depth = depth_along(body, tri, out.axis);
        if (repaired != nullptr) { *repaired = true; }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Contacts
// ---------------------------------------------------------------------------

int collide_mesh(const convex& body, const mesh_collider& mesh, std::vector<mesh_contact>& out,
                 const manifold_config& cfg)
{
    int added = 0;
    mesh.for_each_in(bounds_of(body), [&](std::uint32_t slot) {
        mesh_contact c;
        const separation s = mesh.contact(body, slot, &c.repaired);
        if (!s.hit()) { return; }
        const convex tri = as_convex(mesh.face(slot));
        c.manifold = build_manifold(body, tri, s.axis, s.depth, cfg);
        if (c.manifold.count == 0) { return; }
        c.triangle = mesh.source(slot);
        out.push_back(c);
        ++added;
    });
    return added;
}

std::uint64_t mesh_pair_key(std::uint32_t body, std::uint32_t mesh_body, std::uint32_t triangle)
{
    return (std::uint64_t{1} << 63) | (static_cast<std::uint64_t>(body & 0xFFFFFu) << 43) |
           (static_cast<std::uint64_t>(mesh_body & 0xFFFFFu) << 23) |
           static_cast<std::uint64_t>(triangle & 0x7FFFFFu);
}

} // namespace engine::phys
