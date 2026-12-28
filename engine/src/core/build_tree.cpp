// engine/src/core/build_tree.cpp — see build_tree.hpp. Lesson 9.9.
#include <engine/core/build_tree.hpp>

#include <engine/core/arena.hpp>
#include <engine/core/text_tree.hpp>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>

namespace engine {
namespace {

build_tree read_note()
{
    build_tree out;
    const char* const base = SDL_GetBasePath();
    std::size_t size = 0;
    void* const data = base != nullptr ? SDL_LoadFile((std::string(base) + "build_tree.txt").c_str(), &size) : nullptr;
    if (data == nullptr) { return out; }

    arena memory;
    const text_tree t = parse_text({static_cast<const char*>(data), size}, memory);
    for (const text_node* n = t.first; n != nullptr; n = n->next)
    {
        if (n->values.size() != 1) { continue; }
        const std::string value(n->values[0]);
        if (n->name == "source") { out.source = value; }
        if (n->name == "build") { out.build = value; }
        if (n->name == "cmake") { out.cmake = value; }
        if (n->name == "config") { out.config = value; }
        if (n->name == "shaders") { out.shaders = value; }
        if (n->name == "shaders_done") { out.shaders_done = value; }
    }
    SDL_free(data);

    // The source may have been moved or deleted since.
    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(out.source.c_str(), &info) || info.type != SDL_PATHTYPE_DIRECTORY) { return {}; }
    return out;
}

} // namespace

const build_tree& this_build()
{
    static const build_tree note = read_note();
    return note;
}

} // namespace engine
