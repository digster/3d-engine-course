// engine/src/ui/world_editor.cpp — see world_editor.hpp. Lesson 9.10.
#include <engine/ui/world_editor.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/euler.hpp>

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_stdinc.h>

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <numbers>
#include <string_view>
#include <utility>

namespace engine {
namespace {

using ecs::entity;

constexpr std::uint32_t k_none = 0xFFFFFFFFu;
constexpr float k_degrees = 180.0f / std::numbers::pi_v<float>;
constexpr const char* k_payload = "ENTITY";

/// Its name, or in brackets what it looks like.
[[nodiscard]] std::string label_of(ecs::registry& world, const asset_store& assets, entity e)
{
    if (const ecs::name* const n = world.get<ecs::name>(e); n != nullptr && !n->text.empty()) { return n->text; }
    if (const model_instance* const m = world.get<model_instance>(e); m != nullptr && !m->file.empty()) { return "(" + m->file + ")"; }
    const renderable* const r = world.get<renderable>(e);
    const std::string_view mesh = r != nullptr ? assets.name_of(r->mesh) : std::string_view{};
    return mesh.empty() ? "(no name)" : "(" + std::string(mesh) + ")";
}

/// A list to choose from, sorted, with "none" at the top. True if another was chosen.
[[nodiscard]] bool choose(const char* id, std::string_view current, std::vector<std::string>& names, std::string& chosen)
{
    bool hit = false;
    const std::string shown = current.empty() ? "none" : std::string(current);
    if (!ImGui::BeginCombo(id, shown.c_str())) { return false; }
    std::sort(names.begin(), names.end());
    if (ImGui::Selectable("none", current.empty()))
    {
        chosen.clear();
        hit = !current.empty();
    }
    for (const std::string& n : names)
    {
        if (ImGui::Selectable(n.c_str(), n == current))
        {
            chosen = n;
            hit = n != current;
        }
    }
    ImGui::EndCombo();
    return hit;
}

/// Three numbers of light, and beside them what they look like. The numbers are linear and may be
/// larger than one (6.1, 6.12), and a colour on the screen is neither. So we show the hue at full
/// brightness, and whoever picks another one keeps the brightness.
[[nodiscard]] bool colour_widget(const char* id, float* v, bool& let_go)
{
    ImGui::PushID(id);
    const float wide = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
    ImGui::SetNextItemWidth(-wide);
    bool edited = ImGui::DragFloat3("##numbers", v, 0.01f, 0.0f, 0.0f, "%.3g");
    let_go = ImGui::IsItemDeactivatedAfterEdit();
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);

    const float most = std::max({1.0f, v[0], v[1], v[2]});
    float shown[3];
    for (int i = 0; i < 3; ++i) { shown[i] = linear_to_srgb(std::max(0.0f, v[i]) / most); }
    if (ImGui::ColorEdit3("##hue", shown, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
    {
        for (int i = 0; i < 3; ++i) { v[i] = srgb_to_linear(shown[i]) * most; }
        edited = true;
    }
    let_go = let_go || ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopID();
    return edited;
}

} // namespace

// ---- The tree -------------------------------------------------------------------------------------

/// The rows that are visible, from top to bottom. The registry knows the parent of each entity and
/// we need the children of each, so: one walk over all of them, and two lists by index. That is the
/// same for ten things and for twenty thousand, and only what is on the screen is drawn.
void world_editor::collect_rows()
{
    ENGINE_ZONE("collect rows");
    const ecs::entity_allocator& all = world_.entities();
    const std::uint32_t n = static_cast<std::uint32_t>(all.slot_count());
    const auto at = [&](std::uint32_t i) { return ecs::make_entity(i, all.generation_of(i)); };
    first_.assign(n + 1u, k_none);   // the last one is for those without a parent
    next_.assign(n, k_none);
    for (std::uint32_t i = n; i-- > 0;)   // backwards, so that each list is forwards
    {
        if (!all.alive(at(i))) { continue; }
        const ecs::parent* const p = world_.get<ecs::parent>(at(i));
        const std::uint32_t above = p != nullptr && all.alive(p->value) ? p->value.index() : n;
        next_[i] = std::exchange(first_[above], i);
    }

    rows_.clear();
    if (!filter_.empty())
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            if (all.alive(at(i)) && SDL_strcasestr(label_of(world_, assets_, at(i)).c_str(), filter_.c_str()) != nullptr) { rows_.push_back({at(i)}); }
        }
        return;
    }
    // Whoever is selected, by a click or by an undo, is not to be looked for: open the way there.
    std::vector<entity> way;
    if (const entity s = session_.selected(); s != shown_)
    {
        for (const ecs::parent* p = world_.get<ecs::parent>(s); p != nullptr && way.size() < 100; p = world_.get<ecs::parent>(p->value)) { way.push_back(p->value); }
        shown_ = s;
    }

