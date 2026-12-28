// engine/src/core/jobs.cpp — threads, and what they do when there is nothing to do.
//
// Lesson 9.4. One lock guards everything here, and it is taken a few times for each LOOP and
// never for a piece. Pieces are handed out by adding one to a number, which is why they may be
// small. The loops themselves live on the stacks of the threads that called `parallel_for`;
// nothing in this file allocates for one.
#include <engine/core/jobs.hpp>

#include <engine/core/assert.hpp>
#include <engine/core/block_pool.hpp>
#include <engine/core/denormals.hpp>
#include <engine/core/log.hpp>
#include <engine/core/spsc_queue.hpp>   // k_cache_line
#include <engine/core/timeline.hpp>

#include <SDL3/SDL.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace engine {

namespace {

/// How long a worker with nothing to do keeps looking before it goes to sleep. A frame has
/// several loops close together, and a thread that is asleep is ten or twenty microseconds away
/// (9.3 §6); one that is looking is not. Longer than the gaps in a frame would only heat the room.
constexpr Uint64 k_look_for_ns = 30'000;

/// Waking a thread costs the one that WAKES it several microseconds, and the thread arrives ten
/// or twenty later. So a loop wakes one for every this much work that is left in it, and a loop
/// with less than this wakes nobody. (Threads that are still looking join in for nothing.)
constexpr Uint64 k_worth_waking_ns = 50'000;

thread_local int t_thread = 0;

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)   // "padded due to alignment specifier": yes, that is what it is for
#endif

/// A `parallel_for` in progress. It lives on the stack of the thread that called it.
struct loop
{
    void (*call)(const void*, std::size_t, std::size_t);
    const void* body;
    std::size_t count;
    std::size_t grain;
    std::size_t pieces;
    int inside = 0;   ///< Workers that may still look at this. Guarded by the lock.

    /// The next piece to do. On a line of its own: every thread writes it, and everything above
    /// is only read.
    alignas(k_cache_line) std::atomic<std::size_t> next{0};

    [[nodiscard]] bool has_more() const { return next.load(std::memory_order_relaxed) < pieces; }

    /// Do pieces until there are none left. `relaxed`, because the number hands out indices and
    /// nothing else: what the body reads was ready before the loop was put on the list, under
    /// the lock, and what it writes is looked at after the lock has been taken again.
    void work()
    {
        while (one_piece()) {}
    }

    bool one_piece()
    {
        const std::size_t i = next.fetch_add(1, std::memory_order_relaxed);
        if (i >= pieces) { return false; }
        ENGINE_ZONE("piece");
        const std::size_t first = i * grain;
        call(body, first, std::min(first + grain, count));
        return true;
    }
};

} // namespace

struct job_system::state
{
    mutable std::mutex door;
    std::condition_variable work;   ///< "there is something to do"
    std::condition_variable done;   ///< "something has been finished"

    std::vector<loop*> loops;       ///< The newest last.
    // The jobs that nobody has taken yet, the oldest first, and where their memory comes from. Both
    // are touched under the lock, on whichever thread; that is what lets one thread ask for a job
    // and another give it back without the heap hearing of it (9.7).
    job* oldest = nullptr;
    job* newest = nullptr;
    block_pool<job> memory{64};
    bool stopping = false;
    int asleep = 0;                 ///< Workers waiting on `work`.

    /// Goes up whenever there is something new. Only so that a worker that is still looking can
    /// look without taking the lock.
    alignas(k_cache_line) std::atomic<unsigned> news{0};

    std::vector<SDL_Thread*> threads;

    /// The newest loop with pieces left. The newest, because an older one may be waiting for it.
    [[nodiscard]] loop* find_loop() const
    {
        for (std::size_t i = loops.size(); i-- > 0;)
        {
            if (loops[i]->has_more()) { return loops[i]; }
        }
        return nullptr;
    }

    /// Do one job. Called with the lock held; it is not while the job runs.
    void do_job(std::unique_lock<std::mutex>& hold, job* j)
    {
        (j->before != nullptr ? j->before->after : oldest) = j->after;
        (j->after != nullptr ? j->after->before : newest) = j->before;
        hold.unlock();
        {
            ENGINE_ZONE("job");
            j->run(j->room);   // and what it had captured is destroyed
        }
        hold.lock();
        if (--j->group->left_ == 0) { done.notify_all(); }
        memory.destroy(j);
    }

    void look_for_work()
    {
        std::unique_lock hold(door);
        for (;;)
        {
            if (loop* const l = find_loop())
            {
                ++l->inside;
                hold.unlock();
                l->work();
                hold.lock();
                if (--l->inside == 0) { done.notify_all(); }
                continue;
            }
            if (oldest != nullptr)
            {
                do_job(hold, oldest);
                continue;
            }
            if (stopping) { return; }

            // Nothing. Look for a little while, and then sleep.
            const unsigned seen = news.load(std::memory_order_relaxed);
            hold.unlock();
            const Uint64 until = SDL_GetTicksNS() + k_look_for_ns;
            while (news.load(std::memory_order_relaxed) == seen && SDL_GetTicksNS() < until) { SDL_CPUPauseInstruction(); }
            hold.lock();
            ++asleep;
            work.wait(hold, [&] { return news.load(std::memory_order_relaxed) != seen; });
            --asleep;
        }
    }
};

