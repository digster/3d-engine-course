// tests/teardown.cpp — what a program owns goes before the platform does.
//
// Lesson 9.4. A program of its own and not a unit test, because the thing under test is the end
// of a program: `app_runner::quit`, which SDL calls last, and after which nothing is left to ask.
//
// The app has a job system for a member and never mentions it again, which is what everybody
// will write. Its workers must have been waited for, and they can only be waited for while SDL
// is running: after `SDL_Quit`, `SDL_WaitThread` does not know the thread, and returns at once.
#include <engine/core/jobs.hpp>
#include <engine/platform/app.hpp>
#include <engine/platform/main.hpp>

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace {

std::atomic<bool> finished{false};

/// Declared before the job system, so it is destroyed after it: members go in reverse.
struct last_word
{
    ~last_word()
    {
        const bool sdl = SDL_WasInit(SDL_INIT_EVENTS) != 0;
        if (sdl && finished) { return; }
        std::fprintf(stderr, "teardown: SDL is %s, and the job %s\n", sdl ? "running" : "gone already",
                     finished ? "was finished" : "is still running, in memory that is not ours any more");
        std::_Exit(1);   // the exit code was decided before this ran
    }
};

class teardown final : public engine::app
{
    [[nodiscard]] engine::app_config configure(int /*argc*/, char* /*argv*/[]) override
    {
        return {.draw_to = engine::surface::headless};
    }
    [[nodiscard]] bool on_start() override
    {
        jobs_.submit(slow_, [] {
            SDL_Delay(100);
            finished = true;
        });
        return true;
    }
    void on_frame(float /*alpha*/) override { request_quit(); }

    last_word last_;
    engine::job_group slow_;
    engine::job_system jobs_{2};
};

} // namespace

ENGINE_MAIN(teardown)