    // From here a stack of "who comes next at this depth". A key is made from the names above, so
    // that what was open stays open when undo has given everything another number.
    struct level
    {
        std::uint32_t next;
        std::uint64_t key;
        std::uint64_t nameless = 0;
    };
    std::vector<level> stack{{first_[n], 14695981039346656037ull}};
    while (!stack.empty())
    {
        level& l = stack.back();
        if (l.next == k_none)
        {
            stack.pop_back();
            continue;
        }
        const entity e = at(l.next);
        l.next = next_[e.index()];
        const ecs::name* const name = world_.get<ecs::name>(e);
        const std::uint64_t own = name != nullptr ? std::hash<std::string>{}(name->text) : ++l.nameless;
        row r{e, static_cast<int>(stack.size()) - 1, (l.key ^ own) * 1099511628211ull, first_[e.index()] != k_none};
        if (std::find(way.begin(), way.end(), e) != way.end()) { opened_.insert(r.key); }
        r.open = r.has_children && opened_.contains(r.key);
        rows_.push_back(r);
        if (r.open) { stack.push_back({first_[e.index()], r.key}); }   // `l` is gone after this
    }
}

void world_editor::draw_row(const row& r)
{
    const bool ours = !world_.has<generated>(r.e);
    ImGui::PushID(static_cast<int>(r.e.bits));
    const float step = ImGui::GetStyle().IndentSpacing;
    if (r.depth > 0) { ImGui::Indent(step * static_cast<float>(r.depth)); }
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    if (!r.has_children) { flags |= ImGuiTreeNodeFlags_Leaf; }
    if (session_.selected() == r.e) { flags |= ImGuiTreeNodeFlags_Selected; }
    ImGui::SetNextItemOpen(r.open);
    if (!ours) { ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); }
    const bool open = ImGui::TreeNodeEx("##row", flags, "%s", label_of(world_, assets_, r.e).c_str());
    if (!ours) { ImGui::PopStyleColor(); }
    if (r.has_children && open != r.open)
    {
        if (open) { opened_.insert(r.key); }
        else { opened_.erase(r.key); }
    }
    if ((ImGui::IsItemClicked() || ImGui::IsItemClicked(ImGuiMouseButton_Right)) && !ImGui::IsItemToggledOpen()) { session_.select(r.e); }

    if (ours && ImGui::BeginDragDropSource())
    {
        ImGui::SetDragDropPayload(k_payload, &r.e, sizeof r.e);
        ImGui::TextUnformatted(label_of(world_, assets_, r.e).c_str());
        ImGui::EndDragDropSource();
    }
    if (ours && ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* const p = ImGui::AcceptDragDropPayload(k_payload))
        {
            const entity dropped = *static_cast<const entity*>(p->Data);
            later([this, dropped, below = r.e] { (void)session_.hang(dropped, below); });
        }
        ImGui::EndDragDropTarget();
    }
    if (ours && ImGui::BeginPopupContextItem())
    {
        const entity e = r.e;
        if (ImGui::MenuItem("New thing below"))
        {
            later([this, e] { (void)session_.create(e); });
        }
        if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
        {
            later([this, e] { (void)session_.duplicate(e); });
        }
        if (ImGui::MenuItem("Copy as text", "Ctrl+C")) { (void)SDL_SetClipboardText(session_.copy(e).c_str()); }
        if (ImGui::MenuItem("Paste below"))
        {
            later([this, e] { (void)session_.paste(ImGui::GetClipboardText(), e); });
        }
        if (ImGui::MenuItem("Remove", "Del"))
        {
            later([this, e] { session_.remove(e); });
        }
        ImGui::EndPopup();
    }
    if (r.depth > 0) { ImGui::Unindent(step * static_cast<float>(r.depth)); }
    ImGui::PopID();
}

