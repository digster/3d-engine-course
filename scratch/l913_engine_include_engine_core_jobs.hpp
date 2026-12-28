// engine/include/engine/core/jobs.hpp — work for the other processors.
//
// Lesson 9.4. Two things, because a frame has two kinds of work in it:
//
//     jobs.parallel_for(rows, 8, [&](std::size_t first, std::size_t last) { ... });
//
// cuts a loop into pieces, runs them on every thread including this one, and comes back when
// all of them are done. And
//
//     engine::job_group loading;
//     jobs.submit(loading, [&] { ... });     // some other thread, some time soon
//     if (jobs.finished(loading)) { ... }    // next frame, or the one after
//
// is for what must not be waited for.
//
// THE RULES ARE 9.3's, and this interface is where they become easy to keep:
//
//   * A PIECE WRITES ONLY ITS OWN. Its rows, its elements, its slot in an array. What it reads,
//     nobody writes while the loop runs. The loop's body is `const`, so what it captures by
//     value it cannot change; what it captures by reference is on your conscience, and
//     ThreadSanitizer's.
//   * THE RESULT DOES NOT SAY WHO DID WHAT. Pieces are cut by `grain` and never by the number of
//     threads, and `parallel_reduce` combines them in order. So one thread and sixteen give the
//     same answer to the last bit, and a golden picture (9.2) holds on both.
//   * EVERYTHING HAPPENS BEFORE `parallel_for` RETURNS, and before `finished` says true. You need
//     no lock to look at the results.
#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine {

/// Some jobs that can be waited for together. Belongs to one `job_system` for its whole life,
/// and must outlive its jobs.
class job_group
{
public:
    job_group() = default;
    ~job_group();
    job_group(const job_group&) = delete;
    job_group& operator=(const job_group&) = delete;

private:
    friend class job_system;
    int left_ = 0;   // guarded by the job system's lock
};

/// The other threads, and the work they are given. One for the whole program. See the top of this file.
class job_system
{
public:
    /// `threads` is how many work on a `parallel_for`, the one that calls it included; so 1
    /// starts none, and everything runs where it is called. 0 means one for each hardware thread.
    explicit job_system(int threads = 0);

    /// Finishes what has been submitted, and then stops. SDL must still be running, because its
    /// threads are SDL's: a member of an `app` is safe, a global is not.
    ~job_system();

    job_system(const job_system&) = delete;
    job_system& operator=(const job_system&) = delete;

    [[nodiscard]] int threads() const;

    /// Which thread is this: 1 to `threads() - 1` for this system's own, 0 for any other. For
    /// giving each thread something of its own, such as scratch memory.
    [[nodiscard]] static int this_thread();

    /// Call `body(first, last)` for pieces that together cover [0, count), each at most `grain`
    /// long, on all threads, and return when every piece is done.
    ///
    /// Choose `grain` so that a piece takes a few microseconds at least: handing out one costs
    /// tens of nanoseconds, and waking a thread to share the work costs ten microseconds or
    /// more (9.4 §5). It may be called from inside a job, or from inside another loop.
    template <class Body>
    void parallel_for(std::size_t count, std::size_t grain, const Body& body)
    {
        run_loop(
            count, grain,
            [](const void* b, std::size_t first, std::size_t last) { (*static_cast<const Body*>(b))(first, last); }, &body);
    }

    /// `join(join(start, body(piece 0)), body(piece 1))` and so on, with the bodies run on all
    /// threads and the joins here, in order. Adding floats in the order that threads happen to
    /// finish gives a different sum every time; this does not.
    template <class T, class Body, class Join>
    [[nodiscard]] T parallel_reduce(std::size_t count, std::size_t grain, T start, const Body& body, const Join& join)
    {
        grain = std::max<std::size_t>(grain, 1);
        std::vector<T> parts((count + grain - 1) / grain);
        parallel_for(count, grain, [&](std::size_t first, std::size_t last) { parts[first / grain] = body(first, last); });
        for (T& part : parts) { start = join(std::move(start), std::move(part)); }
        return start;
    }

    /// Run `work` on some thread, soon, and count it in `group`. For what may take long: loading,
    /// decoding, compiling. A loop never waits for one of these.
    ///
    /// What it captures is kept in the job, which has room for 64 bytes. (Until Lesson 9.7 a
    /// `std::function` was, and asked for memory here that another thread then gave back: ten
    /// times as long as all the rest.) If that is not enough, capture a pointer.
    template <std::invocable Work>
    void submit(job_group& group, Work work)
    {
        static_assert(sizeof(Work) <= sizeof(job::room) && alignof(Work) <= alignof(std::max_align_t),
                      "a job has 64 bytes for what it captures: capture a pointer to the rest");
        if (threads() == 1)
        {
            work();   // there is no other thread, and nobody may ever call `wait`
            return;
        }
        job* const j = new_job(group);
        ::new (static_cast<void*>(j->room)) Work(std::move(work));
        j->run = [](void* room) {
            Work& w = *std::launder(static_cast<Work*>(room));
            w();
            std::destroy_at(&w);
        };
        push_job(j);
    }

    /// Have all of the group's jobs been done? If so, what they wrote may be read.
    [[nodiscard]] bool finished(const job_group& group) const;

    /// Wait until they have, and do some of them meanwhile. Only of this group: helping with
    /// somebody else's could mean loading a level in the middle of a frame.
    void wait(job_group& group);

private:
    /// Something to do, with everything it needs inside. A link of the list of those that wait.
    struct job
    {
        alignas(std::max_align_t) std::byte room[64];
        void (*run)(void* room) = nullptr;
        job_group* group = nullptr;
        job* before = nullptr;
        job* after = nullptr;
    };
    [[nodiscard]] job* new_job(job_group& group);
    void push_job(job* j);

    using piece_function = void (*)(const void* body, std::size_t first, std::size_t last);
    void run_loop(std::size_t count, std::size_t grain, piece_function call, const void* body);

    struct state;
    std::unique_ptr<state> st_;
};

/// The same loop with a job system or without one: for engine functions that take a pointer to
/// one and work without. The pieces are the same pieces.
template <class Body>
void parallel_for(job_system* jobs, std::size_t count, std::size_t grain, const Body& body)
{
    if (jobs != nullptr)
    {
        jobs->parallel_for(count, grain, body);
        return;
    }
    grain = std::max<std::size_t>(grain, 1);
    for (std::size_t first = 0; first < count; first += grain) { body(first, std::min(first + grain, count)); }
}

/// `body(i)` for each i in [0, count), `grain` of them to a piece. For rows of a picture, which are
/// what an engine shares out most, and which are counted in `int`.
template <class Body>
void parallel_each(job_system* jobs, int count, int grain, const Body& body)
{
    parallel_for(jobs, static_cast<std::size_t>(std::max(count, 0)), static_cast<std::size_t>(std::max(grain, 1)),
                 [&](std::size_t first, std::size_t last) {
                     for (std::size_t i = first; i < last; ++i) { body(static_cast<int>(i)); }
                 });
}

} // namespace engine