job_group::~job_group() { ENGINE_ASSERT(left_ == 0); }

job_system::job_system(int threads)
    : st_(std::make_unique<state>())
{
    if (threads <= 0) { threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency())); }
    for (int i = 1; i < threads; ++i)
    {
        struct start
        {
            state* st;
            int index;
        };
        char name[32];
        SDL_snprintf(name, sizeof name, "worker %d", i);   // for the debugger's list, and 9.6's profiler
        // SDL's threads and not std::thread, for the name, and because they give SDL's own
        // per-thread memory back when they end (9.3).
        auto* const s = new start{st_.get(), i};
        SDL_Thread* const t = SDL_CreateThread(
            [](void* p) {
                const std::unique_ptr<start> mine(static_cast<start*>(p));
                t_thread = mine->index;
                flush_denormals();
                char lane[32];
                SDL_snprintf(lane, sizeof lane, "worker %d", mine->index);
                timeline::name_this_thread(lane);
                mine->st->look_for_work();
                return 0;
            },
            name, s);
        if (t == nullptr)
        {
            // Fewer threads is slower and not wrong.
            ENGINE_LOG_WARN(log_core, "jobs: could not start thread %d of %d: %s", i, threads - 1, SDL_GetError());
            delete s;
            break;
        }
        st_->threads.push_back(t);
    }
}

job_system::~job_system()
{
    {
        const std::scoped_lock hold(st_->door);
        st_->stopping = true;
        st_->news.fetch_add(1, std::memory_order_relaxed);
    }
    st_->work.notify_all();
    for (SDL_Thread* const t : st_->threads)
    {
        int result = 0;
        SDL_WaitThread(t, &result);
        // -1 is "never heard of it", and then nobody has waited and the worker still holds our lock.
        ENGINE_ASSERT_MSG(result == 0, log_core, "a job system was destroyed after SDL_Quit");
    }
}

int job_system::threads() const { return static_cast<int>(st_->threads.size()) + 1; }

int job_system::this_thread() { return t_thread; }

void job_system::run_loop(std::size_t count, std::size_t grain, piece_function call, const void* body)
{
    if (count == 0) { return; }
    grain = std::max<std::size_t>(grain, 1);
    loop l{.call = call, .body = body, .count = count, .grain = grain, .pieces = (count + grain - 1) / grain};

    // One piece, or nobody to share with: the same pieces, here, and no lock at all.
    if (l.pieces == 1 || st_->threads.empty())
    {
        l.work();
        return;
    }
    int asleep = 0;
    {
        const std::scoped_lock hold(st_->door);
        st_->loops.push_back(&l);
        st_->news.fetch_add(1, std::memory_order_relaxed);   // whoever is looking sees this
        asleep = st_->asleep;
    }

    // Is it worth waking the others? We cannot know how long a piece takes until we have done
    // one. So do one, look at the clock, and wake as many as the rest is worth. And go on looking
    // while somebody is asleep: the first band of a picture may be empty sky, and the tenth not.
    Uint64 before = SDL_GetTicksNS();
    while (asleep > 0 && l.one_piece())
    {
        const Uint64 now = SDL_GetTicksNS();
        const std::size_t taken = std::min(l.next.load(std::memory_order_relaxed), l.pieces);
        for (Uint64 worth = (now - before) * (l.pieces - taken) / k_worth_waking_ns; worth > 0 && asleep > 0; --worth, --asleep)
        {
            st_->work.notify_one();
        }
        before = SDL_GetTicksNS();   // ringing takes a while too, and is not the piece's fault
    }

    l.work();   // we are a thread too, and we may be the only one that is awake

    // Every piece has been taken. Not every piece has been FINISHED, and somebody may still be
    // about to look at `l`, which is on our stack. So take it off the list, after which nobody
    // new can find it, and wait for those who had.
    ENGINE_ZONE("wait for the others");
    std::unique_lock hold(st_->door);
    std::erase(st_->loops, &l);
    st_->done.wait(hold, [&] { return l.inside == 0; });
}

job_system::job* job_system::new_job(job_group& group)
{
    const std::scoped_lock hold(st_->door);
    ++group.left_;
    job* const j = st_->memory.create();
    j->group = &group;
    return j;
}

void job_system::push_job(job* j)
{
    {
        const std::scoped_lock hold(st_->door);
        j->before = st_->newest;
        (st_->newest != nullptr ? st_->newest->after : st_->oldest) = j;
        st_->newest = j;
        st_->news.fetch_add(1, std::memory_order_relaxed);
    }
    st_->work.notify_one();
}

bool job_system::finished(const job_group& group) const
{
    const std::scoped_lock hold(st_->door);
    return group.left_ == 0;
}

void job_system::wait(job_group& group)
{
    std::unique_lock hold(st_->door);
    while (group.left_ != 0)
    {
        job* ours = st_->oldest;
        while (ours != nullptr && ours->group != &group) { ours = ours->after; }
        if (ours != nullptr) { st_->do_job(hold, ours); }
        else { st_->done.wait(hold); }   // the rest are running somewhere
    }
}

#ifdef _MSC_VER
#pragma warning(pop)
#endif

} // namespace engine
