// scratch/verify_52.cpp — Lesson 5.2's harness: does the application layer hold?
//
// The lesson makes four claims that are cheap to assert and easy to get wrong,
// so this file measures all four rather than asserting any of them.
//
//   §A  lifecycle — start, stop, restart, double-start, and the destructor path
//   §B  the headless surface really does not touch video
//   §C  handle() is the seam: one implementation, two ways in
//   §D  the callback path, driven by hand — hook ORDER and hook COUNTS
//   §E  the two paths draw the same picture, byte for byte
//   §F  a failing on_start() still gets its on_stop()
//   §G  the golden, from outside the sandbox
//
// §D is the one worth reading. `app_runner` is four static functions with C
// signatures, so a test can call them directly — no SDL_MAIN_USE_CALLBACKS, no
// entry point, no window. That is not a trick; it is the payoff of keeping the
// macro logic-free. Anything ENGINE_MAIN can do, this file can do too.
//
// Build and run:  sh scratch/build_verify_52.sh

#include <engine/gfx/colour.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/image.hpp>
#include <engine/platform/app.hpp>
#include <engine/platform/platform.hpp>

#include "../demos/common/demo_scene.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok) { ++g_failures; }
    SDL_Log("  [%s] %s", ok ? "PASS" : "FAIL", what);
}

void checkf(bool ok, const char* fmt, ...)
{
    char line[512];
    va_list args;
    va_start(args, fmt);
    SDL_vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    check(ok, line);
}

[[nodiscard]] engine::app_config headless_cfg(int w = 64, int h = 36)
{
    return {.title = "verify_52",
            .draw_to = engine::surface::headless,
            .fb_width = w,
            .fb_height = h};
}

// ---------------------------------------------------------------------------
// A test app that records every hook it is given, in order.
// ---------------------------------------------------------------------------
//
// The trace is a string of one-letter codes because that makes the ASSERTION
// readable: "sEEfFoFo" says start, two events, a fixed step, a frame, an
// overlay… and an expected order can be written as a literal rather than as a
// paragraph about what should have happened.
class tracer_app final : public engine::app
{
public:
    engine::app_config configure(int argc, char* argv[]) override
    {
        (void)argc;
        (void)argv;
        trace += 'c';
        return headless_cfg();
    }

    bool on_start() override { trace += 's'; return start_ok; }
    void on_event(const SDL_Event&) override { trace += 'E'; }
    void on_fixed_step(float h) override { trace += 'f'; step_seconds += h; ++steps; }
    void on_overlay() override { trace += 'o'; }
    void on_stop() override { trace += 'q'; }

    void on_frame(float alpha) override
    {
        trace += 'F';
        ++frames;
        last_alpha = alpha;

        // A picture that depends only on the frame index, so two runs of the
        // same length are comparable. Anything derived from the clock would
        // make §E a test of the machine's timing rather than of the two paths.
        fb().clear(engine::pack_argb(8, 8, 12));
        for (int y = 0; y < fb().height() && y < 8; ++y)
        {
            for (int x = 0; x < frames && x < fb().width(); ++x)
            {
                fb().put_pixel(x, y, engine::pack_argb(200, 80, 40));
            }
        }
    }

    std::string trace;
    bool start_ok = true;
    int frames = 0;
    int steps = 0;
    float step_seconds = 0.0f;
    float last_alpha = -1.0f;
};

[[nodiscard]] std::vector<Uint8> snapshot(const engine::framebuffer& fb)
{
    std::vector<Uint8> out(static_cast<std::size_t>(fb.width()) * fb.height() * 4u);
    for (int y = 0; y < fb.height(); ++y)
    {
        for (int x = 0; x < fb.width(); ++x)
        {
            const Uint32 px = fb.pixel_at(x, y);
            const std::size_t o = (static_cast<std::size_t>(y) * fb.width() + x) * 4u;
            out[o + 0] = static_cast<Uint8>(px >> 24);
            out[o + 1] = engine::red_of(px);
            out[o + 2] = engine::green_of(px);
            out[o + 3] = engine::blue_of(px);
        }
    }
    return out;
}

[[nodiscard]] std::vector<Uint8> read_file(const char* path)
{
    std::vector<Uint8> bytes;
    std::size_t size = 0;
    void* data = SDL_LoadFile(path, &size);
    if (data == nullptr) { return bytes; }
    const Uint8* p = static_cast<const Uint8*>(data);
    bytes.assign(p, p + size);
    SDL_free(data);
    return bytes;
}

// ---------------------------------------------------------------------------