void world_editor::draw_tree(const std::string& file)
{
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({10.0f, 10.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({280.0f, screen.y - 20.0f}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("World"))
    {
        ImGui::End();
        return;
    }

    if (session_.playing())
    {
        if (ImGui::Button("Stop"))
        {
            later([this] { session_.stop(); });
        }
        ImGui::SameLine();
        ImGui::TextUnformatted("changes will be lost");
    }
    else
    {
        if (ImGui::Button("Play"))
        {
            later([this] { session_.play(); });
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!session_.can_undo());
        if (ImGui::Button("Undo"))
        {
            later([this] { session_.undo(); });
        }
        ImGui::SetItemTooltip("%.*s", static_cast<int>(session_.undo_name().size()), session_.undo_name().data());
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!session_.can_redo());
        if (ImGui::Button("Redo"))
        {
            later([this] { session_.redo(); });
        }
        ImGui::SetItemTooltip("%.*s", static_cast<int>(session_.redo_name().size()), session_.redo_name().data());
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!session_.unsaved());
        if (ImGui::Button("Save")) { save(file); }
        ImGui::EndDisabled();
    }
    if (handles != nullptr && !session_.playing())
    {
        const auto button = [&](const char* name, gizmo_mode m, const char* hint) {
            if (ImGui::RadioButton(name, handles->mode == m)) { handles->mode = m; }
            ImGui::SetItemTooltip("%s", hint);
            ImGui::SameLine();
        };
        button("move", gizmo_mode::move, "W");
        button("turn", gizmo_mode::turn, "E");
        button("scale", gizmo_mode::scale, "R");
        (void)ImGui::Checkbox("own", &handles->own_axes);
        ImGui::SetItemTooltip("X: along its own axes, and not the world's");
    }
    ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
    (void)ImGui::InputTextWithHint("##filter", "find", &filter_);
    ImGui::SameLine();
    if (ImGui::Button("+"))
    {
        later([this] { (void)session_.create(); });
    }
    ImGui::SetItemTooltip("a new thing");

    collect_rows();
    const float foot = ImGui::GetTextLineHeightWithSpacing();
    if (ImGui::BeginChild("rows", {0.0f, -foot}, ImGuiChildFlags_Borders))
    {
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(rows_.size()));
        while (clipper.Step())
        {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) { draw_row(rows_[static_cast<std::size_t>(i)]); }
        }
        // What is left below the last row: drop something here and it hangs on nothing.
        const ImVec2 rest = ImGui::GetContentRegionAvail();
        if (rest.y > 4.0f && ImGui::InvisibleButton("rest", {std::max(rest.x, 1.0f), rest.y})) { session_.select(ecs::null_entity); }
        if (rest.y > 4.0f && ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* const p = ImGui::AcceptDragDropPayload(k_payload))
            {
                const entity dropped = *static_cast<const entity*>(p->Data);
                later([this, dropped] { (void)session_.hang(dropped, ecs::null_entity); });
            }
            ImGui::EndDragDropTarget();
        }
    }
    ImGui::EndChild();
    if (message.empty()) { ImGui::TextDisabled("%zu things%s", world_.size(), session_.unsaved() ? ", not saved" : ""); }
    else { ImGui::TextUnformatted(message.c_str()); }
    ImGui::End();
}

