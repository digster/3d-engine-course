// engine/src/scene/scene_file.cpp — see scene_file.hpp. Lesson 9.8.
#include <engine/scene/scene_file.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/arena.hpp>
#include <engine/core/log.hpp>
#include <engine/core/save_file.hpp>
#include <engine/core/text_tree.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/euler.hpp>

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace engine {
namespace {

using ecs::entity;

constexpr double k_degree = std::numbers::pi / 180.0;
constexpr std::string_view k_entity = "entity";   // the one line that is not a component
constexpr int k_deepest = k_text_depth / 2;       // entities in entities; the rest is for what they have

constexpr std::string_view k_filters[] = {"nearest", "linear"};
constexpr std::string_view k_addressing[] = {"repeat", "mirrored_repeat", "clamp_to_edge"};
constexpr std::string_view k_origins[] = {"centre", "corner"};
constexpr std::string_view k_alpha_modes[] = {"opaque", "mask", "blend"};
constexpr std::string_view k_lamp_kinds[] = {"point", "spot"};

[[nodiscard]] std::string quoted(std::string_view s) { return "'" + std::string(s) + "'"; }

/// How many letters to change, add or take away to turn one word into the other.
[[nodiscard]] std::size_t distance(std::string_view a, std::string_view b)
{
    std::vector<std::size_t> row(b.size() + 1);
    for (std::size_t j = 0; j <= b.size(); ++j) { row[j] = j; }
    for (std::size_t i = 1; i <= a.size(); ++i)
    {
        std::size_t corner = std::exchange(row[0], i);
        for (std::size_t j = 1; j <= b.size(); ++j)
        {
            const std::size_t changed = corner + (a[i - 1] != b[j - 1] ? 1 : 0);
            corner = std::exchange(row[j], std::min({changed, row[j] + 1, row[j - 1] + 1}));
        }
    }
    return row[b.size()];
}

/// ", did you mean 'position'?", if one of the names is close to what somebody typed.
template <typename Names>
[[nodiscard]] std::string suggestion(std::string_view typed, const Names& names)
{
    std::string_view best;
    std::size_t least = 3;   // up to two letters: more, and it is another word
    if (typed.size() > 40) { return {}; }
    for (const auto& n : names)
    {
        const std::size_t d = distance(typed, n.name);
        if (d < least && d < typed.size())
        {
            least = d;
            best = n.name;
        }
    }
    return best.empty() ? std::string{} : ", did you mean " + quoted(best) + "?";
}

// ---- Writing --------------------------------------------------------------------------------------

class scene_writer
{
public:
    scene_writer(ecs::registry& world, const asset_store& assets, const component_types& types, scene_report& report)
        : world_(world),
          assets_(assets),
          types_(types),
          report_(report)
    {
    }

    std::string run(entity only)
    {
        if (!only.valid()) { nobody_forgotten(); }
        sort_entities();
        name_those_referred_to();
        if (only.valid())
        {
            out_.node("scene").number(static_cast<float>(k_scene_version));
            write(only, 0);
            return out_.take();
        }

        out_.node("scene").number(static_cast<float>(k_scene_version));
        for (const entity e : roots_) { write(e, 0); }
        if (static_cast<std::size_t>(report_.entities) != wanted_)
        {
            problem(std::to_string(wanted_ - static_cast<std::size_t>(report_.entities))
                    + " entities hang on one that is not written, on each other in a circle, or too deep: they are not in the file");
        }
        return out_.take();
    }

private:
    void problem(std::string what) { report_.problems.push_back({0, std::move(what)}); }

    /// A component without a description would vanish at the next save, and nobody would know.
    void nobody_forgotten()
    {
        world_.each_pool([&](ecs::component_id id, const ecs::pool_base& p) {
            if (p.size() > 0 && !types_.knows(id))
            {
                problem(std::to_string(p.size()) + " of " + quoted(p.type_name()) + ", which nobody has described: not written");
            }
        });
    }

    /// In the order of their numbers. A world that was read from a file gave them out in the order
    /// of the file, so it is written in that order again.
    void sort_entities()
    {
        const ecs::entity_allocator& all = world_.entities();
        for (std::uint32_t i = 0; i < all.slot_count(); ++i)
        {
            const entity e = ecs::make_entity(i, all.generation_of(i));
            if (!all.alive(e) || world_.has<generated>(e)) { continue; }
            ++wanted_;
            const ecs::parent* const p = world_.get<ecs::parent>(e);
            if (p != nullptr && all.alive(p->value)) { children_.emplace_back(p->value.index(), e); }
            else { roots_.push_back(e); }
        }
        std::sort(children_.begin(), children_.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second.index() < b.second.index(); });
    }

    /// A reference is a name, so what is referred to needs one that nobody else has. If it has
    /// none, or another has it as well, it gets one in the file.
    void name_those_referred_to()
    {
        std::vector<entity> targets;
        for (const component_type& t : types_.all())
        {
            for (const field_type& f : t.fields)
            {
                if (f.kind != field_kind::entity) { continue; }
                const auto look = [&](entity e) {
                    const void* const c = t.find(world_, e);
                    const entity target = c != nullptr ? *static_cast<const entity*>(f.in(c)) : ecs::null_entity;
                    if (world_.alive(target) && !world_.has<generated>(target)) { targets.push_back(target); }
                };
                for (const entity e : roots_) { look(e); }
                for (const auto& [above, e] : children_) { look(e); }
            }
        }
        if (targets.empty()) { return; }

        std::unordered_map<std::string, int> used;
        std::unordered_set<std::string> taken;
        world_.view<ecs::name>().each([&](entity e, const ecs::name& n) { used[n.text] += world_.has<generated>(e) ? 0 : 1; });
        std::sort(targets.begin(), targets.end(), [](entity a, entity b) { return a.index() < b.index(); });
        targets.erase(std::unique(targets.begin(), targets.end()), targets.end());
        for (const entity e : targets)
        {
            const ecs::name* const n = world_.get<ecs::name>(e);
            const std::string base = n != nullptr && !n->text.empty() ? n->text : "unnamed";
            const bool its_own = n != nullptr && !n->text.empty() && used[n->text] == 1;
            std::string label = base;
            for (int k = 2; !its_own && (used.contains(label) || taken.contains(label)); ++k) { label = base + " " + std::to_string(k); }
            taken.insert(label);
            labels_[e.bits] = std::move(label);
        }
    }

    void write(entity e, int depth)
    {
        if (depth == k_deepest) { return; }   // counted, and reported by `run`
        ++report_.entities;
        report_.order.push_back(e);
        if (depth == 0) { out_.gap(); }
        out_.node(k_entity);
        const ecs::name* const n = world_.get<ecs::name>(e);
        if (const auto it = labels_.find(e.bits); it != labels_.end()) { out_.word(it->second); }
        else if (n != nullptr && !n->text.empty()) { out_.word(n->text); }

        out_.open();
        for (const component_type& t : types_.all())
        {
            if (const void* const c = t.find(world_, e)) { write(t, c); }
        }
        if (const unread_components* const u = world_.get<unread_components>(e))
        {
            memory_.reset();
            const text_tree kept = parse_text(u->text, memory_);
            for (const text_node* k = kept.first; k != nullptr; k = k->next) { write_node(out_, *k); }
        }
        auto it = std::lower_bound(children_.begin(), children_.end(), e.index(), [](const auto& c, std::uint32_t i) { return c.first < i; });
        for (; it != children_.end() && it->first == e.index(); ++it) { write(it->second, depth + 1); }
        out_.close();
    }

    void write(const component_type& t, const void* c)
    {
        ++report_.components;
        out_.node(t.name);
        out_.open();
        for (const field_type& f : t.fields)
        {
            if (!is_default(f, f.in(c), f.in(t.fresh))) { write(t, f, f.in(c)); }
        }
        out_.close();
    }

    [[nodiscard]] static bool is_default(const field_type& f, const void* a, const void* b)
    {
        switch (f.kind)
        {
        case field_kind::text: return *static_cast<const std::string*>(a) == *static_cast<const std::string*>(b);
        case field_kind::number:
        case field_kind::angle:
        case field_kind::vec3:
        case field_kind::colour:
        case field_kind::rotation:
        {
            float x[4]{};
            float y[4]{};
            std::memcpy(x, a, f.size);
            std::memcpy(y, b, f.size);
            return std::equal(x, x + 4, y);   // and not memcmp: 0 and -0 are one number, and we write "0"
        }
        default: return std::memcmp(a, b, f.size) == 0;
        }
    }

    void write(const component_type& t, const field_type& f, const void* at)
    {
        const auto missing = [&](const char* what) { problem(std::string(t.name) + "." + std::string(f.name) + " " + what + ": left out"); };
        float v[4]{};
        const auto numbers = [&](std::size_t n, double unit = 1.0) {
            std::memcpy(v, at, n * sizeof(float));
            if (!std::all_of(v, v + n, [](float x) { return std::isfinite(x); }))
            {
                missing("is not a number");
                return;
            }
            out_.node(f.name);
            for (std::size_t i = 0; i < n; ++i) { out_.number(v[i], unit); }
        };
        const auto called = [&](std::string_view name, const char* otherwise) {
            if (name.empty()) { missing(otherwise); }
            else { out_.node(f.name).word(name); }
        };
        switch (f.kind)
        {
        case field_kind::yes_no:   out_.node(f.name).word(*static_cast<const bool*>(at) ? "yes" : "no"); break;
        case field_kind::whole:    out_.node(f.name).word(std::to_string(*static_cast<const int*>(at))); break;
        case field_kind::number:   numbers(1); break;
        case field_kind::angle:    numbers(1, k_degree); break;
        case field_kind::vec3:
        case field_kind::colour:   numbers(3); break;
        case field_kind::rotation: numbers(4); break;
        case field_kind::text:     out_.node(f.name).word(*static_cast<const std::string*>(at)); break;
        case field_kind::tint:
        {
            const Uint32 argb = *static_cast<const Uint32*>(at);
            char hex[12];
            if ((argb >> 24) == 0xFFu) { SDL_snprintf(hex, sizeof hex, "#%06x", static_cast<unsigned>(argb & 0xFFFFFFu)); }
            else { SDL_snprintf(hex, sizeof hex, "#%08x", static_cast<unsigned>(argb)); }
            out_.node(f.name).word(hex);
            break;
        }
        case field_kind::choice:
        {
            int i = 0;
            std::memcpy(&i, at, sizeof i);
            called(i >= 0 && static_cast<std::size_t>(i) < f.choices.size() ? f.choices[static_cast<std::size_t>(i)] : std::string_view{}, "has a value without a name");
            break;
        }
        case field_kind::entity:
        {
            const auto it = labels_.find(static_cast<const entity*>(at)->bits);
            called(it != labels_.end() ? std::string_view(it->second) : std::string_view{}, "refers to something that is not in the file");
            break;
        }
        case field_kind::mesh:       called(assets_.name_of(*static_cast<const mesh_handle*>(at)), "is a mesh without a name"); break;
        case field_kind::colour_map:
        case field_kind::data_map:   called(assets_.name_of(*static_cast<const texture_handle*>(at)), "is a texture without a name"); break;
        }
    }

    ecs::registry& world_;
    const asset_store& assets_;
    const component_types& types_;
    scene_report& report_;
    text_writer out_;
    arena memory_;
    std::size_t wanted_ = 0;
    std::vector<entity> roots_;
    std::vector<std::pair<std::uint32_t, entity>> children_;   ///< by the parent's index
    std::unordered_map<std::uint32_t, std::string> labels_;    ///< the names of those referred to
};

// ---- Reading --------------------------------------------------------------------------------------

class scene_reader
{
public:
    scene_reader(ecs::registry& world, asset_store& assets, const component_types& types)
        : world_(world),
          assets_(assets),
          types_(types)
    {}

    scene_report run(std::string_view text, entity below)
    {
        const text_tree tree = parse_text(text, memory_);
        if (!tree.ok())
        {
            problem(tree.error_line, tree.error);
            return std::move(report_);
        }
        const text_node* n = tree.first;
        double version = 0.0;
        if (n == nullptr || n->name != "scene" || n->values.size() != 1 || !read_number(n->values[0], version))
        {
            problem(n != nullptr ? n->line : 1, "this is not a scene: it must begin with 'scene " + std::to_string(k_scene_version) + "'");
            return std::move(report_);
        }
        if (version != k_scene_version)
        {
            problem(n->line, "version " + std::string(n->values[0]) + " of the format, and this program reads " + std::to_string(k_scene_version));
            return std::move(report_);
        }
        for (n = n->next; n != nullptr; n = n->next)
        {
            if (n->name == k_entity) { read_entity(*n, below); }
            else { problem(n->line, "expected an entity and found " + quoted(n->name)); }
        }
        join_references();
        for (const auto& [e, line] : models_) { put_model(e, line); }
        return std::move(report_);
    }

private:
    struct reference
    {
        entity from;
        const component_type* type;
        const field_type* field;
        std::string_view name;
        int line;
    };

    void problem(int line, std::string what) { report_.problems.push_back({line, std::move(what)}); }

    void read_entity(const text_node& n, entity above)
    {
        const entity e = world_.create();
        if (!e.valid())
        {
            problem(n.line, "the world has no room for another entity");
            return;
        }
        ++report_.entities;
        report_.order.push_back(e);
        if (!n.values.empty())
        {
            world_.add(e, ecs::name{std::string(n.values[0])});
            const auto [it, first] = by_name_.try_emplace(n.values[0], e);
            if (!first) { it->second = ecs::null_entity; }   // two of them: nobody can refer to either
        }
        if (n.values.size() > 1) { problem(n.line, "an entity has one name; put it in quotes if there is a space in it"); }
        if (above.valid()) { world_.add(e, ecs::parent{above}); }

        text_writer unknown;
        for (const text_node* c = n.first; c != nullptr; c = c->next)
        {
            if (c->name == k_entity) { read_entity(*c, e); }
            else if (const component_type* const t = types_.find(c->name)) { read_component(*t, *c, e); }
            else
            {
                problem(c->line, "no component is called " + quoted(c->name) + suggestion(c->name, types_.all()) + " (kept as it is)");
                write_node(unknown, *c);
            }
        }
        if (std::string kept = unknown.take(); !kept.empty()) { world_.add(e, unread_components{std::move(kept)}); }
        if (world_.has<transform>(e)) { world_.add(e, ecs::world_transform{}); }
        if (world_.has<model_instance>(e)) { models_.emplace_back(e, n.line); }
    }

    void read_component(const component_type& t, const text_node& n, entity e)
    {
        if (t.find(world_, e) != nullptr)
        {
            problem(n.line, "this entity has " + quoted(t.name) + " already");
            return;
        }
        void* const c = t.add(world_, e);
        ++report_.components;
        if (!n.values.empty()) { problem(n.line, quoted(t.name) + " has fields, and they stand in braces"); }
        for (const text_node* v = n.first; v != nullptr; v = v->next)
        {
            const field_type* const f = t.field(v->name);
            if (f == nullptr)
            {
                problem(v->line, quoted(t.name) + " has no field " + quoted(v->name) + suggestion(v->name, t.fields));
                continue;
            }
            if (v->first != nullptr)
            {
                problem(v->line, quoted(v->name) + " has a value and no braces");
                continue;
            }
            if (std::string wrong = read_field(t, *f, f->at(c), *v, e); !wrong.empty()) { problem(v->line, std::string(t.name) + "." + std::string(f->name) + ": " + wrong); }
        }
    }

    /// Read the value, or say what is wrong with it and leave the field as it was.
    std::string read_field(const component_type& t, const field_type& f, void* at, const text_node& n, entity e)
    {
        const auto numbers = [&](std::size_t count, double unit = 1.0) -> std::string {
            float v[4]{};
            if (n.values.size() != count) { return std::to_string(count) + " number(s) expected, and here are " + std::to_string(n.values.size()) + " value(s)"; }
            for (std::size_t i = 0; i < count; ++i)
            {
                double d = 0.0;
                if (!read_number(n.values[i], d) || std::fabs(d * unit) > 3.4e38) { return quoted(n.values[i]) + " is not a number"; }
                v[i] = static_cast<float>(d * unit);
            }
            std::memcpy(at, v, count * sizeof(float));
            return {};
        };
        if (f.kind == field_kind::vec3 || f.kind == field_kind::colour) { return numbers(3); }
        if (f.kind == field_kind::rotation) { return n.values.size() == 3 ? read_angles(at, n) : read_quaternion(at, numbers); }
        if (n.values.size() != 1) { return "one value expected, and here are " + std::to_string(n.values.size()); }
        const std::string_view w = n.values[0];
        switch (f.kind)
        {
        case field_kind::yes_no:
            if (w != "yes" && w != "no") { return "'yes' or 'no', and not " + quoted(w); }
            *static_cast<bool*>(at) = w == "yes";
            return {};
        case field_kind::whole:
        {
            double d = 0.0;
            if (!read_number(w, d) || d != std::floor(d) || std::fabs(d) > 2147483647.0) { return quoted(w) + " is not a whole number"; }
            *static_cast<int*>(at) = static_cast<int>(d);
            return {};
        }
        case field_kind::number: return numbers(1);
        case field_kind::angle:  return numbers(1, k_degree);
        case field_kind::text:   *static_cast<std::string*>(at) = std::string(w); return {};
        case field_kind::tint:   return read_tint(at, w);
        case field_kind::choice:
        {
            const auto it = std::find(f.choices.begin(), f.choices.end(), w);
            if (it == f.choices.end())
            {
                std::string all;
                for (const std::string_view c : f.choices) { all += (all.empty() ? "" : ", ") + std::string(c); }
                return quoted(w) + " is none of " + all;
            }
            const int i = static_cast<int>(it - f.choices.begin());
            std::memcpy(at, &i, sizeof i);
            return {};
        }
        case field_kind::entity: references_.push_back({e, &t, &f, w, n.line}); return {};
        case field_kind::mesh:
        {
            const mesh_handle h = find_mesh(w);
            if (!h.valid()) { return "there is no mesh " + quoted(w); }
            *static_cast<mesh_handle*>(at) = h;
            return {};
        }
        case field_kind::colour_map:
        case field_kind::data_map:
        {
            const texture_handle h = find_texture(w, f.kind == field_kind::colour_map ? texel_space::srgb : texel_space::linear);
            if (!h.valid()) { return "there is no picture " + quoted(w); }
            *static_cast<texture_handle*>(at) = h;
            return {};
        }
        case field_kind::vec3:
        case field_kind::colour:
        case field_kind::rotation: break;
        }
        return {};
    }

    /// Three angles in degrees, about x, y and z, for people. The writer always writes four numbers,
    /// because a rotation that goes through angles comes back a little different (7.2).
    static std::string read_angles(void* at, const text_node& n)
    {
        float a[3]{};
        for (std::size_t i = 0; i < 3; ++i)
        {
            double d = 0.0;
            if (!read_number(n.values[i], d) || std::fabs(d) > 1.0e6) { return quoted(n.values[i]) + " is not an angle"; }
            a[i] = static_cast<float>(d * k_degree);
        }
        *static_cast<quat*>(at) = quat_from_euler({.yaw = a[1], .pitch = a[0], .roll = a[2]});
        return {};
    }

    template <typename Numbers>
    static std::string read_quaternion(void* at, const Numbers& numbers)
    {
        const quat before = *static_cast<const quat*>(at);
        if (std::string wrong = numbers(4); !wrong.empty()) { return wrong; }
        quat& q = *static_cast<quat*>(at);
        const float n = length_squared(q);
        if (!(n > 1.0e-6f) || !std::isfinite(n))
        {
            q = before;
            return "four numbers that are not a rotation";
        }
        // Ours are of length one already, and stay as they are, to the last bit. People round.
        if (std::fabs(n - 1.0f) > 1.0e-5f) { q = normalised(q); }
        return {};
    }

    static std::string read_tint(void* at, std::string_view w)
    {
        Uint32 v = 0;
        bool good = (w.size() == 7 || w.size() == 9) && w[0] == '#';
        for (const char c : w.substr(good ? 1 : w.size()))
        {
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                                     : c >= 'A' && c <= 'F'     ? c - 'A' + 10
                                                                                : -1;
            good = good && d >= 0;
            v = (v << 4) | static_cast<Uint32>(std::max(d, 0));
        }
        if (!good) { return "a colour is '#' and six digits from 0 to f, and not " + quoted(w); }
        *static_cast<Uint32*>(at) = w.size() == 7 ? v | 0xFF000000u : v;
        return {};
    }

    /// By its name in the store. If it is not there, from the file the name begins with.
    mesh_handle find_mesh(std::string_view name)
    {
        if (const mesh_handle h = assets_.find_mesh(name); h.valid()) { return h; }
        if (const std::size_t mark = name.rfind('#'); mark != std::string_view::npos)
        {
            (void)assets_.load_model(name.substr(0, mark));
            return assets_.find_mesh(name);
        }
        return name.ends_with(".obj") ? assets_.load_mesh(name).handle : mesh_handle{};
    }

    texture_handle find_texture(std::string_view name, texel_space space)
    {
        if (const texture_handle h = assets_.find_texture(name, space); h.valid()) { return h; }
        if (const std::size_t mark = name.rfind(":image"); mark != std::string_view::npos)
        {
            (void)assets_.load_model(name.substr(0, mark));
            return assets_.find_texture(name, space);
        }
        return assets_.load_texture(name, space).handle;
    }

    /// Now that everybody is there.
    void join_references()
    {
        for (const reference& r : references_)
        {
            const auto it = by_name_.find(r.name);
            if (it == by_name_.end())
            {
                // Not in this text, which may be a part of a level. Then somebody who is there already.
                const entity e = ecs::find_named(world_, r.name);
                if (e.valid()) { *static_cast<entity*>(r.field->at(r.type->find(world_, r.from))) = e; }
                else { problem(r.line, "nothing here is called " + quoted(r.name)); }
            }
            else if (!it->second.valid()) { problem(r.line, "more than one thing in this file is called " + quoted(r.name)); }
            else { *static_cast<entity*>(r.field->at(r.type->find(world_, r.from))) = it->second; }
        }
    }

    void put_model(entity e, int line)
    {
        const std::string file = world_.get<model_instance>(e)->file;
        if (file.empty()) { return; }   // somebody has just added it in the editor, and has not said which (9.10)
        const model_load model = assets_.load_model(file);
        if (!model.ok())
        {
            problem(line, "the model " + quoted(file) + " could not be loaded");
            return;
        }
        add_model_parts(world_, e, assets_, model);
    }

    ecs::registry& world_;
    asset_store& assets_;
    const component_types& types_;
    arena memory_;   ///< the tree, and with it every string_view here
    scene_report report_;
    std::unordered_map<std::string_view, entity> by_name_;
    std::vector<reference> references_;
    std::vector<std::pair<entity, int>> models_;
};

} // namespace