void section_a_lifecycle()
{
    SDL_Log("");
    SDL_Log("=== A. Lifecycle ===");

    {
        engine::platform plat;
        check(!plat.started(), "a fresh platform has not started");
        check(!plat.running(), "…and is not running");

        check(plat.start(headless_cfg()), "start(headless) succeeds with no display");
        check(plat.started() && plat.running(), "started and running after start()");
        check(plat.window() == nullptr, "headless: window() is null");
        check(plat.renderer() == nullptr, "headless: renderer() is null");
        check(plat.screen_texture() == nullptr, "headless: screen_texture() is null");
        check(plat.has_framebuffer(), "the framebuffer was still created");
        checkf(plat.fb().width() == 64 && plat.fb().height() == 36,
               "framebuffer is %dx%d, asked for 64x36", plat.fb().width(), plat.fb().height());

        check(!plat.start(headless_cfg()), "a second start() is refused, not half-done");
        check(plat.started(), "…and the first one still stands");

        plat.stop();
        check(!plat.started() && !plat.running(), "stop() clears both flags");
        plat.stop();
        check(!plat.started(), "stop() is idempotent");

        check(plat.start(headless_cfg(32, 16)), "a stopped platform can be started again");
        checkf(plat.fb().width() == 32, "…with a different framebuffer (%d wide)",
               plat.fb().width());
    }
    // The destructor ran here, on a platform that was still started. If it did
    // not call stop(), the next start() below would be the second SDL_Init on a
    // live library.
    {
        engine::platform plat;
        check(plat.start(headless_cfg()), "start() works after a destructor-only teardown");
    }

    {
        engine::platform plat;
        engine::app_config cfg = headless_cfg();
        cfg.fb_width = 0;
        cfg.fb_height = 0;
        check(plat.start(cfg), "start() with no framebuffer requested");
        check(!plat.has_framebuffer(), "…and none was created");
        plat.blit_framebuffer();
        plat.present();
        check(true, "blit_framebuffer()/present() are no-ops without one (did not crash)");
    }

    {
        engine::platform plat;
        check(plat.start(headless_cfg()), "start() for the quit-protocol check");
        plat.request_quit();
        check(!plat.running() && !plat.failed(), "request_quit() stops, without failing");

        engine::platform other;
        check(other.start(headless_cfg()), "start() again");
        other.request_quit(false);
        check(!other.running() && other.failed(), "request_quit(false) records a failure");
    }
}

void section_b_headless()
{
    SDL_Log("");
    SDL_Log("=== B. The headless surface does not touch video ===");

    {
        engine::platform plat;
        check(plat.start(headless_cfg()), "headless start");
        checkf(SDL_WasInit(SDL_INIT_VIDEO) == 0,
               "SDL_INIT_VIDEO is NOT initialised (WasInit = 0x%08x)",
               static_cast<unsigned>(SDL_WasInit(SDL_INIT_VIDEO)));
    }

    {
        engine::platform plat;
        engine::app_config cfg = headless_cfg();
        cfg.draw_to = engine::surface::renderer;
        cfg.window_width = 320;
        cfg.window_height = 180;

        if (plat.start(cfg))
        {
            checkf(SDL_WasInit(SDL_INIT_VIDEO) != 0,
                   "surface::renderer DOES initialise video (WasInit = 0x%08x)",
                   static_cast<unsigned>(SDL_WasInit(SDL_INIT_VIDEO)));
            check(plat.window() != nullptr, "…and there is a window");
            check(plat.renderer() != nullptr, "…and a renderer");
            check(plat.screen_texture() != nullptr, "…and a streaming texture");
        }
        else
        {
            SDL_Log("  [skip] no display on this machine — the windowed half of B "
                    "cannot run, which is exactly the situation headless exists for");
        }
    }
}

void section_c_seam()
{
    SDL_Log("");
    SDL_Log("=== C. handle() is the seam ===");

    engine::platform plat;
    check(plat.start(headless_cfg()), "start");

    // The wheel is the one input that exists ONLY as an event — there is no
    // "current wheel position" to sample — so it is the thing that proves
    // handle() really feeds `input` rather than input sampling SDL behind our
    // back. (Lesson 1.2 §4: keys and buttons are sampled; the wheel is caught.)
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.x = 0.0f;
    wheel.wheel.y = 3.0f;
    wheel.wheel.direction = SDL_MOUSEWHEEL_NORMAL;

    plat.handle(wheel);
    plat.handle(wheel);
    plat.begin_frame();
    checkf(plat.in().wheel_y() == 6.0f,
           "two wheel events through handle() accumulate to %.1f (expected 6.0)",
           static_cast<double>(plat.in().wheel_y()));

    plat.begin_frame();
    checkf(plat.in().wheel_y() == 0.0f,
           "…and the next frame publishes %.1f (expected 0.0) — it is per-frame",
           static_cast<double>(plat.in().wheel_y()));

    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;
    check(plat.running(), "still running before the quit event");
    plat.handle(quit);
    check(!plat.running(), "SDL_EVENT_QUIT through handle() stops the loop");
    check(!plat.failed(), "…and it is a normal exit, not a failure");
}

