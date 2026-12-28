// demos/races/main.cpp — what two threads do to each other, on YOUR machine.
//
//     ./build/demos/races             everything, about ten seconds
//     ./build/demos/races --quick     a tenth of it, for CI
//
// Lesson 9.3. No window and no engine: five small experiments with a table each. Run it
// before you read the lesson's numbers, because the third and fourth depend on the processor,
// and yours may do something the lesson's did not.
//
// Several of these are WRONG ON PURPOSE. Where that is undefined behaviour in C++ the wrong
// version uses `volatile` or a relaxed atomic, which gives the same wrong answer without
// letting the compiler assume that it cannot happen.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#ifdef _MSC_VER
#pragma warning(disable : 4324)   // "structure was padded due to alignment specifier": the point of it
#endif

namespace {

using clock_type = std::chrono::steady_clock;

constexpr std::size_t k_line = 128;   // a cache line, on every machine we build for (Apple's is 128)

double nanoseconds(clock_type::time_point from) { return std::chrono::duration<double, std::nano>(clock_type::now() - from).count(); }

/// Run `body(thread, k)` for k in [0, count) on `threads` threads started together, and
/// return nanoseconds for each time round the loop.
template <class Body>
double race(int threads, int count, Body&& body)
{
    std::atomic<int> ready{0};
    std::atomic<bool> go{false};
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i)
    {
        pool.emplace_back([&, i] {
            ready.fetch_add(1);
            while (!go.load()) {}
            for (int k = 0; k < count; ++k) { body(i, k); }
        });
    }
    while (ready.load() < threads) { std::this_thread::yield(); }
    const auto start = clock_type::now();
    go.store(true);
    for (std::thread& t : pool) { t.join(); }
    return nanoseconds(start) / count;
}

// ---- 1. Counting -------------------------------------------------------------------

void counting(int count)
{
    std::puts("\n1. Everybody adds one to the same number\n");
    std::puts("   threads   what it is        should be         is      lost    ns each");
    for (const int threads : {1, 2, 4})
    {
        alignas(k_line) static volatile int plain;
        alignas(k_line) static std::atomic<int> atomic;
        alignas(k_line) static std::mutex door;
        alignas(k_line) static int guarded;
        plain = 0;
        atomic = 0;
        guarded = 0;
        const auto row = [&](const char* what, int is, double ns) {
            const int should = threads * count;
            std::printf("   %4d      %-14s %11d %10d   %5.1f %%   %6.1f\n", threads, what, should, is, 100.0 * (should - is) / should, ns);
        };
        const double a = race(threads, count, [](int, int) { plain = plain + 1; });
        row("volatile int", plain, a);
        const double b = race(threads, count, [](int, int) { atomic.fetch_add(1, std::memory_order_relaxed); });
        row("atomic<int>", atomic.load(), b);
        const double c = race(threads, count, [](int, int) { const std::scoped_lock hold(door); ++guarded; });
        row("under a mutex", guarded, c);
    }
}

// ---- 2, 3. Two threads that meet a million times ---------------------------------------

/// Run `one` and `other` at nearly the same moment, `rounds` times, with `before` and `after`
/// run alone in between. Threads that started and ended each time would hardly ever overlap.
template <class Before, class One, class Other, class After>
void rendezvous(int rounds, Before&& before, One&& one, Other&& other, After&& after)
{
    alignas(k_line) std::atomic<int> called{0};
    alignas(k_line) std::atomic<int> answered{0};
    std::thread there([&] {
        for (int i = 1; i <= rounds; ++i)
        {
            while (called.load(std::memory_order_acquire) != i) {}
            other();
            answered.store(i, std::memory_order_release);
        }
    });
    for (int i = 1; i <= rounds; ++i)
    {
        before();
        called.store(i, std::memory_order_release);
        // The other hears of it some tens of nanoseconds from now. Wait a little, and a
        // different little each time, so that the two start in every possible alignment.
        for (std::atomic<int> n{i % 50}; n.load(std::memory_order_relaxed) > 0; n.fetch_sub(1, std::memory_order_relaxed)) {}
        one();
        while (answered.load(std::memory_order_acquire) != i) {}
        after();
    }
    there.join();
}

struct alignas(k_line) lane
{
    std::atomic<int> v{0};
};

template <std::memory_order Store, std::memory_order Load>
int parcels(int rounds)
{
    static std::array<lane, 9> memory;   // far apart, so that one may arrive before the other
    std::atomic<int>& parcel = memory[0].v;
    std::atomic<int>& note = memory[8].v;
    int noted = 0;
    int found = 0;
    int missing = 0;
    rendezvous(
        rounds,
        [&] { parcel.store(0, std::memory_order_relaxed); note.store(0, std::memory_order_relaxed); },
        [&] { parcel.store(1, std::memory_order_relaxed); note.store(1, Store); },
        [&] { noted = note.load(Load); found = parcel.load(std::memory_order_relaxed); },
        [&] { missing += noted == 1 && found == 0 ? 1 : 0; });
    return missing;
}

