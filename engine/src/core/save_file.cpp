// engine/src/core/save_file.cpp — see save_file.hpp. Lesson 9.8.
#include <engine/core/save_file.hpp>

#include <engine/core/log.hpp>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>

#include <string>

namespace engine {
namespace {

/// This is `SDL_SaveFile` with its answers listened to. That one (in SDL 3.4.12) is content when
/// the last byte is in a buffer. On a full disk it is the emptying of the buffer that fails, and it
/// says "saved" with half a file. `SDL_FlushIO` empties it and waits for the disk.
bool write_whole(const char* path, std::string_view bytes)
{
    SDL_IOStream* const io = SDL_IOFromFile(path, "wb");
    if (io == nullptr) { return false; }
    const bool written = SDL_WriteIO(io, bytes.data(), bytes.size()) == bytes.size() && SDL_FlushIO(io);
    return SDL_CloseIO(io) && written;   // it must be closed either way
}

} // namespace

bool save_file(const char* path, std::string_view bytes)
{
    // Beside the old one, and then over it. Opening the old one for writing would empty it first,
    // and from then until the end there would be no copy at all.
    const std::string beside = std::string(path) + ".new";
    if (write_whole(beside.c_str(), bytes) && SDL_RenamePath(beside.c_str(), path)) { return true; }
    ENGINE_LOG_ERROR(log_core, "%s: not saved: %s", path, SDL_GetError());
    (void)SDL_RemovePath(beside.c_str());
    return false;
}

} // namespace engine
