// engine/src/core/user_files.cpp — see user_files.hpp. Lesson 9.12.
#include <engine/core/user_files.hpp>

#include <engine/core/log.hpp>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

namespace engine {

std::string user_directory()
{
    const char* const name = SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING);
    char* const path = SDL_GetPrefPath("", name != nullptr ? name : "engine");
    if (path == nullptr)
    {
        ENGINE_LOG_WARN(log_core, "no place to write to: %s", SDL_GetError());
        return {};
    }
    std::string out(path);
    SDL_free(path);
    return out;
}

std::string user_file(std::string_view name)
{
    std::string out = user_directory();
    if (!out.empty()) { out.append(name); }
    return out;
}

} // namespace engine
