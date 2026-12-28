// engine/src/core/file_watcher.cpp — see file_watcher.hpp. Lesson 9.9.
#include <engine/core/file_watcher.hpp>

#include <SDL3/SDL_filesystem.h>

#include <algorithm>

namespace engine {

void file_watcher::watch(std::string_view path)
{
    if (std::any_of(files_.begin(), files_.end(), [&](const file& f) { return f.path == path; })) { return; }
    file f;
    f.path = path;
    f.last = look(f.path);
    files_.push_back(std::move(f));
}

void file_watcher::forget_all()
{
    files_.clear();
    changed_.clear();
    next_ = 0;
}

file_watcher::state file_watcher::look(const std::string& path)
{
    ++questions_;
    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(path.c_str(), &info) || info.type != SDL_PATHTYPE_FILE) { return {}; }
    return {info.modify_time, info.size, true};
}

void file_watcher::look_again(file& f, Uint64 now)
{
    // Different, and not later: `git checkout` brings back a file with whatever time it pleases.
    if (const state s = look(f.path); s != f.last)
    {
        f.last = s;
        f.moved_at = now;
        f.moving = true;
    }
    else if (f.moving && now - f.moved_at >= still_)
    {
        f.moving = false;
        if (s.there) { changed_.push_back(f.path); }   // gone is not a change that anybody can read
    }
}

std::span<const std::string> file_watcher::update(Uint64 now)
{
    changed_.clear();
    if (files_.empty()) { return changed_; }

    // Those that are moving, every time: they are few, and somebody is waiting.
    for (file& f : files_)
    {
        if (f.moving) { look_again(f, now); }
    }

    // And of all of them as many as their turn has come for. Not all of them four times a second:
    // that would be the same number of questions, and one frame in fifteen would pay for them.
    owed_ = std::min(owed_ + static_cast<double>(files_.size()) * static_cast<double>(now - before_) / static_cast<double>(every_), static_cast<double>(files_.size()));
    before_ = now;
    for (; owed_ >= 1.0; owed_ -= 1.0)
    {
        next_ = (next_ + 1) % files_.size();
        if (!files_[next_].moving) { look_again(files_[next_], now); }
    }
    return changed_;
}

} // namespace engine
