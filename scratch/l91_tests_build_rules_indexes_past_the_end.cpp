// tests/build_rules/indexes_past_the_end.cpp — builds, and must STOP when run. Lesson 9.1.
//
// `items[4]` of four is undefined behaviour. With the standard library's checks on it is
// the end of the program instead, by a signal, which this program is waiting for: exit 0
// means it was stopped, 1 means it read whatever came after the array and carried on.
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <span>

namespace
{

void stopped(int) { std::_Exit(0); }

} // namespace

int main(int argc, char**)
{
#if defined(NDEBUG) && !defined(_GLIBCXX_ASSERTIONS) && !defined(_LIBCPP_HARDENING_MODE)
    std::puts("a Release build: the checks are off on purpose, and there is nothing to test");
    return argc > 0 ? 0 : 1;
#else
    for (int s : {SIGABRT, SIGILL, SIGTRAP}) { std::signal(s, stopped); }
    int numbers[5] = {1, 2, 3, 4, 5};
    const std::span<int> items(numbers, 4);
    const int read = items[static_cast<std::size_t>(3 + argc)];
    std::printf("read %d from past the end, and nothing stopped it\n", read);
    return 1;
#endif
}
