// engine/src/ui/pick.cpp — see pick.hpp. Lesson 9.11.
#include <engine/ui/pick.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/transform.hpp>
#include <engine/phys/raycast.hpp>
#include <engine/phys/triangle.hpp>

#include <cmath>
#include <unordered_map>

namespace engine {
namespace {

/// The box of each mesh is worked out once for one question. Hundreds of things may share it.
class boxes
{
public:
    explicit boxes(const asset_store& assets)
        : assets_(assets)
    {}
    const aabb& of(mesh_handle h)
    {
        const auto [it, fresh] = known_.try_emplace(h.bits);
        if (const mesh_data* const m = assets_.mesh_at(h); fresh && m != nullptr) { it->second = bounds_of(m->vertices); }
        return it->second;
    }

private:
    const asset_store& assets_;
    std::unordered_map<std::uint32_t, aabb> known_;
};


} // namespace

pick_hit pick(ecs::registry& world, const asset_store& assets, const ray& r)
{
    ENGINE_ZONE("pick");
    pick_hit best;
    boxes box(assets);
    world.view<ecs::world_transform, renderable>().each([&](ecs::entity e, const ecs::world_transform& at, const renderable& what) {
        const mesh_data* const mesh = assets.mesh_at(what.mesh);
        if (mesh == nullptr || determinant(linear_of(at.matrix)) == 0.0f) { return; }

        // Not the mesh into the world, but the ray into the mesh: one ray against thousands of
        // corners. A straight line stays one, and `t` is the same place on it (8.14).
        const mat4 back = inverse_affine(at.matrix);
        const ray local{xyz(back * point(r.origin)), xyz(back * direction(r.displacement))};
        float enter = 0.0f;
        if (!ray_hits_box(slab_ray(local), box.of(what.mesh), best.t, enter)) { return; }

        const phys::triangle_ray against(local);
        for (std::size_t i = 0; i + 2 < mesh->indices.size(); i += 3)
        {
            const auto corner = [&](std::size_t k) { return mesh->vertices[mesh->indices[i + k]]; };
            const phys::triangle_hit h = phys::raycast(against, phys::triangle{corner(0), corner(1), corner(2)}, best.t);
            if (h.hit) { best = {e, e, h.t}; }   // nearer than what we have: `best.t` is as far as it looks
        }
    });
    while (world.alive(best.owner) && world.has<generated>(best.owner))
    {
        const ecs::parent* const p = world.get<ecs::parent>(best.owner);
        best.owner = p != nullptr ? p->value : ecs::null_entity;
    }
    return best;
}

aabb bounds_in_world(ecs::registry& world, const asset_store& assets, ecs::entity e)
{
    aabb out;
    boxes box(assets);
    world.view<ecs::world_transform, renderable>().each([&](ecs::entity x, const ecs::world_transform& at, const renderable& what) {
        if (!box.of(what.mesh).empty() && ecs::is_ancestor_of(world, e, x)) { out.expand(transformed(box.of(what.mesh), at.matrix)); }
    });
    if (const ecs::world_transform* const at = world.get<ecs::world_transform>(e); out.empty() && at != nullptr) { out.expand(xyz(at->matrix.c3)); }
    return out;
}

} // namespace engine
