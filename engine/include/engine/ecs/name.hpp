// engine/include/engine/ecs/name.hpp — what people call an entity.
//
// Lesson 9.8. An entity is a number, and the number is another one after every start. In a file, in
// an editor and in "open that door" we need something that stays.
#pragma once

#include <engine/ecs/registry.hpp>

#include <string>
#include <string_view>

namespace engine::ecs {

/// Two may have the same. A file wants them to differ only where something refers to them.
struct name
{
    std::string text;
};

/// The first entity called `wanted`, or null. It looks at every name: ask once and keep the entity.
[[nodiscard]] inline entity find_named(registry& world, std::string_view wanted)
{
    entity found = null_entity;
    world.view<name>().each([&](entity e, const name& n) {
        if (!found.valid() && n.text == wanted) { found = e; }
    });
    return found;
}

} // namespace engine::ecs