// ---- The selected thing -----------------------------------------------------------------------------

void world_editor::changed(const component_type& t, const field_type& f) { commit_ = std::string(t.name) + "." + std::string(f.name); }

/// A rotation is four numbers, and nobody can type those. So we show three angles (7.1). But they
/// cannot be worked out from the four in every frame: at a pitch of 90 degrees yaw and roll are the
/// same thing, and whoever drags one would see both jump. So the angles that are shown are OURS for
/// as long as the rotation is the one that they made.
void world_editor::draw_rotation(quat& q)
{
    if (turning_ != &q || std::memcmp(&turned_, &q, sizeof q) != 0)
    {
        const euler_angles a = euler_from_rotation(mat3_from_quat(q)).angles;
        angles_[0] = a.pitch * k_degrees + 0.0f;   // and no "-0"
        angles_[1] = a.yaw * k_degrees + 0.0f;
        angles_[2] = a.roll * k_degrees + 0.0f;
        turning_ = &q;
        turned_ = q;
    }
    if (ImGui::DragFloat3("##angles", angles_, 0.5f, 0.0f, 0.0f, "%.4g°"))
    {
        q = quat_from_euler({.yaw = angles_[1] / k_degrees, .pitch = angles_[0] / k_degrees, .roll = angles_[2] / k_degrees});
        turned_ = q;
    }
}

