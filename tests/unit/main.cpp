// tests/unit/main.cpp — runs the tests.
//
//     engine_tests                    all of them
//     engine_tests raster phys        two groups
//     engine_tests raster.fill_rule   one test
//     engine_tests --seed 123 name    the one repetition a random test failed on
//     engine_tests --shuffle 7        in another order: no test may depend on the last
//     engine_tests --list             names, one to a line
//     engine_tests --groups a b c     fail unless exactly these groups exist (for CMake)
#include "check.hpp"

#include <engine/core/denormals.hpp>

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_log.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <string>

namespace test {

namespace {

constexpr int k_most_printed = 4;   // per test: the fifth failure has never explained the first

int g_failures = 0;   // in the running test
long long g_checks = 0;
std::uint32_t g_seed = 0;
std::uint32_t g_only_seed = 0;

} // namespace

std::vector<test_case>& all()
{
    // A function's static, not a global: registrars in other files run before main in an
    // order nobody promises, and the first of them must find this already made.
    static std::vector<test_case> tests;
    return tests;
}

int failures_in_this_test() { return g_failures; }
std::uint32_t& current_seed() { return g_seed; }
std::uint32_t only_seed() { return g_only_seed; }

bool report(bool ok, const char* what, const char* file, int line, const char* detail)
{
    static std::mutex one_at_a_time;
    const std::scoped_lock hold(one_at_a_time);
    ++g_checks;
    if (ok) { return true; }
    ++g_failures;
    if (g_failures == k_most_printed + 1) { std::puts("    ...and more like it"); }
    if (g_failures > k_most_printed) { return false; }
    // FILE:LINE: first, because that is the form an editor turns into a link.
    std::printf("%s:%d: %s\n", file, line, what);
    if (detail[0] != '\0') { std::printf("    %s\n", detail); }
    if (g_seed != 0) { std::printf("    with --seed %u\n", g_seed); }
    return false;
}

namespace {

/// The engine's own assertions (5.3) are checks as well. Unhandled, one of them stops a debug
/// build and asks the person at the keyboard what to do, and under ctest nobody is there.
SDL_AssertState SDLCALL failed_assertion(const SDL_AssertData* data, void*)
{
    (void)report(false, data->condition, data->filename, data->linenum, "an assertion in the engine");
    return SDL_ASSERTION_IGNORE;
}

} // namespace

} // namespace test

int main(int argc, char** argv)
{
    std::vector<std::string> wanted;
    unsigned shuffle = 0;
    bool list = false;
    bool groups = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--list") { list = true; }
        else if (a == "--groups") { groups = true; }
        else if (a == "--seed" && i + 1 < argc) { test::g_only_seed = static_cast<std::uint32_t>(std::strtoul(argv[++i], nullptr, 10)); }
        else if (a == "--shuffle" && i + 1 < argc) { shuffle = static_cast<unsigned>(std::strtoul(argv[++i], nullptr, 10)); }
        else { wanted.push_back(a); }
    }

    std::vector<test::test_case> tests = test::all();
    std::stable_sort(tests.begin(), tests.end(), [](const auto& a, const auto& b) { return std::strcmp(a.group, b.group) < 0; });
    if (groups)
    {
        // CMake has a list of groups and so does the program. If they differ, a group
        // exists that `ctest` never runs, and everything stays green.
        std::set<std::string> have;
        for (const auto& t : tests) { have.insert(t.group); }
        const std::set<std::string> want(wanted.begin(), wanted.end());
        for (const auto& g : have)
        {
            if (!want.contains(g)) { std::printf("group '%s' is not in tests/CMakeLists.txt\n", g.c_str()); }
        }
        for (const auto& g : want)
        {
            if (!have.contains(g)) { std::printf("group '%s' has no tests\n", g.c_str()); }
        }
        return have == want ? 0 : 1;
    }
    if (shuffle != 0)
    {
        test::rng r(shuffle);
        for (std::size_t i = tests.size(); i > 1; --i) { std::swap(tests[i - 1], tests[r.bits() % i]); }
    }

    // As every program of ours does (9.6), so that the tests see the arithmetic that programs see.
    engine::flush_denormals();
    SDL_SetAssertionHandler(test::failed_assertion, nullptr);
    // SDL sets its log up when somebody first uses it, and two threads doing that at once is a
    // race inside SDL (9.3). So be first, while there is one thread.
    (void)SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION);
    if (const char* const reason = test::why_not != nullptr ? test::why_not() : nullptr)
    {
        std::printf("SKIPPED: %s\n", reason);
        return 77;
    }
    int ran = 0;
    int failed = 0;
    const auto start = std::chrono::steady_clock::now();
    for (const test::test_case& t : tests)
    {
        const std::string full = std::string(t.group) + "." + t.name;
        if (!wanted.empty() && std::find(wanted.begin(), wanted.end(), t.group) == wanted.end()
            && std::find(wanted.begin(), wanted.end(), full) == wanted.end())
        {
            continue;
        }
        if (list)
        {
            std::printf("%s\n", full.c_str());
            continue;
        }
        ++ran;
        test::g_failures = 0;
        const long long before = test::g_checks;
        t.body();
        // A test that checked nothing is not a test that passed.
        if (test::g_checks == before) { (void)test::report(false, "this test checked nothing", full.c_str(), 0); }
        if (test::g_failures != 0)
        {
            ++failed;
            std::printf("FAILED %s\n\n", full.c_str());
        }
    }
    if (list) { return 0; }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (ran == 0)
    {
        std::puts("no test has that name");
        return 1;
    }
    std::printf("%d tests, %d failed; %lld checks in %.2f s\n", ran, failed, test::g_checks, seconds);
    return failed == 0 ? 0 : 1;
}