void add_engine_components(component_types& types)
{
    types.add<transform>("transform", {field<&transform::position>("position"),
                                       field<&transform::rotation>("rotation"),
                                       field<&transform::scale>("scale")});
    types.add<model_instance>("model", {field<&model_instance::file>("file")});

    constexpr auto mat = &renderable::mat;
    types.add<renderable>("renderable", {field<&renderable::mesh>("mesh"),
                                         field<&renderable::closed>("closed"),
                                         field<mat, &material::tint>("tint"),
                                         field<mat, &material::surface, &microsurface::roughness>("roughness"),
                                         field<mat, &material::surface, &microsurface::metallic>("metallic"),
                                         field<mat, &material::surface, &microsurface::f0>("f0"),
                                         choice_field<mat, &material::mode>("mode", k_alpha_modes),
                                         field<mat, &material::alpha>("alpha"),
                                         field<mat, &material::alpha_cutoff>("alpha_cutoff"),
                                         field<mat, &material::emissive>("emissive"),
                                         map_field<mat, &material::albedo_map>("albedo_map", texel_space::srgb),
                                         field<mat, &material::albedo_factor>("albedo_factor"),
                                         map_field<mat, &material::normal_map>("normal_map", texel_space::linear),
                                         field<mat, &material::normal_scale>("normal_scale"),
                                         map_field<mat, &material::metallic_roughness_map>("metallic_roughness_map", texel_space::linear),
                                         map_field<mat, &material::occlusion_map>("occlusion_map", texel_space::linear),
                                         field<mat, &material::occlusion_strength>("occlusion_strength"),
                                         map_field<mat, &material::emissive_map>("emissive_map", texel_space::srgb),
                                         choice_field<mat, &material::samp, &sampler::texel_filter>("filter", k_filters),
                                         choice_field<mat, &material::samp, &sampler::mip_filter>("mip_filter", k_filters),
                                         field<mat, &material::samp, &sampler::mip_bias>("mip_bias"),
                                         field<mat, &material::samp, &sampler::max_anisotropy>("max_anisotropy"),
                                         choice_field<mat, &material::samp, &sampler::address_u>("address_u", k_addressing),
                                         choice_field<mat, &material::samp, &sampler::address_v>("address_v", k_addressing),
                                         choice_field<mat, &material::samp, &sampler::origin>("texel_origin", k_origins)});
    types.add<local_light>("lamp", {choice_field<&local_light::kind>("kind", k_lamp_kinds),
                                    field<&local_light::position>("position"),
                                    field<&local_light::direction>("direction"),
                                    field<&local_light::colour>("colour"),
                                    field<&local_light::intensity>("intensity"),
                                    field<&local_light::range>("range"),
                                    angle_field<&local_light::inner_angle>("inner_angle"),
                                    angle_field<&local_light::outer_angle>("outer_angle"),
                                    field<&local_light::casts_shadow>("casts_shadow"),
                                    field<&local_light::clear>("clear")});
    types.add<directional_light>("sun", {field<&directional_light::direction>("direction"),
                                         field<&directional_light::colour>("colour"),
                                         field<&directional_light::irradiance>("irradiance")});
    types.add<sky_settings>("sky", {field<&sky_settings::zenith>("zenith"),
                                    field<&sky_settings::horizon>("horizon"),
                                    field<&sky_settings::ground>("ground"),
                                    field<&sky_settings::ground_horizon>("ground_horizon"),
                                    field<&sky_settings::sun_direction>("sun_direction"),
                                    field<&sky_settings::sun_radiance>("sun_radiance"),
                                    field<&sky_settings::sun_angular_radius_deg>("sun_radius")});   // in degrees already
    types.add<ecs::camera>("camera", {angle_field<&ecs::camera::fovy>("fovy"),
                                      field<&ecs::camera::near_plane>("near_plane"),
                                      field<&ecs::camera::far_plane>("far_plane")});
    types.add<ecs::active_camera>("active_camera");

    // Written in another way, or not at all because it follows from the rest.
    types.skip<ecs::name>().skip<ecs::parent>().skip<unread_components>();
    types.skip<ecs::world_transform>().skip<generated>();
}