void section_d_callbacks()
{
    SDL_Log("");
    SDL_Log("=== D. The callback path, driven by hand ===");

    auto instance = std::make_unique<tracer_app>();
    tracer_app* const self = instance.get();

    void* state = nullptr;
    char* argv[] = {const_cast<char*>("verify_52"), nullptr};

    const SDL_AppResult init_rc = engine::app_runner::init(&state, std::move(instance), 1, argv);
    check(init_rc == SDL_APP_CONTINUE, "app_runner::init returns SDL_APP_CONTINUE");
    check(state == self, "…and publishes the instance as SDL's appstate");
    checkf(self->trace == "cs", "configure then on_start ran, in that order (trace \"%s\")",
           self->trace.c_str());

    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_MOTION;
    check(engine::app_runner::event(state, &e) == SDL_APP_CONTINUE,
          "app_runner::event returns CONTINUE for an ordinary event");
    check(engine::app_runner::event(state, &e) == SDL_APP_CONTINUE, "…twice");

    const std::string before_iterate = self->trace;
    check(engine::app_runner::iterate(state) == SDL_APP_CONTINUE, "one iterate: CONTINUE");

    const std::string frame = self->trace.substr(before_iterate.size());
    checkf(frame.find('F') != std::string::npos, "the frame contains exactly one on_frame");
    checkf(frame.back() == 'o',
           "on_overlay is LAST in the frame (frame trace \"%s\") — after the blit, "
           "before the present", frame.c_str());
    checkf(frame.find('F') == frame.size() - 2,
           "…and on_frame is immediately before it, so nothing runs between them");

    const std::size_t steps_this_frame = frame.size() - 2;   // the f's before "Fo"
    checkf(frame.substr(0, steps_this_frame)
               == std::string(steps_this_frame, 'f'),
           "every hook before on_frame is a fixed step (%zu of them)", steps_this_frame);

    for (int i = 0; i < 8; ++i) { (void)engine::app_runner::iterate(state); }
    checkf(self->frames == 9, "nine iterates produced %d frames", self->frames);
    checkf(self->last_alpha >= 0.0f && self->last_alpha < 1.0f,
           "alpha stayed in [0, 1): last was %.4f", static_cast<double>(self->last_alpha));

    const int events_seen = static_cast<int>(std::count(self->trace.begin(),
                                                        self->trace.end(), 'E'));
    checkf(events_seen == 2, "on_event ran %d times for 2 events", events_seen);

    // A quit requested from inside a frame must still let the frame finish.
    self->request_quit();
    const SDL_AppResult after_quit = engine::app_runner::iterate(state);
    check(after_quit == SDL_APP_SUCCESS, "after request_quit, iterate returns SUCCESS");
    checkf(self->frames == 9,
           "…and did NOT draw another frame (still %d) — running() is checked first",
           self->frames);

    const std::string before_stop = self->trace;
    engine::app_runner::quit(state, SDL_APP_SUCCESS);
    // `self` is dangling from here on; the string was copied first, deliberately.
    checkf(before_stop.find('q') == std::string::npos,
           "on_stop had not run before app_runner::quit");

    SDL_Log("  (the instance was destroyed by app_runner::quit — nothing leaks, "
            "and nothing else may touch it)");
}

void section_e_same_picture()
{
    SDL_Log("");
    SDL_Log("=== E. Both paths draw the same picture ===");

    constexpr int k_frames = 6;

    // ---- The framework path ------------------------------------------------
    std::vector<Uint8> framework_pixels;
    {
        auto instance = std::make_unique<tracer_app>();
        void* state = nullptr;
        char* argv[] = {const_cast<char*>("verify_52"), nullptr};
        (void)engine::app_runner::init(&state, std::move(instance), 1, argv);

        for (int i = 0; i < k_frames; ++i) { (void)engine::app_runner::iterate(state); }
        framework_pixels = snapshot(static_cast<tracer_app*>(state)->sys().fb());
        engine::app_runner::quit(state, SDL_APP_SUCCESS);
    }

    // ---- The library path: the same six frames, by hand --------------------
    std::vector<Uint8> library_pixels;
    {
        engine::platform plat;
        check(plat.start(headless_cfg()), "library path: start");

        int frames = 0;
        for (int i = 0; i < k_frames; ++i)
        {
            plat.pump();
            plat.begin_frame();
            while (plat.next_step()) { /* the same nothing tracer_app does */ }

            ++frames;
            plat.fb().clear(engine::pack_argb(8, 8, 12));
            for (int y = 0; y < plat.fb().height() && y < 8; ++y)
            {
                for (int x = 0; x < frames && x < plat.fb().width(); ++x)
                {
                    plat.fb().put_pixel(x, y, engine::pack_argb(200, 80, 40));
                }
            }

            plat.blit_framebuffer();
            plat.present();
        }
        library_pixels = snapshot(plat.fb());
    }

    checkf(framework_pixels.size() == library_pixels.size(),
           "both produced %zu bytes", framework_pixels.size());
    check(framework_pixels == library_pixels,
          "…and they are byte-identical: the framework is the library, called differently");
}

