// tests/unit/check.hpp — a test framework, all of it.
//
// Lesson 9.2. Four things are needed and here they are: a way to say what a test is, a way
// to say what must be true, a way to run some of them, and a way to say what went wrong
// that saves you from opening the debugger.
//
//     TEST(math, a_rotation_keeps_length)
//     {
//         for_random(1000, [](rng& r) {
//             const vec3 v = r.vector(10.0f);
//             CHECK_NEAR(length(rotate(r.rotation(), v)), length(v), 1e-5f);
//         });
//     }
//
// WHY NOT A LIBRARY. Catch2 and doctest are good and are what I would use at work. The
// question this course asks of a library is whether the hard part is the subject, and here
// the subject is what to test: the framework is two hundred lines, and reading them removes
// the last thing about a test that could look like magic.
//
// A FAILED CHECK DOES NOT STOP THE TEST, because the second failure is often the one that
// explains the first. In a random test it does stop the repetitions: one counterexample is
// worth reading and a thousand are not.
//
// CHECK BELONGS TO THE TEST'S OWN THREAD (Lesson 9.3). Other threads count what went wrong, and
// the test checks the count after joining them. Only a failed assertion in the engine may be
// reported from anywhere, and `report` has a lock for it.
#ifndef TESTS_CHECK_HPP
#define TESTS_CHECK_HPP

#include <engine/math/axis_angle.hpp>
#include <engine/math/quat.hpp>
#include <engine/math/vec3.hpp>

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

namespace test {

struct test_case
{
    const char* group;
    const char* name;
    void (*body)();
};

/// Every TEST in the program, in link order, which is no order at all: a test that
/// needs another to have run first is broken, and `--shuffle` finds it.
std::vector<test_case>& all();

struct registrar
{
    registrar(const char* group, const char* name, void (*body)()) { all().push_back({group, name, body}); }
};

/// Records a check and prints it if it failed. Returns `ok`.
bool report(bool ok, const char* what, const char* file, int line, const char* detail = "");

/// Failures so far in the running test.
int failures_in_this_test();

// ---- Random tests --------------------------------------------------------------

/// xorshift32. Small, the same on every platform, and good enough to pick test inputs
/// with. (std::mt19937 is portable; std::uniform_real_distribution is not.)
class rng
{
public:
    explicit rng(std::uint32_t seed)
        : state_(seed == 0 ? 1u : seed)
    {}

    std::uint32_t bits()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    /// In [0, 1).
    float unit() { return static_cast<float>(bits() >> 8) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
    /// In [lo, hi].
    int whole(int lo, int hi) { return lo + static_cast<int>(bits() % static_cast<std::uint32_t>(hi - lo + 1)); }
    bool chance(float p) { return unit() < p; }

    /// Each component in [-size, size].
    engine::vec3 vector(float size) { return {range(-size, size), range(-size, size), range(-size, size)}; }

    /// Uniform on the sphere: throw away what falls outside the ball, or the corners of
    /// the cube would be favoured.
    engine::vec3 direction()
    {
        for (;;)
        {
            const engine::vec3 v = vector(1.0f);
            const float n = engine::length(v);
            if (n > 0.1f && n <= 1.0f) { return v * (1.0f / n); }
        }
    }
    engine::quat rotation() { return engine::quat_from_axis_angle(direction(), range(-3.14f, 3.14f)); }

private:
    std::uint32_t state_;
};

/// The seed of the current repetition; printed with a failure, so that `--seed` can bring
/// exactly that one back.
std::uint32_t& current_seed();

/// `--seed N` on the command line, or 0.
std::uint32_t only_seed();

/// For tests that need something this machine may not have: set it to a function that returns
/// why they cannot run, or nullptr. Then nothing runs and the program exits with 77, "skipped".
inline const char* (*why_not)() = nullptr;

/// Run `body(rng&)` with `count` different seeds, stopping at the first that fails.
template <std::invocable<rng&> Body>
void for_random(int count, Body&& body)
{
    const std::uint32_t one = only_seed();
    for (int i = 1; i <= (one != 0 ? 1 : count); ++i)
    {
        // Spread the seeds out: xorshift started at 1, 2, 3 begins with small numbers.
        current_seed() = one != 0 ? one : static_cast<std::uint32_t>(i) * 2654435761u;
        rng r(current_seed());
        const int before = failures_in_this_test();
        body(r);
        if (failures_in_this_test() != before) { break; }
    }
    current_seed() = 0;
}

/// While one of these exists nothing is printed: for tests whose errors are the point.
class quiet_log
{
public:
    quiet_log()
    {
        SDL_GetLogOutputFunction(&before_, &userdata_);
        SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority, const char*) {}, nullptr);
    }
    ~quiet_log() { SDL_SetLogOutputFunction(before_, userdata_); }
    quiet_log(const quiet_log&) = delete;
    quiet_log& operator=(const quiet_log&) = delete;

private:
    SDL_LogOutputFunction before_ = nullptr;
    void* userdata_ = nullptr;
};