template <std::memory_order Store, std::memory_order Load>
int doors(int rounds)
{
    static std::array<lane, 9> memory;
    std::atomic<int>& mine = memory[0].v;
    std::atomic<int>& yours = memory[8].v;
    int i_saw = 0;
    int you_saw = 0;
    int nobody = 0;
    rendezvous(
        rounds,
        [&] { mine.store(0, std::memory_order_relaxed); yours.store(0, std::memory_order_relaxed); },
        [&] { mine.store(1, Store); i_saw = yours.load(Load); },
        [&] { yours.store(1, Store); you_saw = mine.load(Load); },
        [&] { nobody += i_saw == 0 && you_saw == 0 ? 1 : 0; });
    return nobody;
}

void orders(int rounds)
{
    using std::memory_order_acquire;
    using std::memory_order_relaxed;
    using std::memory_order_release;
    using std::memory_order_seq_cst;
    std::printf("\n2. A parcel is delivered, then a note about it. How often is there a note and no parcel?\n\n");
    std::printf("   relaxed                %8d in %d\n", parcels<memory_order_relaxed, memory_order_relaxed>(rounds), rounds);
    std::printf("   release and acquire    %8d\n", parcels<memory_order_release, memory_order_acquire>(rounds));

    std::printf("\n3. Two people knock on each other's doors, then listen. How often does neither hear?\n\n");
    std::printf("   relaxed                %8d in %d\n", doors<memory_order_relaxed, memory_order_relaxed>(rounds), rounds);
    std::printf("   release and acquire    %8d\n", doors<memory_order_release, memory_order_acquire>(rounds));
    std::printf("   sequentially consistent%8d\n", doors<memory_order_seq_cst, memory_order_seq_cst>(rounds));
}

// ---- 4. Neighbours ---------------------------------------------------------------------

void neighbours(int count)
{
    std::puts("\n4. Four threads, each with a counter of its own. Nothing is shared.\n");
    static std::array<std::atomic<int>, 4> together;
    static std::array<lane, 4> apart;
    const double close = race(4, count, [](int i, int) { together[static_cast<std::size_t>(i)].fetch_add(1, std::memory_order_relaxed); });
    const double far = race(4, count, [](int i, int) { apart[static_cast<std::size_t>(i)].v.fetch_add(1, std::memory_order_relaxed); });
    std::printf("   next to each other     %6.1f ns\n   a cache line apart     %6.1f ns      %.0f times\n", close, far, close / far);
}

// ---- 5. Waiting --------------------------------------------------------------------------

void waiting(int rounds)
{
    std::puts("\n5. Waking somebody up: from \"it is ready\" to the first instruction that knows\n");
    std::vector<double> asleep;
    std::vector<double> spinning;
    {
        std::mutex door;
        std::condition_variable bell;
        int turn = 0;
        clock_type::time_point rung;
        std::thread sleeper([&] {
            for (int i = 1; i <= rounds; ++i)
            {
                std::unique_lock hold(door);
                bell.wait(hold, [&] { return turn == i; });
                asleep.push_back(nanoseconds(rung));
                turn = 0;
                hold.unlock();
                bell.notify_one();
            }
        });
        for (int i = 1; i <= rounds; ++i)
        {
            std::this_thread::sleep_for(std::chrono::microseconds(200));   // let it fall asleep
            std::unique_lock hold(door);
            rung = clock_type::now();
            turn = i;
            hold.unlock();
            bell.notify_one();
            hold.lock();
            bell.wait(hold, [&] { return turn == 0; });
        }
        sleeper.join();
    }
    {
        std::atomic<int> turn{0};
        clock_type::time_point rung;
        std::thread spinner([&] {
            for (int i = 1; i <= rounds; ++i)
            {
                while (turn.load(std::memory_order_acquire) != i) {}
                spinning.push_back(nanoseconds(rung));
                turn.store(0, std::memory_order_release);
            }
        });
        for (int i = 1; i <= rounds; ++i)
        {
            rung = clock_type::now();
            turn.store(i, std::memory_order_release);
            while (turn.load(std::memory_order_acquire) != 0) {}
        }
        spinner.join();
    }
    const auto say = [](const char* what, std::vector<double>& ns) {
        std::sort(ns.begin(), ns.end());
        std::printf("   %-24s half within %8.2f us   99 in 100 within %8.2f us\n", what, ns[ns.size() / 2] / 1000.0, ns[ns.size() * 99 / 100] / 1000.0);
    };
    say("asleep on a condition", asleep);
    say("spinning", spinning);
}

} // namespace

int main(int argc, char** argv)
{
    const bool quick = argc > 1 && std::strcmp(argv[1], "--quick") == 0;
    const int scale = quick ? 1 : 10;
    std::printf("%u hardware threads\n", std::thread::hardware_concurrency());
    counting(200000 * scale);
    orders(100000 * scale);
    neighbours(200000 * scale);
    waiting(100 * scale);
    std::puts("");
    return 0;
}
