// engine/src/scene/figure.cpp — see figure.hpp. Lesson 9.14.
#include <engine/scene/figure.hpp>

#include <engine/anim/clip.hpp>
#include <engine/anim/skin.hpp>
#include <engine/asset/asset_store.hpp>
#include <engine/core/log.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>

#include <string>

namespace engine {

bool figure::dress(ecs::registry& world, asset_store& assets, ecs::entity owner, std::string_view file)
{
    const std::string name(file);
    const resolved_path where = assets.paths().resolve(name);
    gltf_scene_data scene;
    if (!where.ok() || !load_gltf(where.path.c_str(), scene).ok())
    {
        ENGINE_LOG_ERROR(log_asset, "figure: %s cannot be read", name.c_str());
        return false;
    }
    if (const anim::rig_import_report r = anim::import_rig(scene, 0, {}, rig_); !r.ok())
    {
        ENGINE_LOG_ERROR(log_asset, "figure: %s: %s", name.c_str(), anim::name_of(r.status));
        return false;
    }
    skin_.clear();
    for (std::size_t m = 0; m < rig_.meshes.size(); ++m)
    {
        // The owner's number is in the name, so that two of them do not share a skin.
        skin_.push_back(assets.insert_mesh(name + "@" + std::to_string(owner.bits) + ":" + std::to_string(m), rig_.meshes[m].bind));
        const int from = rig_.mesh_material[m];
        const gltf_material_desc desc = from >= 0 ? scene.materials[static_cast<std::size_t>(from)] : gltf_default_material();
        const ecs::entity part = world.create();
        world.add(part, generated{});
        ecs::add_hierarchy_components(world, part, {});
        world.add(part, renderable{.mesh = skin_.back(), .mat = {.tint = to_encoded(desc.base_colour), .surface = desc.surface}});
        (void)ecs::set_parent(world, part, owner);
    }
    pose(-1, 0.0f);
    return true;
}

int figure::clip(std::string_view name) const
{
    for (std::size_t i = 0; i < rig_.clips.size(); ++i)
    {
        if (rig_.clips[i].name == name) { return static_cast<int>(i); }
    }
    return -1;
}

float figure::seconds(int clip) const
{
    return clip >= 0 && clip < static_cast<int>(rig_.clips.size()) ? rig_.clips[static_cast<std::size_t>(clip)].duration : 0.0f;
}

void figure::pose(int clip, float seconds)
{
    if (clip < 0 || clip >= static_cast<int>(rig_.clips.size()))
    {
        pose_.clear();
        for (const anim::joint& j : rig_.sk.joints) { pose_.push_back(j.local_bind); }
        return;
    }
    const anim::clip& c = rig_.clips[static_cast<std::size_t>(clip)];
    anim::sample_at(c, rig_.sk, anim::wrap_time(c, seconds), pose_);
}

void figure::blend(int clip, float seconds, float weight)
{
    if (weight <= 0.0f || pose_.empty()) { return; }
    from_ = pose_;
    pose(clip, seconds);
    to_ = pose_;
    (void)anim::blend_poses(from_, to_, weight, pose_);
}

void figure::show(asset_store& assets, world_renderer* view)
{
    ENGINE_ZONE("figure::show");
    if (skin_.empty()) { return; }
    anim::skinning_palette(rig_.sk, pose_, posed_, palette_);
    for (std::size_t m = 0; m < skin_.size(); ++m)
    {
        mesh_data* const mesh = assets.edit_mesh(skin_[m]);
        if (mesh == nullptr) { continue; }
        anim::skin_into(rig_.meshes[m], palette_, *mesh);
        if (view != nullptr) { view->changed(skin_[m]); }
    }
}

} // namespace engine