/// `name`, made different in every run of this program. For anything on disk: two copies of the
/// tests may be running, and files are as easy to race over as memory (Lesson 9.3).
inline std::string only_ours(const char* name)
{
    static const auto when = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::string(name) + "_" + std::to_string(when);
}

// ---- What the macros call --------------------------------------------------------

template <class A, class B>
    requires std::is_arithmetic_v<A> && std::is_arithmetic_v<B>
bool near(A left, B right, double tolerance, const char* what, const char* file, int line)
{
    const auto a = static_cast<double>(left);
    const auto b = static_cast<double>(right);
    const double off = std::fabs(a - b);
    char detail[160];
    std::snprintf(detail, sizeof detail, "%.9g and %.9g are %.3g apart; %.3g is allowed", a, b, off, tolerance);
    return report(off <= tolerance, what, file, line, detail);   // a NaN is never <=
}

inline bool near(engine::vec3 a, engine::vec3 b, double tolerance, const char* what, const char* file, int line)
{
    const double off = static_cast<double>(engine::length(a - b));
    char detail[240];
    std::snprintf(detail, sizeof detail, "(%.7g %.7g %.7g) and (%.7g %.7g %.7g) are %.3g apart; %.3g is allowed",
                  static_cast<double>(a.x), static_cast<double>(a.y), static_cast<double>(a.z), static_cast<double>(b.x),
                  static_cast<double>(b.y), static_cast<double>(b.z), off, tolerance);
    return report(off <= tolerance, what, file, line, detail);
}

/// For CHECK_EQ: both sides, if they are numbers, and where two texts begin to differ.
template <class A, class B>
bool equal(const A& a, const B& b, const char* what, const char* file, int line)
{
    char detail[128] = "";
    if constexpr (std::integral<A> && std::integral<B>)
    {
        std::snprintf(detail, sizeof detail, "%lld and %lld", static_cast<long long>(a), static_cast<long long>(b));
    }
    else if constexpr (std::same_as<A, std::string> && std::same_as<B, std::string>)
    {
        const std::size_t at = static_cast<std::size_t>(std::mismatch(a.begin(), a.end(), b.begin(), b.end()).first - a.begin());
        const std::size_t from = at < 12 ? 0 : at - 12;
        std::snprintf(detail, sizeof detail, "from %zu on: \"%.32s\" and \"%.32s\"", from, a.c_str() + from, b.c_str() + from);
    }
    return report(a == b, what, file, line, detail);
}

} // namespace test

// NOLINTBEGIN: a macro is the only way to have the text of an expression.
#define TEST(group, name)                                                                  \
    static void group##_##name();                                                          \
    static const test::registrar register_##group##_##name(#group, #name, group##_##name); \
    static void group##_##name()

#define CHECK(expression) test::report(static_cast<bool>(expression), #expression, __FILE__, __LINE__)
#define CHECK_EQ(a, b) test::equal((a), (b), #a " == " #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, tolerance) \
    test::near((a), (b), static_cast<double>(tolerance), #a " near " #b, __FILE__, __LINE__)
// NOLINTEND

#endif // TESTS_CHECK_HPP