void world_editor::draw_field(entity e, const component_type& t, const field_type& f, void* component)
{
    void* const at = f.at(component);
    ImGui::PushID(f.name.data(), f.name.data() + f.name.size());
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(f.name.data(), f.name.data() + f.name.size());
    if (ImGui::BeginPopupContextItem("field"))
    {
        if (ImGui::MenuItem("As usual"))
        {
            f.copy(component, t.fresh);
            changed(t, f);
        }
        ImGui::EndPopup();
    }
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);

    bool let_go = false;   // of a widget that we have asked already
    switch (f.kind)
    {
    case field_kind::yes_no:   let_go = ImGui::Checkbox("##v", static_cast<bool*>(at)); break;
    case field_kind::whole:    (void)ImGui::DragInt("##v", static_cast<int*>(at), 0.1f); break;
    case field_kind::number:   (void)ImGui::DragFloat("##v", static_cast<float*>(at), 0.01f, 0.0f, 0.0f, "%.4g"); break;
    case field_kind::vec3:     (void)ImGui::DragFloat3("##v", static_cast<float*>(at), 0.01f, 0.0f, 0.0f, "%.4g"); break;
    case field_kind::rotation: draw_rotation(*static_cast<quat*>(at)); break;
    case field_kind::colour:   (void)colour_widget("##v", static_cast<float*>(at), let_go); break;
    case field_kind::text:     (void)ImGui::InputText("##v", static_cast<std::string*>(at)); break;
    case field_kind::angle:
    {
        // Written back only if somebody has moved it. In degrees and back is not always the same.
        float degrees = *static_cast<float*>(at) * k_degrees;
        if (ImGui::DragFloat("##v", &degrees, 0.2f, 0.0f, 0.0f, "%.4g°")) { *static_cast<float*>(at) = degrees / k_degrees; }
        break;
    }
    case field_kind::tint:
    {
        Uint32& argb = *static_cast<Uint32*>(at);
        float c[3] = {static_cast<float>(red_of(argb)) / 255.0f, static_cast<float>(green_of(argb)) / 255.0f, static_cast<float>(blue_of(argb)) / 255.0f};
        if (ImGui::ColorEdit3("##v", c, ImGuiColorEditFlags_DisplayHex))
        {
            const auto byte = [](float x) { return static_cast<Uint8>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); };
            argb = pack_argb(byte(c[0]), byte(c[1]), byte(c[2]), alpha_of(argb));
        }
        break;
    }
    case field_kind::choice:
    {
        int i = 0;
        std::memcpy(&i, at, sizeof i);
        const auto name = [&](std::size_t k) { return std::string(k < f.choices.size() ? f.choices[k] : std::string_view("?")); };
        if (ImGui::BeginCombo("##v", name(static_cast<std::size_t>(i)).c_str()))
        {
            for (std::size_t k = 0; k < f.choices.size(); ++k)
            {
                if (ImGui::Selectable(name(k).c_str(), static_cast<int>(k) == i) && static_cast<int>(k) != i)
                {
                    const int chosen = static_cast<int>(k);
                    std::memcpy(at, &chosen, sizeof chosen);
                    let_go = true;
                }
            }
            ImGui::EndCombo();
        }
        break;
    }
    case field_kind::entity:
    {
        entity& target = *static_cast<entity*>(at);
        if (ImGui::Button(world_.alive(target) ? label_of(world_, assets_, target).c_str() : "none: drop one here", {-FLT_MIN, 0.0f})) { session_.select(target); }
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* const p = ImGui::AcceptDragDropPayload(k_payload))
            {
                target = *static_cast<const entity*>(p->Data);
                let_go = true;
            }
            ImGui::EndDragDropTarget();
        }
        break;
    }
    case field_kind::mesh:
    {
        std::vector<std::string> names;
        std::string chosen;
        assets_.each_mesh([&](std::string_view n, mesh_handle) { names.emplace_back(n); });
        mesh_handle& h = *static_cast<mesh_handle*>(at);
        if (choose("##v", assets_.name_of(h), names, chosen))
        {
            h = assets_.find_mesh(chosen);
            let_go = true;
        }
        break;
    }
    case field_kind::colour_map:
    case field_kind::data_map:
    {
        const texel_space space = f.kind == field_kind::colour_map ? texel_space::srgb : texel_space::linear;
        std::vector<std::string> names;
        std::string chosen;
        assets_.each_texture([&](std::string_view n, texture_handle, texel_space s) { if (s == space) { names.emplace_back(n); } });
        texture_handle& h = *static_cast<texture_handle*>(at);
        if (choose("##v", assets_.name_of(h), names, chosen))
        {
            h = assets_.find_texture(chosen, space);
            let_go = true;
        }
        break;
    }
    }

    // One step of undo for one drag, however many pixels it was long: when the hand lets go.
    if (let_go || (f.kind != field_kind::colour && ImGui::IsItemDeactivatedAfterEdit()))
    {
        changed(t, f);
        if (t.id == ecs::component_id_of<model_instance>())
        {
            later([this, e] { session_.model_changed(e); });
        }
    }
    ImGui::PopID();
}

void world_editor::draw_component(entity e, const component_type& t)
{
    void* const c = t.find(world_, e);
    if (c == nullptr) { return; }
    ImGui::PushID(t.name.data(), t.name.data() + t.name.size());
    bool keep = true;
    const std::string title(t.name);
    const bool open = ImGui::CollapsingHeader(title.c_str(), &keep, t.fields.empty() ? ImGuiTreeNodeFlags_Leaf : ImGuiTreeNodeFlags_DefaultOpen);
    if (!keep)
    {
        later([this, e, &t] { session_.remove_component(e, t); });
    }
    if (open && !t.fields.empty() && ImGui::BeginTable("fields", 2))
    {
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 118.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        for (const field_type& f : t.fields) { draw_field(e, t, f, c); }
        ImGui::EndTable();
    }
    ImGui::PopID();
}