std::string write_scene(ecs::registry& world, const asset_store& assets, const component_types& types, scene_report& report, entity only)
{
    ENGINE_ZONE("write scene");
    return scene_writer(world, assets, types, report).run(only);
}

scene_report read_scene(std::string_view text, ecs::registry& world, asset_store& assets, const component_types& types, entity below)
{
    ENGINE_ZONE("read scene");
    return scene_reader(world, assets, types).run(text, below);
}

bool save_scene(const char* path, ecs::registry& world, const asset_store& assets, const component_types& types)
{
    scene_report report;
    const std::string text = write_scene(world, assets, types, report);
    for (const scene_problem& p : report.problems) { ENGINE_LOG_WARN(log_asset, "%s: %s", path, p.what.c_str()); }
    return save_file(path, text);
}

scene_report load_scene(std::string_view name, ecs::registry& world, asset_store& assets, const component_types& types)
{
    scene_report report;
    const resolved_path where = assets.paths().resolve(name);
    std::size_t size = 0;
    void* const data = where.ok() ? SDL_LoadFile(where.path.c_str(), &size) : nullptr;
    if (data == nullptr)
    {
        report.problems.push_back({0, "there is no scene " + quoted(name)});
        ENGINE_LOG_ERROR(log_asset, "%s", report.problems.back().what.c_str());
        return report;
    }
    report = read_scene({static_cast<const char*>(data), size}, world, assets, types);
    SDL_free(data);
    for (const scene_problem& p : report.problems) { ENGINE_LOG_WARN(log_asset, "%s:%d: %s", where.path.c_str(), p.line, p.what.c_str()); }
    return report;
}

} // namespace engine
