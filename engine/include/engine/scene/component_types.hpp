// engine/include/engine/scene/component_types.hpp — what a component consists of, as data.
//
// Lesson 9.8. C++ forgets the names of things when it compiles. To write a `transform` to a file,
// or to show it in an editor (9.10), a program has to know that there is something called
// "position", that it is three numbers, and where it lies. So we tell it, once for each type:
//
//     types.add<transform>("transform", {field<&transform::position>("position"),
//                                        field<&transform::rotation>("rotation"),
//                                        field<&transform::scale>("scale")});
//
// From then on it is a list, and code that has never heard of `transform` can walk it. A game
// describes its own components in the same way, and they are saved like ours.
#pragma once

#include <engine/ecs/registry.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/texture.hpp>
#include <engine/math/quat.hpp>
#include <engine/math/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine {

/// What a field holds, and with it how it is written down.
enum class field_kind : std::uint8_t
{
    yes_no,       ///< `bool`:            yes
    whole,        ///< `int`:             8
    number,       ///< `float`:           0.35
    angle,        ///< `float`, radians:  40, in degrees
    vec3,         ///<                    1.5 0.6 1.2
    rotation,     ///< `quat`, w first:   0.969 0 0.247 0, or three angles in degrees
    colour,       ///< `linear_rgb`:      1 0.62 0.25
    tint,         ///< `Uint32`:          #6f6f71
    choice,       ///< an enumeration:    spot
    text,         ///< `std::string`:     "old lantern.glb"
    entity,       ///<                    the name of one
    mesh,         ///< `mesh_handle`:     the name it has in the asset store
    colour_map,   ///< `texture_handle`:  the name of a picture of colours
    data_map      ///< the same, of measurements (6.1): roughness, normals
};

/// One member of a component. The strings are literals: nobody copies them.
struct field_type
{
    std::string_view name;
    field_kind kind = field_kind::number;
    std::size_t size = 0;
    void* (*at)(void* component) = nullptr;           ///< where it lies in this one
    std::span<const std::string_view> choices{};      ///< for `choice`: the names, from 0
    std::string_view was{};                           ///< what older files call it

    [[nodiscard]] const void* in(const void* component) const { return at(const_cast<void*>(component)); }

    /// Give this field of `to` the value that it has in `from`, another component of the same type.
    void copy(void* to, const void* from) const
    {
        if (kind == field_kind::text) { *static_cast<std::string*>(at(to)) = *static_cast<const std::string*>(in(from)); }
        else { std::memcpy(at(to), in(from), size); }
    }
};

namespace detail {

template <typename M>
struct member_of;
template <typename T, typename V>
struct member_of<V T::*>
{
    using owner = T;
    using value = V;
};

/// `reach<&renderable::mat, &material::surface>(r)` is `&r->mat.surface`.
template <auto First, auto... Rest>
[[nodiscard]] auto* reach(typename member_of<decltype(First)>::owner* c)
{
    if constexpr (sizeof...(Rest) == 0) { return &(c->*First); }
    else { return reach<Rest...>(&(c->*First)); }
}

template <typename V>
[[nodiscard]] constexpr field_kind kind_of()
{
    if constexpr (std::is_same_v<V, bool>) { return field_kind::yes_no; }
    else if constexpr (std::is_same_v<V, int>) { return field_kind::whole; }
    else if constexpr (std::is_same_v<V, float>) { return field_kind::number; }
    else if constexpr (std::is_same_v<V, engine::vec3>) { return field_kind::vec3; }
    else if constexpr (std::is_same_v<V, quat>) { return field_kind::rotation; }
    else if constexpr (std::is_same_v<V, linear_rgb>) { return field_kind::colour; }
    else if constexpr (std::is_same_v<V, Uint32>) { return field_kind::tint; }
    else if constexpr (std::is_same_v<V, std::string>) { return field_kind::text; }
    else if constexpr (std::is_same_v<V, ecs::entity>) { return field_kind::entity; }
    else
    {
        static_assert(std::is_same_v<V, mesh_handle>, "no kind of field for this type: see choice, colour_map and data_map");
        return field_kind::mesh;
    }
}

} // namespace detail

/// A field that belongs to `T`, so that nobody can describe one type with the members of another.
template <typename T>
struct field_of : field_type
{
    /// This field had another name, and files from then can still be read.
    [[nodiscard]] field_of formerly(std::string_view old) const
    {
        field_of f = *this;
        f.was = old;
        return f;
    }
};

