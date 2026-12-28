// engine/include/engine/scene/figure.hpp — somebody from a file, dressed, and moving.
//
// Lesson 9.14. 7.7b reads a skeleton, its skins and its clips out of a glTF file, and 9.5's `world` hung them on an
// entity with sixty lines of its own. A game with three figures would have them three times. So:
//
//     engine::figure hero;
//     hero.dress(world, assets, entity, "mannequin.glb");            // the meshes hang on `entity` now
//     ...
//     hero.pose(hero.clip("walk"), seconds);
//     hero.blend(hero.clip("wave"), seconds, 0.3f);                  // three tenths of the way to this one
//     hero.show(assets, &view);                                      // once for each picture
//
// The skin is calculated on the CPU (7.6), so each figure costs time for each of its corners. The meshes are
// `generated`: a level does not contain them.
#pragma once

#include <engine/anim/import.hpp>
#include <engine/core/handle.hpp>
#include <engine/ecs/entity.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/transform.hpp>

#include <string_view>
#include <vector>

namespace engine {

class asset_store;
class world_renderer;
namespace ecs {
class registry;
}

/// A skinned model on an entity. See the top of this file.
class figure
{
public:
    /// Read `file` and hang its meshes on `owner`. False, with the reason in the log, if it has no skeleton or cannot
    /// be read. Two figures from one file have a mesh each, because they stand differently.
    [[nodiscard]] bool dress(ecs::registry& world, asset_store& assets, ecs::entity owner, std::string_view file);

    [[nodiscard]] bool dressed() const { return !skin_.empty(); }

    /// The number of a clip by its name, or -1.
    [[nodiscard]] int clip(std::string_view name) const;

    /// How long it is, in seconds. After that it begins again.
    [[nodiscard]] float seconds(int clip) const;

    /// Stand as in this clip at that time. With -1, as the file was made.
    void pose(int clip, float seconds);

    /// Go `weight` of the way from the present pose to one of another clip (7.7).
    void blend(int clip, float seconds, float weight);

    /// Put the skin over the bones, and tell the renderer that it is another one.
    void show(asset_store& assets, world_renderer* view);

    /// For whoever wants more: the bones themselves, each as seen from the one above it.
    [[nodiscard]] std::vector<transform>& bones() { return pose_; }
    [[nodiscard]] const anim::imported_rig& rig() const { return rig_; }

private:
    anim::imported_rig rig_;
    std::vector<mesh_handle> skin_;
    std::vector<transform> pose_;
    std::vector<transform> from_;
    std::vector<transform> to_;
    std::vector<mat4> posed_;
    std::vector<mat4> palette_;
};

} // namespace engine
