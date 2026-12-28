// engine/src/phys/query.cpp — broadphase, narrow phase, keep the nearest.
//
// Lesson 8.14. Read `query.hpp` first.
//
// The static meshes go FIRST in every query here. They cannot be skipped, they are
// usually what stops the ray, and whatever they stop, the walk through the bodies
// afterwards is that much shorter. 8.14 §11 measures the order both ways.

#include <engine/phys/query.hpp>

#include <engine/phys/collide.hpp>
#include <engine/phys/gjk.hpp>
#include <engine/phys/raycast.hpp>

#include <algorithm>   // std::min, std::sort

namespace engine::phys
{
namespace
{

void add(mesh_query_stats& into, const mesh_query_stats& s)
{
    into.boxes += s.boxes;
    into.triangles += s.triangles;
    into.gjk_iterations += s.gjk_iterations;
    into.repaired += s.repaired;
}

/// Take a mesh's answer if it beats the one in hand.
void keep(query_hit& best, const mesh_hit& h, std::uint32_t body)
{
    if (h.hit())
    {
        best = {cast_status::hit, h.t, h.normal, h.point, body, h.triangle};
    }
    else if (h.status == cast_status::started_inside && !best.hit())
    {
        best.status = cast_status::started_inside;
    }
}

/// The two walks end the same way: nothing hit means the whole trip is free, unless
/// the trip began inside something.
void finish(query_hit& best)
{
    if (!best.hit()) { best.t = best.status == cast_status::started_inside ? 0.0f : 1.0f; }
}

} // namespace

query_hit raycast(const query_world& w, const ray& r, const query_filter& filter, query_stats* stats)
{
    query_hit best;
    query_stats local;
    float limit = 1.0f;

    if (filter.meshes)
    {
        for (const static_mesh& m : w.meshes)
        {
            if (m.collider == nullptr || !filter.passes(m.body)) { continue; }
            mesh_query_stats ms;
            const mesh_hit h = m.collider->raycast(r, limit, false, &ms);
            add(local.mesh, ms);
            keep(best, h, m.body);
            if (h.hit()) { limit = h.t; }
        }
    }

    const auto visit = [&](std::uint32_t i, float t_max) {
        if (!filter.passes(i)) { return t_max; }
        ++local.candidates;
        const rigid_body& b = w.bodies[i];
        const ray_hit h = raycast(r, place(w.shapes[i], b.state.position, b.orientation));
        if (h.status == cast_status::started_inside && !best.hit()) { best.status = cast_status::started_inside; }
        if (!h.hit() || h.t >= t_max) { return t_max; }
        best = {cast_status::hit, h.t, h.normal, r.at(h.t), i, k_no_triangle};
        return filter.any ? -1.0f : h.t;
    };

    if (!(filter.any && best.hit()))
    {
        if (w.grid != nullptr && w.grid_slack <= 0.0f)
        {
            (void)w.grid->walk(r, limit, visit, &local.grid);
        }
        else if (w.grid != nullptr)
        {
            // Out of date by up to `grid_slack`: walk with a box that thick, so that
            // everything the ray could now meet is still in a cell it looks in.
            aabb thick{r.origin, r.origin};
            thick.grow(w.grid_slack);
            (void)w.grid->sweep(thick, r.displacement, limit, visit, &local.grid);
        }
        else
        {
            const slab_ray slabs{r};
            const std::size_t n = std::min(w.bodies.size(), w.shapes.size());
            for (std::size_t i = 0; i < n && limit >= 0.0f; ++i)
            {
                const rigid_body& b = w.bodies[i];
                const aabb box = bounds_of(w.shapes[i], b.state.position, b.orientation);
                float t = 0.0f;
                if (box.empty() || !ray_hits_box(slabs, box, limit, t)) { continue; }
                limit = visit(static_cast<std::uint32_t>(i), limit);
            }
        }
    }

    finish(best);
    if (stats != nullptr) { *stats = local; }
    return best;
}

query_hit shapecast(const query_world& w, const convex& mover, vec3 displacement, const cast_config& cfg,
                    const query_filter& filter, query_stats* stats)
{
    query_hit best;
    query_stats local;
    float limit = 1.0f;

    // Where the mover could touch anything: its box, and the skin around it.
    aabb here = bounds_of(mover);
    here.grow(cfg.skin);

    if (filter.meshes)
    {
        for (const static_mesh& m : w.meshes)
        {
            if (m.collider == nullptr || !filter.passes(m.body)) { continue; }
            mesh_query_stats ms;
            const mesh_hit h = m.collider->cast(mover, displacement, cfg, limit, &ms);
            add(local.mesh, ms);
            keep(best, h, m.body);
            if (h.hit()) { limit = h.t; }
        }
    }

    const auto visit = [&](std::uint32_t i, float t_max) {
        if (!filter.passes(i)) { return t_max; }
        ++local.candidates;
        const rigid_body& b = w.bodies[i];
        const placed_shape obstacle = place(w.shapes[i], b.state.position, b.orientation);
        const cast_result h = cast(mover, displacement, obstacle.view(), cfg);
        local.cast_iterations += h.iterations;
        local.gjk_iterations += h.gjk_iterations;
        if (h.status == cast_status::started_inside && !best.hit()) { best.status = cast_status::started_inside; }
        if (!h.hit() || (best.hit() && h.t >= t_max)) { return t_max; }
        best = {cast_status::hit, h.t, h.surface_normal, h.point, i, k_no_triangle};
        return filter.any ? -1.0f : h.t;
    };

    if (!(filter.any && best.hit()))
    {
        if (w.grid != nullptr)
        {
            aabb from = here;
            from.grow(w.grid_slack);
            (void)w.grid->sweep(from, displacement, limit, visit, &local.grid);
        }
        else
        {
            // 8.13's cull, unchanged: the box of the whole trip against every body.
            aabb swept = here;
            swept.expand(aabb{here.min + displacement, here.max + displacement});
            const std::size_t n = std::min(w.bodies.size(), w.shapes.size());
            for (std::size_t i = 0; i < n && limit >= 0.0f; ++i)
            {
                const rigid_body& b = w.bodies[i];
                const aabb box = bounds_of(w.shapes[i], b.state.position, b.orientation);
                if (box.empty() || !overlaps(swept, box)) { continue; }
                limit = visit(static_cast<std::uint32_t>(i), limit);
            }
        }
    }

    finish(best);
    if (stats != nullptr) { *stats = local; }
    return best;
}

int overlap(const query_world& w, const convex& volume, std::vector<std::uint32_t>& out,
            const query_filter& filter, query_stats* stats)
{
    out.clear();
    query_stats local;
    const aabb box = bounds_of(volume);

    if (filter.meshes)
    {
        for (const static_mesh& m : w.meshes)
        {
            if (m.collider == nullptr || !filter.passes(m.body)) { continue; }
            bool touching = false;
            m.collider->for_each_in(box, [&](std::uint32_t slot) {
                if (touching) { return; }
                ++local.mesh.triangles;
                touching = gjk_intersects(volume, as_convex(m.collider->face(slot)));
            });
            if (touching) { out.push_back(m.body); }
        }
    }

    for_each_near(w, box, [&](std::uint32_t i) {
        if (!filter.passes(i)) { return; }
        const rigid_body& b = w.bodies[i];
        const aabb body_box = bounds_of(w.shapes[i], b.state.position, b.orientation);
        if (body_box.empty() || !overlaps(box, body_box)) { return; }
        ++local.candidates;
        const placed_shape s = place(w.shapes[i], b.state.position, b.orientation);
        if (gjk_intersects(volume, s.view())) { out.push_back(i); }
    });

    // The grid hands bodies over in the order its hash happened to put them. A
    // gameplay rule that treats the first one specially ("the blast hits the nearest
    // three") must not depend on that, so the answer is in body order.
    std::sort(out.begin(), out.end());

    if (stats != nullptr) { *stats = local; }
    return static_cast<int>(out.size());
}

bool visible(const query_world& w, vec3 from, vec3 to, const query_filter& filter)
{
    query_filter f = filter;
    f.any = true;
    return !raycast(w, ray_between(from, to), f).hit();
}

} // namespace engine::phys