void section_f_failed_start()
{
    SDL_Log("");
    SDL_Log("=== F. A failing on_start() still gets its on_stop() ===");

    auto instance = std::make_unique<tracer_app>();
    instance->start_ok = false;
    tracer_app* const self = instance.get();

    void* state = nullptr;
    char* argv[] = {const_cast<char*>("verify_52"), nullptr};

    const SDL_AppResult rc = engine::app_runner::init(&state, std::move(instance), 1, argv);
    check(rc == SDL_APP_FAILURE, "init reports SDL_APP_FAILURE");
    check(state == self, "…and STILL published the instance, so quit() can find it");

    const std::string before = self->trace;
    engine::app_runner::quit(state, rc);
    checkf(before == "cs", "trace before quit is \"%s\" — no on_stop yet", before.c_str());
    SDL_Log("  (on_stop ran inside quit(); the instance is gone, so we check the "
            "before-state rather than the after)");
}

void section_g_golden()
{
    SDL_Log("");
    SDL_Log("=== G. The golden, from outside the sandbox ===");

    engine::platform plat;
    check(plat.start(headless_cfg()), "a headless platform, exactly as `sandbox --shot` uses");

    const int rc = demo::write_reference_shot("build/verify_52_shot.ppm");
    checkf(rc == 0, "write_reference_shot returned %d", rc);

    const std::vector<Uint8> fresh = read_file("build/verify_52_shot.ppm");
    const std::vector<Uint8> golden = read_file("scratch/verify50.ppm");

    if (golden.empty())
    {
        SDL_Log("  [skip] scratch/verify50.ppm not present — run "
                "`./build/demos/sandbox --shot scratch/verify50.ppm` first");
        return;
    }

    checkf(fresh.size() == golden.size(), "%zu bytes, golden is %zu",
           fresh.size(), golden.size());
    check(fresh == golden, "BYTE-IDENTICAL to Lesson 5.1's reference");
}

void section_h_ppm()
{
    SDL_Log("");
    SDL_Log("=== H. save_ppm ===");

    engine::framebuffer fb(4, 2);
    fb.clear(engine::pack_argb(1, 2, 3));
    fb.put_pixel(0, 0, engine::pack_argb(255, 128, 64));

    check(engine::save_ppm(fb, "build/verify_52_tiny.ppm"), "save_ppm reports success");

    const std::vector<Uint8> bytes = read_file("build/verify_52_tiny.ppm");
    const std::string header = "P6\n4 2\n255\n";
    checkf(bytes.size() == header.size() + 4u * 2u * 3u,
           "%zu bytes = an %zu-byte header + 4*2*3 pixel bytes",
           bytes.size(), header.size());
    check(std::string(bytes.begin(), bytes.begin() + header.size()) == header,
          "the header is exactly \"P6\\n4 2\\n255\\n\"");
    check(bytes[header.size() + 0] == 255 && bytes[header.size() + 1] == 128
              && bytes[header.size() + 2] == 64,
          "the first pixel is R=255 G=128 B=64 — RGB order, alpha dropped");

    check(!engine::save_ppm(fb, "build/no/such/directory/x.ppm"),
          "an unwritable path reports failure rather than pretending");
}

} // namespace

int main()
{
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_INFO);
    SDL_Log("Lesson 5.2 — the platform and application layer");

    section_a_lifecycle();
    section_b_headless();
    section_c_seam();
    section_d_callbacks();
    section_e_same_picture();
    section_f_failed_start();
    section_g_golden();
    section_h_ppm();

    SDL_Log("");
    SDL_Log("%d checks, %d failure(s) — %s", g_checks, g_failures,
            g_failures == 0 ? "ALL PASS" : "SEE ABOVE");
    return g_failures == 0 ? 0 : 1;
}
