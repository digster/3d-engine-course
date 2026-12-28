// engine/include/engine/core/file_watcher.hpp — which of these files has changed?
//
// Lesson 9.9. It asks for the time and the size of each file, a few at a time, and that is all.
// Every system also has a way to be TOLD (inotify, ReadDirectoryChangesW, FSEvents), three
// different ones with their own surprises; for the hundred files of a program under development
// asking costs less than a thousandth of a frame (the lesson measures it), and works the same everywhere.
//
// A file is reported when it has changed AND has then been left alone for a moment. A program that
// saves does it in steps, and whoever reads at the first sign of life reads half a file.
#pragma once

#include <SDL3/SDL_stdinc.h>

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

/// Which of these files have changed? It asks the system about a few of them in each frame. See the top of this file.
class file_watcher
{
public:
    /// Look at each file once in `every` nanoseconds, and report a change when nothing has
    /// happened for `still`.
    explicit file_watcher(Uint64 every = 250'000'000, Uint64 still = 100'000'000)
        : every_(every),
          still_(still)
    {}

    /// From now on, this file too. As it is now is not a change. It need not exist yet.
    void watch(std::string_view path);

    void forget_all();

    /// Once a frame, with a clock that does not run backwards. The files that have changed and
    /// come to rest since the last call; good until the next.
    std::span<const std::string> update(Uint64 now);

    [[nodiscard]] std::size_t size() const { return files_.size(); }

    /// How often it has asked the system about a file. For the curious, and for tests.
    [[nodiscard]] Uint64 questions() const { return questions_; }

private:
    struct state
    {
        Sint64 modified = 0;   ///< `SDL_Time`: nanoseconds since 1970, as exact as the disk's format
        Uint64 size = 0;
        bool there = false;
        [[nodiscard]] friend bool operator==(const state&, const state&) = default;
    };
    struct file
    {
        std::string path;
        state last;
        Uint64 moved_at = 0;   ///< when we last saw it change
        bool moving = false;   ///< and it has not been reported since
    };
    [[nodiscard]] state look(const std::string& path);
    void look_again(file& f, Uint64 now);

    Uint64 every_;
    Uint64 still_;
    std::vector<file> files_;
    std::vector<std::string> changed_;
    std::size_t next_ = 0;     ///< whose turn it is
    Uint64 before_ = 0;
    double owed_ = 0.0;        ///< how many we should have looked at by now
    Uint64 questions_ = 0;
};

} // namespace engine
