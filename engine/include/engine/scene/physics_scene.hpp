// engine/include/engine/scene/physics_scene.hpp — a level that one can walk about in, and things in it that fall.
//
// Lesson 9.14. Module 8 has built everything that is needed for this, and every program since has put it together
// again: the pairs of the grid, the contacts with the level, the impulses of the last step, the solver, and at the end
// everybody's new place. That is a hundred lines, and there is an order in them that one can get wrong. This is
// what `world_renderer` (9.5) is for pictures:
//
//     entity house  { model { file house.glb }; solid }                         in the level
//     entity crate  { transform { ... }; renderable { ... }; falling { mass 12 } }
//
//     engine::physics_scene physics(world, assets);
//     physics.begin();                                  // when the level has been read and resolved
//     const auto me = physics.add_walker({0, 0, 3});
//     ...
//     physics.walk(me, wish, jump, h);                  // sixty times a second
//     physics.step(h);
//     ...
//     physics.place(alpha);                             // once for each picture, before `hierarchy` resolves it
//
// Who wants joints, ragdolls or materials of their own takes the parts of `phys/` as before. Nothing here is hidden
// from them.
#pragma once

#include <engine/ecs/entity.hpp>
#include <engine/phys/broadphase.hpp>
#include <engine/phys/character.hpp>
#include <engine/phys/manifold.hpp>
#include <engine/phys/mesh_collider.hpp>
#include <engine/phys/query.hpp>
#include <engine/phys/rigid_body.hpp>
#include <engine/phys/shape.hpp>
#include <engine/phys/solver.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace engine {

class asset_store;
class component_types;
namespace ecs {
class registry;
}

/// A component: this is in the way, and it moves for nobody. Its shape is its mesh, triangle by triangle, and
/// so is that of everything that hangs on it. One can put a whole `model` into a level like this.
struct solid
{
    float friction = 0.6f;
};

/// What a `falling` thing is taken for.
enum class falling_form
{
    box,    ///< the box round its mesh
    ball    ///< the ball in that box
};

/// A component: this falls, rolls, piles up, and can be pushed. It must not hang on anything that moves.
struct falling
{
    falling_form form = falling_form::box;
    float mass = 10.0f;       ///< kilograms
    float friction = 0.6f;
    float bounce = 0.0f;      ///< 0 stays down, 1 comes back up as high
};

/// Tell a level's reader (`scene_file.hpp`) about the two: "solid" and "falling".
void add_physics_components(component_types& types);

/// Two things have hit each other in the last step, hard enough to be heard.
struct knock
{
    ecs::entity a{};          ///< something `falling`
    ecs::entity b{};          ///< whatever it has met. Null if that is a walker
    vec3 at{};
    float speed = 0.0f;       ///< metres a second, along the line on which they met
};

/// The physics of one level. See the top of this file.
class physics_scene
{
public:
    /// Both must live longer than this.
    physics_scene(ecs::registry& world, const asset_store& assets);

    /// Look at the level and make shapes of what is in it. It needs `world_transform` to be up to date. Whatever was
    /// here before, walkers too, is gone. A number of things that could not be used is in `ignored`.
    void begin();

    /// One step of `h` seconds: gravity, contacts, friction, and to rest.
    void step(float h);

    /// Write into each `falling` thing's `transform` where it is between the last step and the one before (1.4).
    void place(float alpha);

    // ---- Somebody who walks (8.13)

    /// Where they stand, by their feet. The number is what the functions below want.
    std::size_t add_walker(vec3 feet, const phys::character_config& cfg = {});

    /// Move with `wish` metres a second over the ground, for one step. Up and down is not the walker's business: they
    /// fall by themselves, and `jump` is a height in metres, which counts only while they stand on something.
    void walk(std::size_t walker, vec3 wish, float jump, float h);

    [[nodiscard]] vec3 feet(std::size_t walker, float alpha = 1.0f) const;
    [[nodiscard]] bool on_the_ground(std::size_t walker) const { return walkers_[walker].self.grounded; }
    void put_walker(std::size_t walker, vec3 feet);

    // ---- Questions

    /// For `phys::raycast`, `shapecast`, `overlap` and `visible` (8.14).
    [[nodiscard]] phys::query_world view() const { return {bodies_.bodies(), shapes_, statics_, &grid_, 0.0f}; }

    /// What a hit has hit. `triangle` is `query_hit::triangle`, for something `solid`. Null for a walker.
    [[nodiscard]] ecs::entity entity_of(std::uint32_t body, std::uint32_t triangle = phys::k_no_triangle) const;

    /// The body of something `falling`, to push it, or null. Do not keep the pointer.
    [[nodiscard]] phys::rigid_body* body_of(ecs::entity e);

    /// The number that `query_filter::ignore` wants, so that a ray from a walker's head does not hit the walker.
    [[nodiscard]] std::uint32_t body_of_walker(std::size_t walker) const { return walkers_[walker].proxy; }

    /// What has met in the last step.
    [[nodiscard]] std::span<const knock> knocks() const { return knocks_; }

    [[nodiscard]] std::size_t triangles() const { return level_.size(); }
    [[nodiscard]] std::size_t bodies() const { return entity_.size(); }

private:
    struct somebody
    {
        phys::character self{};
        phys::character_config cfg{};
        vec3 before{};
        vec3 velocity{};
        std::uint32_t proxy = 0;
    };
    struct pair_contact
    {
        std::uint32_t a = 0;
        std::uint32_t b = 0;
        std::uint64_t key = 0;
        phys::contact_material material{};
        phys::contact_manifold manifold{};
    };
    struct place_before
    {
        vec3 position{};
        quat orientation{};
    };

    void index_bodies();
    void find_contacts();
    void remember_knock(const pair_contact& c);

    ecs::registry& world_;
    const asset_store& assets_;

    phys::mesh_collider level_;
    std::vector<ecs::entity> triangle_owner_;   // by the number of the triangle as it was given to `level_`
    std::vector<float> triangle_friction_;

    phys::body_world bodies_;                   // [0] is the level. Then the falling things and the walkers, as they came
    std::vector<phys::shape> shapes_;
    std::vector<ecs::entity> entity_;           // of each body; null for the level and for walkers
    std::vector<falling> kind_;
    std::vector<place_before> before_;
    std::vector<vec3> middle_;                  // where the middle of the box is, seen from the thing's own origin
    std::vector<phys::static_mesh> statics_;
    std::vector<somebody> walkers_;

    phys::uniform_grid grid_;
    std::vector<phys::proxy> proxies_;
    std::vector<pair_contact> contacts_;
    std::vector<phys::mesh_contact> mesh_contacts_;
    phys::manifold_cache cache_;
    phys::constraint_solver solver_;
    std::vector<knock> knocks_;
};

} // namespace engine