void world_editor::draw_things(entity e)
{
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({screen.x - 350.0f, 10.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({340.0f, screen.y - 20.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Thing") && e.valid())
    {
        const bool ours = !world_.has<generated>(e);
        if (!ours) { ImGui::TextWrapped("The program has made this from something else. It can be looked at and not changed."); }
        ImGui::BeginDisabled(!ours);

        // Of the name we show a copy while somebody types: half a word may be the name of another.
        const ecs::name* const n = world_.get<ecs::name>(e);
        if (named_ != e || !ImGui::IsAnyItemActive()) { name_ = n != nullptr ? n->text : std::string{}; }
        named_ = e;
        ImGui::SetNextItemWidth(-FLT_MIN);
        (void)ImGui::InputTextWithHint("##name", "a name", &name_);
        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            if (ecs::name* const own = world_.get<ecs::name>(e)) { own->text = name_; }
            else { world_.add(e, ecs::name{name_}); }
            commit_ = "rename";
        }

        for (const component_type& t : types_.all()) { draw_component(e, t); }
        if (const unread_components* const u = world_.get<unread_components>(e))
        {
            ImGui::SeparatorText("not known here, and kept");
            ImGui::TextUnformatted(u->text.c_str());
        }

        ImGui::Spacing();
        if (ImGui::BeginCombo("##add", "add ..."))
        {
            for (const component_type& t : types_.all())
            {
                if (t.find(world_, e) == nullptr && ImGui::Selectable(std::string(t.name).c_str()))
                {
                    later([this, e, &t] { session_.add_component(e, t); });
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
    }
    ImGui::End();
}

// ---- The rest -----------------------------------------------------------------------------------------

void world_editor::save(const std::string& file)
{
    if (!session_.problems().empty())
    {
        ask_ = true;
        return;
    }
    message = session_.save(file.c_str()) ? "saved" : "NOT saved: see the log";
}

void world_editor::shortcuts(const std::string& file)
{
    // Global: they work wherever the focus is, but not while a text field wants the same keys.
    const auto pressed = [](ImGuiKeyChord k) { return ImGui::Shortcut(k, ImGuiInputFlags_RouteGlobal); };
    const entity e = session_.selected();
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_Z))
    {
        later([this] { session_.undo(); });
    }
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_Y) || pressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z))
    {
        later([this] { session_.redo(); });
    }
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_S)) { save(file); }
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_D))
    {
        later([this, e] { (void)session_.duplicate(e); });
    }
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_C) && e.valid()) { (void)SDL_SetClipboardText(session_.copy(e).c_str()); }
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_V))
    {
        later([this] { (void)session_.paste(ImGui::GetClipboardText()); });
    }
    if (pressed(ImGuiKey_Delete))
    {
        later([this, e] { session_.remove(e); });
    }
    if (handles != nullptr)
    {
        if (pressed(ImGuiKey_W)) { handles->mode = gizmo_mode::move; }
        if (pressed(ImGuiKey_E)) { handles->mode = gizmo_mode::turn; }
        if (pressed(ImGuiKey_R)) { handles->mode = gizmo_mode::scale; }
        if (pressed(ImGuiKey_X)) { handles->own_axes = !handles->own_axes; }
    }
}

void world_editor::draw(const std::string& file)
{
    ENGINE_ZONE("editor");
    shortcuts(file);
    draw_tree(file);
    draw_things(session_.selected());

    if (std::exchange(ask_, false)) { ImGui::OpenPopup("Something will be lost"); }
    if (ImGui::BeginPopupModal("Something will be lost", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("These lines of the file were not understood, and a new file will not have them:");
        for (const scene_problem& p : session_.problems()) { ImGui::BulletText("line %d: %s", p.line, p.what.c_str()); }
        if (ImGui::Button("Save all the same"))
        {
            message = session_.save(file.c_str()) ? "saved" : "NOT saved: see the log";
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Leave it")) { ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }

    if (const std::string what = std::exchange(commit_, {}); !what.empty())
    {
        message.clear();   // "saved" was about something else
        session_.commit(what);
    }
    if (const std::function<void()> f = std::exchange(later_, nullptr))
    {
        message.clear();
        f();
    }
}

} // namespace engine
