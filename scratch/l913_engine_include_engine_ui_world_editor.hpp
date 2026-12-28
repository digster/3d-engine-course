// engine/include/engine/ui/world_editor.hpp — the panels: what is there, and what it consists of.
//
// Lesson 9.10. Two windows over a running program. On the left everything in the world, as a tree.
// On the right the selected thing, with a widget for each field of each component. There is no
// code in here for `transform`, or for a lamp: it walks the descriptions of 9.8, and so it can also
// edit components that a game has described and this engine has never seen.
//
// Tooling only, like everything in ui/ (5.11). What the buttons do is in `edit_session`.
#pragma once

#include <engine/ecs/entity.hpp>
#include <engine/math/quat.hpp>
#include <engine/ui/edit_session.hpp>
#include <engine/ui/gizmo.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace engine {

/// The panels of the editor: the tree on the left, the fields on the right. What they do is in `edit_session`.
class world_editor
{
public:
    world_editor(ecs::registry& world, asset_store& assets, const component_types& types, edit_session& session)
        : world_(world),
          assets_(assets),
          types_(types),
          session_(session)
    {
    }

    /// Build the panels. Between `debug_ui::begin_frame` and `send` or `render`. The world may be
    /// another one afterwards. `file` is where "Save" writes to.
    void draw(const std::string& file);

    /// If there are handles in the picture (Lesson 9.11), the buttons to choose them.
    gizmo* handles = nullptr;

    /// Shown at the bottom of the left window until the next: what was saved, what went wrong.
    std::string message;

private:
    struct row
    {
        ecs::entity e;
        int depth = 0;
        std::uint64_t key = 0;   ///< for remembering what is open: from the names on the way there
        bool has_children = false;
        bool open = false;
    };

    void collect_rows();
    void draw_tree(const std::string& file);
    void draw_row(const row& r);
    void draw_things(ecs::entity e);
    void draw_component(ecs::entity e, const component_type& t);
    void draw_field(ecs::entity e, const component_type& t, const field_type& f, void* component);
    void draw_rotation(quat& q);
    void shortcuts(const std::string& file);
    void save(const std::string& file);

    /// Done when all windows have been drawn: nobody may take away what a loop is standing on.
    void later(std::function<void()> f) { later_ = std::move(f); }

    /// The widget just drawn has been let go of, and has changed something.
    void changed(const component_type& t, const field_type& f);

    ecs::registry& world_;
    asset_store& assets_;
    const component_types& types_;
    edit_session& session_;

    std::vector<row> rows_;
    std::vector<std::uint32_t> first_;   ///< by the parent's index: its first child
    std::vector<std::uint32_t> next_;    ///< by the child's: the next one with the same parent
    std::unordered_set<std::uint64_t> opened_;
    ecs::entity shown_{};                ///< the last one that the tree was opened for
    std::string filter_;
    std::string name_;                   ///< in the text field, while somebody types it
    ecs::entity named_{};
    std::function<void()> later_;
    std::string commit_;
    bool ask_ = false;                   ///< whether to save although something will be lost

    // The three angles that are shown for a rotation. See `draw_rotation`.
    const void* turning_ = nullptr;
    quat turned_{};
    float angles_[3]{};
};

} // namespace engine
