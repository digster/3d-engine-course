// engine/include/engine/scene/scene_file.hpp — a world as text, and back.
//
// Lesson 9.8. What `write_scene` guarantees:
//
//   * The same world gives the same text, byte for byte. So a file changes where something was
//     changed, and nowhere else.
//   * Read it back, write it again, and nothing has moved: not the last bit of a number.
//   * Nothing is lost in silence. What cannot be written is named in `problems`, and so is a
//     component that nobody described. What this program does not know it keeps, and writes again.
//
// What is left out: a field that is as a fresh component has it, and everything that can be worked
// out from the rest (`world_transform`, the parts of a model).
#pragma once

#include <engine/ecs/entity.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/renderable.hpp>   // model_instance, generated
#include <engine/scene/component_types.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace engine {

class asset_store;

/// The version that `write_scene` writes. It goes up when the MEANING of something changes; for a
/// new component, a new field or a new name nobody needs a number.
inline constexpr int k_scene_version = 1;

/// The components of an entity that this program could not read, as text. They are written again
/// as they were, so that a level survives a program that does not know all of it.
struct unread_components
{
    std::string text;
};

/// One thing in a level that could not be understood.
struct scene_problem
{
    int line = 0;       ///< in the file; 0 when writing
    std::string what;
};

/// What was read or written, and what was wrong. A level with problems is read as far as possible.
struct scene_report
{
    int entities = 0;
    int components = 0;
    std::vector<scene_problem> problems;
    std::vector<ecs::entity> order;   ///< each entity that was written or made, as they stand in the text (9.10)

    [[nodiscard]] bool ok() const { return problems.empty(); }
};

/// The world as text, or one entity of it with everything below it: enough to put it on the
/// clipboard, into another level, or beside itself (Lesson 9.10).
[[nodiscard]] std::string write_scene(ecs::registry& world, const asset_store& assets, const component_types& types, scene_report& report,
                                      ecs::entity only = ecs::null_entity);

/// Put everything in `text` into `world`, beside what is there, or below one of the entities that
/// are. A reference to a name that is not in the text is looked for in the world. Text that cannot
/// be read at all changes nothing. Otherwise all that makes sense is there, and the rest is in the
/// report.
scene_report read_scene(std::string_view text, ecs::registry& world, asset_store& assets, const component_types& types,
                        ecs::entity below = ecs::null_entity);

/// Write to a file. The old one is replaced when the new one is complete and not before: a full
/// disk or a crash costs you the new version, never both. Problems go to the log.
bool save_scene(const char* path, ecs::registry& world, const asset_store& assets, const component_types& types);

/// Find `name` where the assets are, and read it. Problems go to the log as "file:line: what".
scene_report load_scene(std::string_view name, ecs::registry& world, asset_store& assets, const component_types& types);

} // namespace engine
