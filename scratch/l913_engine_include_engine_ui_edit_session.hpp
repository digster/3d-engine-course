// engine/include/engine/ui/edit_session.hpp — changing a world, and changing one's mind.
//
// Lesson 9.10. Everything an editor does that is not a widget: what is selected, the changes that
// people make, undo and redo, playing and stopping, saving. No ImGui here, so all of it is tested
// like the rest of the engine; `world_editor` puts the buttons on it.
//
// UNDO IS THE TEXT OF THE LEVEL. Each step is the whole world as `write_scene` gives it (9.8), and
// to go back is to read an older one. There is no class for each kind of change with a function
// that takes it back, and so no change that somebody forgot to write one for. What it costs is
// memory, 19 KB a step for our courtyard, and entities that have other numbers afterwards.
#pragma once

#include <engine/ecs/entity.hpp>
#include <engine/scene/component_types.hpp>
#include <engine/scene/scene_file.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

class asset_store;

/// Everything that an editor does, without a window (Lesson 9.10): select, create, remove, copy, undo, play, save.
/// See the top of this file.
class edit_session
{
public:
    /// All three must live longer than this.
    edit_session(ecs::registry& world, asset_store& assets, const component_types& types)
        : world_(world),
          assets_(assets),
          types_(types)
    {}

    /// Called when `world` has been filled anew, after undo, redo and stop: for a program that adds
    /// something of its own to a level (`generated`), or keeps an entity in a variable.
    std::function<void()> on_new_world;

    /// The world has just been read from a file. This is where undo ends, and what "saved" means.
    void begin(std::vector<scene_problem> problems = {});

    // ---- What is selected -----------------------------------------------------------------------

    [[nodiscard]] ecs::entity selected() const { return world_.alive(selected_) ? selected_ : ecs::null_entity; }
    void select(ecs::entity e) { selected_ = e; }

    // ---- Changes, each of them one step --------------------------------------------------------

    ecs::entity create(ecs::entity below = ecs::null_entity);
    void remove(ecs::entity e);                                     ///< and everything below it
    ecs::entity duplicate(ecs::entity e);
    /// Hang `child` on `below`, or on nothing. It stays where it is in the world, as far as a
    /// `transform` can say that (6.6). False if that would make a circle.
    bool hang(ecs::entity child, ecs::entity below);
    void add_component(ecs::entity e, const component_type& type);
    void remove_component(ecs::entity e, const component_type& type);
    void model_changed(ecs::entity e);                              ///< it names another file now: new parts
    [[nodiscard]] std::string copy(ecs::entity e);                  ///< as text, for the clipboard
    ecs::entity paste(std::string_view text, ecs::entity below = ecs::null_entity);

    /// Somebody has written to a component or a name. Call it when they have FINISHED: at the end
    /// of a drag and not for each pixel of it. If nothing is different, nothing happens.
    void commit(std::string_view what);

    // ---- One's mind -----------------------------------------------------------------------------

    [[nodiscard]] bool can_undo() const { return !playing_ && at_ > 0; }
    [[nodiscard]] bool can_redo() const { return !playing_ && at_ + 1 < steps_.size(); }
    void undo();
    void redo();
    [[nodiscard]] std::string_view undo_name() const { return can_undo() ? std::string_view(steps_[at_].what) : std::string_view{}; }
    [[nodiscard]] std::string_view redo_name() const { return can_redo() ? std::string_view(steps_[at_ + 1].what) : std::string_view{}; }
    [[nodiscard]] std::size_t memory() const;                       ///< bytes, for all steps

    // ---- Playing --------------------------------------------------------------------------------

    /// Let the world live. What happens now is state and not data (9.9): `stop` brings the level
    /// back as it was, and changes made meanwhile are gone.
    void play();
    void stop();
    [[nodiscard]] bool playing() const { return playing_; }

    // ---- The file -------------------------------------------------------------------------------

    [[nodiscard]] bool unsaved() const { return !steps_.empty() && steps_[at_].text != saved_; }

    /// Lines of the file that could not be understood. They are lost when it is saved: ask first.
    [[nodiscard]] const std::vector<scene_problem>& problems() const { return problems_; }

    bool save(const char* path);

    /// Whether this is what we have saved: for a program that is told that the file has changed (9.9).
    [[nodiscard]] bool is_saved(std::string_view text) const { return text == saved_; }

private:
    struct step
    {
        std::string what;
        std::string text;
        std::size_t selected = 0;   ///< the how manieth entity of the text, from 1; 0 is none
    };
    [[nodiscard]] step now(std::string_view what);
    void go_to(std::size_t i);
    [[nodiscard]] std::string free_name(std::string_view like) const;

    ecs::registry& world_;
    asset_store& assets_;
    const component_types& types_;
    ecs::entity selected_{};
    std::vector<step> steps_;
    std::size_t at_ = 0;
    std::string saved_;
    std::vector<scene_problem> problems_;
    bool playing_ = false;
};

} // namespace engine
