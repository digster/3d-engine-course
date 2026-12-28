// engine/include/engine/core/timeline.hpp — what happened when, and on which thread.
//
// Lesson 9.6. `profiler` (3.10) adds up what the parts of a frame cost. It cannot show that a
// worker slept while there was work, or that two things happened at once. This writes down a
// beginning and an end for every zone, on every thread, and saves them as a picture:
//
//     void draw_things()
//     {
//         ENGINE_ZONE("draw things");      // until the end of this scope
//         ...
//     }
//
//     engine::timeline::start();
//     ...a few frames...
//     engine::timeline::stop();
//     engine::timeline::save("frame.json");   // drop it on https://ui.perfetto.dev
//
// Zones may lie inside zones. The names must be literals: a pointer is stored and not a copy.
//
// WHAT IT COSTS is in the lesson: one look at a flag while nothing is being recorded, and two
// looks at the clock while something is. So put zones round things that take microseconds, and
// never inside a loop over pixels.
//
// THREADS. Each writes into a buffer of its own, and nobody waits for anybody (9.3). `start`,
// `stop`, `save` and the questions are for one thread, the one that wants to know.
#pragma once

#include <SDL3/SDL_stdinc.h>

#include <atomic>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace engine::timeline {

/// One zone that has ended.
struct event
{
    const char* name = nullptr;
    Uint64 begin = 0;   ///< nanoseconds, SDL_GetTicksNS
    Uint64 end = 0;
};

/// Forget what was recorded, and record. Each thread has room for `events_per_thread`; what does
/// not fit is counted and not kept.
void start(std::size_t events_per_thread = std::size_t{1} << 16);
void stop();

/// What this thread is called in the picture. The job system names its own.
void name_this_thread(const char* name);

/// What one thread did. Its events are in the order they ENDED, so a zone comes after those in it.
struct lane
{
    std::string thread;
    std::span<const event> events;
    std::size_t lost = 0;
};

/// Everything that has been recorded. The spans are good until the next `start`.
[[nodiscard]] std::vector<lane> lanes();

/// All zones of one name on all threads.
struct total
{
    const char* name = nullptr;
    int count = 0;
    Uint64 whole = 0;   ///< nanoseconds, with what is inside
    Uint64 self = 0;    ///< and without
    Uint64 longest = 0;
};

/// The totals, by `self`, the largest first: the place to look.
[[nodiscard]] std::vector<total> totals();

/// Write the Chrome trace format, which ui.perfetto.dev and chrome://tracing open.
[[nodiscard]] bool save(const char* path);

namespace detail {

extern std::atomic<bool> recording;
[[nodiscard]] Uint64 now();
void write(const char* name, Uint64 begin);

} // namespace detail

/// True between `start` and `stop`.
[[nodiscard]] inline bool recording() { return detail::recording.load(std::memory_order_relaxed); }

/// For what is not a scope: a zone from `begin` (nanoseconds, SDL_GetTicksNS) until now.
inline void add(const char* name, Uint64 begin)
{
    if (recording()) { detail::write(name, begin); }
}

/// From here to the end of the scope. Use ENGINE_ZONE.
class zone
{
public:
    explicit zone(const char* name)
        : name_(recording() ? name : nullptr),
          begin_(name_ != nullptr ? detail::now() : 0)
    {}
    ~zone()
    {
        if (name_ != nullptr) { detail::write(name_, begin_); }
    }
    zone(const zone&) = delete;
    zone& operator=(const zone&) = delete;

private:
    const char* name_;
    Uint64 begin_;
};

} // namespace engine::timeline

#define ENGINE_ZONE_JOIN_(a, b) a##b
#define ENGINE_ZONE_NAME_(line) ENGINE_ZONE_JOIN_(engine_zone_, line)
#define ENGINE_ZONE(name) const ::engine::timeline::zone ENGINE_ZONE_NAME_(__LINE__)(name)