namespace detail {

template <auto First, auto... Rest>
[[nodiscard]] auto make_field(std::string_view name, field_kind kind)
{
    using owner = typename member_of<decltype(First)>::owner;
    using value = std::remove_pointer_t<decltype(reach<First, Rest...>(nullptr))>;
    field_of<owner> f;
    f.name = name;
    f.kind = kind;
    f.size = sizeof(value);
    f.at = [](void* c) -> void* { return reach<First, Rest...>(static_cast<owner*>(c)); };
    return f;
}

template <auto First, auto... Rest>
using value_at = std::remove_pointer_t<decltype(reach<First, Rest...>(nullptr))>;

} // namespace detail

/// A member, or with several arguments a member of a member: `field<&renderable::mat, &material::alpha>`.
template <auto First, auto... Rest>
[[nodiscard]] auto field(std::string_view name)
{
    return detail::make_field<First, Rest...>(name, detail::kind_of<detail::value_at<First, Rest...>>());
}

/// A `float` in radians. People think in degrees, so that is what the file has.
template <auto First, auto... Rest>
[[nodiscard]] auto angle_field(std::string_view name)
{
    static_assert(std::is_same_v<detail::value_at<First, Rest...>, float>);
    return detail::make_field<First, Rest...>(name, field_kind::angle);
}

/// An enumeration, with a name for each value from 0 on. In the file is the name: a number would
/// mean something else as soon as somebody puts a new value in the middle.
template <auto First, auto... Rest>
[[nodiscard]] auto choice_field(std::string_view name, std::span<const std::string_view> choices)
{
    static_assert(std::is_enum_v<detail::value_at<First, Rest...>> && sizeof(detail::value_at<First, Rest...>) == sizeof(int));
    auto f = detail::make_field<First, Rest...>(name, field_kind::choice);
    f.choices = choices;
    return f;
}

/// A picture of colours, or of measurements: the handle does not say which (6.1).
template <auto First, auto... Rest>
[[nodiscard]] auto map_field(std::string_view name, texel_space space)
{
    static_assert(std::is_same_v<detail::value_at<First, Rest...>, texture_handle>);
    return detail::make_field<First, Rest...>(name, space == texel_space::srgb ? field_kind::colour_map : field_kind::data_map);
}

/// One type of component: its name, its fields, and how to get at one in a world.
struct component_type
{
    std::string_view name;
    ecs::component_id id = 0;
    std::size_t size = 0;
    std::vector<field_type> fields;
    const void* fresh = nullptr;                                 ///< one as its constructor leaves it
    void* (*find)(ecs::registry&, ecs::entity) = nullptr;        ///< null if it has none
    void* (*add)(ecs::registry&, ecs::entity) = nullptr;         ///< a fresh one
    bool (*remove)(ecs::registry&, ecs::entity) = nullptr;

    /// The field with that name, or that once had it.
    [[nodiscard]] const field_type* field(std::string_view wanted) const
    {
        for (const field_type& f : fields)
        {
            if (f.name == wanted || (!f.was.empty() && f.was == wanted)) { return &f; }
        }
        return nullptr;
    }
};

/// All the types that a program saves, in the order in which they are written.
class component_types
{
public:
    template <typename T>
    component_types& add(std::string_view name, std::initializer_list<field_of<T>> fields = {})
    {
        static const T fresh{};
        component_type t;
        t.name = name;
        t.id = ecs::component_id_of<T>();
        t.size = sizeof(T);
        t.fields.assign(fields.begin(), fields.end());
        t.fresh = &fresh;
        t.find = [](ecs::registry& w, ecs::entity e) -> void* { return w.get<T>(e); };
        t.add = [](ecs::registry& w, ecs::entity e) -> void* { return w.add<T>(e, T{}); };
        t.remove = [](ecs::registry& w, ecs::entity e) { return w.remove<T>(e); };
        types_.push_back(std::move(t));
        return *this;
    }

    /// This one is not saved, and that is on purpose: it is worked out from others, or lives only
    /// while the program runs. Whatever is neither added nor skipped is a problem when saving.
    template <typename T>
    component_types& skip()
    {
        skipped_.push_back(ecs::component_id_of<T>());
        return *this;
    }

    [[nodiscard]] std::span<const component_type> all() const { return types_; }

    [[nodiscard]] const component_type* find(std::string_view name) const
    {
        const auto it = std::find_if(types_.begin(), types_.end(), [&](const component_type& t) { return t.name == name; });
        return it == types_.end() ? nullptr : &*it;
    }

    /// Whether anybody has said anything about this type.
    [[nodiscard]] bool knows(ecs::component_id id) const
    {
        return std::find(skipped_.begin(), skipped_.end(), id) != skipped_.end()
            || std::any_of(types_.begin(), types_.end(), [&](const component_type& t) { return t.id == id; });
    }

private:
    std::vector<component_type> types_;
    std::vector<ecs::component_id> skipped_;
};

/// The engine's own: transform, renderable, the lamps, the sun and the sky, camera, model.
void add_engine_components(component_types& types);

} // namespace engine
