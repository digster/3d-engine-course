// engine/include/engine/ui/pick.hpp — what is under the mouse?
//
// Lesson 9.11.
#pragma once

#include <engine/ecs/registry.hpp>
#include <engine/math/bounds.hpp>
#include <engine/math/ray.hpp>

namespace engine {

class asset_store;

/// What `pick` has found.
struct pick_hit
{
    ecs::entity e{};        ///< the one that was hit
    ecs::entity owner{};    ///< itself, or for a part that is `generated` whoever it belongs to
    float t = 1.0f;         ///< where along the ray
    [[nodiscard]] bool hit() const { return e.valid(); }
};

/// The first thing that `r` meets: triangle by triangle, as it is drawn, both sides of each. It
/// needs `world_transform` to be up to date.
[[nodiscard]] pick_hit pick(ecs::registry& world, const asset_store& assets, const ray& r);

/// A box round `e` and everything below it, in the world. Empty if there is nothing to see.
[[nodiscard]] aabb bounds_in_world(ecs::registry& world, const asset_store& assets, ecs::entity e);

} // namespace engine
