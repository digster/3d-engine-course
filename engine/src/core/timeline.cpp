// engine/src/core/timeline.cpp — a buffer for each thread. Lesson 9.6.
//
// 9.3's rule of one owner: only its thread writes a buffer. How many events are ready is an
// atomic number, written AFTER them with `release` and read with `acquire`, so whoever sees the
// number sees the events. The list of buffers has a lock, taken once in the life of a thread.
#include <engine/core/timeline.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <memory>
#include <mutex>

namespace engine::timeline {

namespace detail {
std::atomic<bool> recording{false};
Uint64 now() { return SDL_GetTicksNS(); }
} // namespace detail

namespace {

struct buffer
{
    std::string thread;             // written once, under the lock
    std::vector<event> events;      // the owner makes it, at the first event of a recording
    std::atomic<std::size_t> ready{0};
    std::atomic<std::size_t> lost{0};
    std::atomic<unsigned> run{0};   // which recording this is from
};

std::mutex g_door;
// Never freed, on purpose. A thread may end before anybody asks what it did, and another (the
// sound device's) may still be running when the program's globals are being destroyed.
std::vector<std::unique_ptr<buffer>>& buffers()
{
    static auto* const all = new std::vector<std::unique_ptr<buffer>>;
    return *all;
}

std::atomic<unsigned> g_run{0};
std::atomic<std::size_t> g_room{0};
thread_local buffer* t_mine = nullptr;

buffer& mine()
{
    if (t_mine == nullptr)
    {
        auto b = std::make_unique<buffer>();
        t_mine = b.get();
        const std::scoped_lock hold(g_door);
        b->thread = "thread " + std::to_string(buffers().size() + 1);
        buffers().push_back(std::move(b));
    }
    return *t_mine;
}

} // namespace

void detail::write(const char* name, Uint64 begin)
{
    const Uint64 end = now();
    buffer& b = mine();
    const unsigned run = g_run.load(std::memory_order_acquire);
    if (b.run.load(std::memory_order_relaxed) != run)
    {
        // The first event of a new recording. What was here is from the last one.
        b.ready.store(0, std::memory_order_relaxed);
        b.lost.store(0, std::memory_order_relaxed);
        b.events.resize(g_room.load(std::memory_order_relaxed));
        b.run.store(run, std::memory_order_release);
    }
    const std::size_t i = b.ready.load(std::memory_order_relaxed);
    if (i == b.events.size())
    {
        b.lost.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    b.events[i] = {name, begin, end};
    b.ready.store(i + 1, std::memory_order_release);
}

void start(std::size_t events_per_thread)
{
    stop();
    g_room.store(std::max<std::size_t>(events_per_thread, 1), std::memory_order_relaxed);
    g_run.fetch_add(1, std::memory_order_release);
    detail::recording.store(true, std::memory_order_relaxed);
}

void stop() { detail::recording.store(false, std::memory_order_relaxed); }

void name_this_thread(const char* name)
{
    buffer& b = mine();
    const std::scoped_lock hold(g_door);
    b.thread = name;
}

std::vector<lane> lanes()
{
    std::vector<lane> out;
    const unsigned run = g_run.load(std::memory_order_relaxed);
    const std::scoped_lock hold(g_door);
    for (const auto& b : buffers())
    {
        if (b->run.load(std::memory_order_acquire) != run) { continue; }
        const std::size_t n = b->ready.load(std::memory_order_acquire);
        if (n > 0) { out.push_back({b->thread, std::span<const event>(b->events).first(n), b->lost.load(std::memory_order_relaxed)}); }
    }
    return out;
}

std::vector<total> totals()
{
    std::vector<total> out;
    std::vector<event> open;    // zones that contain the ones we have not reached yet
    for (const lane& l : lanes())
    {
        // From the last to the first: then a zone comes before what is inside it.
        std::vector<std::size_t> parents;
        open.clear();
        for (std::size_t i = l.events.size(); i-- > 0;)
        {
            const event& e = l.events[i];
            auto it = std::find_if(out.begin(), out.end(), [&](const total& t) { return t.name == e.name || SDL_strcmp(t.name, e.name) == 0; });
            if (it == out.end())
            {
                out.push_back({.name = e.name});
                it = out.end() - 1;
            }
            const std::size_t at = static_cast<std::size_t>(it - out.begin());
            const Uint64 took = e.end - e.begin;
            it->count += 1;
            it->whole += took;
            it->self += took;
            it->longest = std::max(it->longest, took);

            while (!open.empty() && e.begin < open.back().begin)
            {
                open.pop_back();
                parents.pop_back();
            }
            if (!parents.empty()) { out[parents.back()].self -= std::min(out[parents.back()].self, took); }
            open.push_back(e);
            parents.push_back(at);
        }
    }
    std::sort(out.begin(), out.end(), [](const total& a, const total& b) { return a.self > b.self; });
    return out;
}

bool save(const char* path)
{
    SDL_IOStream* const f = SDL_IOFromFile(path, "wb");
    if (f == nullptr) { return false; }
    const std::vector<lane> all = lanes();
    Uint64 first = ~Uint64{0};
    for (const lane& l : all)
    {
        for (const event& e : l.events) { first = std::min(first, e.begin); }
    }
    SDL_IOprintf(f, "{\"traceEvents\":[\n");
    for (std::size_t t = 0; t < all.size(); ++t)
    {
        SDL_IOprintf(f, "%s{\"ph\":\"M\",\"pid\":1,\"tid\":%d,\"name\":\"thread_name\",\"args\":{\"name\":\"%s\"}}", t == 0 ? "" : ",\n",
                     static_cast<int>(t), all[t].thread.c_str());
        for (const event& e : all[t].events)
        {
            // Microseconds, with the nanoseconds behind the point: that is the format's unit.
            const Uint64 at = e.begin - first;
            const Uint64 took = e.end - e.begin;
            SDL_IOprintf(f, ",\n{\"ph\":\"X\",\"pid\":1,\"tid\":%d,\"name\":\"%s\",\"ts\":%" SDL_PRIu64 ".%03u,\"dur\":%" SDL_PRIu64 ".%03u}",
                         static_cast<int>(t), e.name, at / 1000, static_cast<unsigned>(at % 1000), took / 1000, static_cast<unsigned>(took % 1000));
        }
    }
    SDL_IOprintf(f, "\n]}\n");
    return SDL_CloseIO(f);
}

} // namespace engine::timeline
