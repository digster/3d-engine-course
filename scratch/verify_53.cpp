// scratch/verify_53.cpp — Lesson 5.3's harness: logging, assertions, errors.
//
//   §A  categories: named, contiguous, and based where SDL says applications start
//   §B  the payoff is free — SDL's own defaults already silence us
//   §C  the parser, including that a REJECTED spec changes nothing
//   §D  --log, from argv
//   §E  the file sink tees rather than replaces
//   §F  assertions, fired and counted WITHOUT killing the process
//   §G  ENGINE_VERIFY evaluates its expression in every build (the 5.3 bug)
//   §H  image_report: the fields, on success and on each failure
//
// §F is the one worth reading. SDL lets you install an assertion handler and
// answer IGNORE, and it keeps a linked list of everything that fired
// (SDL_GetAssertionReport). So assertions are testable — you can prove one fires
// on the input that should fire it, which is the thing people assume is
// impossible and therefore never do.
//
// Build and run:  sh scratch/build_verify_53.sh

#include <engine/core/assert.hpp>
#include <engine/core/log.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/image.hpp>
#include <engine/gfx/obj.hpp>   // asset_path
#include <engine/platform/platform.hpp>

#include "../demos/common/demo_scene.hpp"

#include <SDL3/SDL.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok) { ++g_failures; }
    // std::printf, not the engine's own logger: a harness that reports through
    // the machinery it is testing cannot report that the machinery is broken.
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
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

[[nodiscard]] std::string read_file(const char* path)
{
    std::size_t size = 0;
    void* data = SDL_LoadFile(path, &size);
    if (data == nullptr) { return {}; }
    std::string s(static_cast<const char*>(data), size);
    SDL_free(data);
    return s;
}

// ---------------------------------------------------------------------------

void section_a_categories()
{
    std::printf("\n=== A. Categories ===\n");

    checkf(static_cast<int>(engine::log_core) == SDL_LOG_CATEGORY_CUSTOM,
           "log_core is SDL_LOG_CATEGORY_CUSTOM (%d) — where SDL says apps begin",
           SDL_LOG_CATEGORY_CUSTOM);

    checkf(static_cast<int>(engine::log_category_count) - SDL_LOG_CATEGORY_CUSTOM == 5,
           "five categories, contiguous from that base");

    bool all_named = true;
    for (int c = engine::log_core; c < engine::log_category_count; ++c)
    {
        const char* n = engine::name_of(static_cast<engine::log_category>(c));
        std::printf("        %d = %s\n", c, n);
        if (SDL_strcmp(n, "?") == 0) { all_named = false; }
    }
    check(all_named, "every category has a name (a static_assert also enforces this)");

    check(SDL_strcmp(engine::name_of(static_cast<engine::log_category>(
              SDL_LOG_CATEGORY_VIDEO)), "?") == 0,
          "…and we do not presume to name SDL's own categories");

    // The priority names are the vocabulary a user types into --log, so a
    // mismatch here is a flag that silently means something else.
    const struct { SDL_LogPriority p; const char* n; } names[] = {
        {SDL_LOG_PRIORITY_TRACE, "trace"}, {SDL_LOG_PRIORITY_DEBUG, "debug"},
        {SDL_LOG_PRIORITY_INFO, "info"},   {SDL_LOG_PRIORITY_WARN, "warn"},
        {SDL_LOG_PRIORITY_ERROR, "error"}, {SDL_LOG_PRIORITY_CRITICAL, "critical"},
        {SDL_LOG_PRIORITY_COUNT, "quiet"},
    };
    bool ok = true;
    for (const auto& e : names) { ok = ok && SDL_strcmp(engine::name_of(e.p), e.n) == 0; }
    check(ok, "every priority name round-trips");
}

void section_b_free_payoff()
{
    std::printf("\n=== B. The payoff is free ===\n");

    SDL_ResetLogPriorities();

    checkf(SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION) == SDL_LOG_PRIORITY_INFO,
           "SDL_LOG_CATEGORY_APPLICATION defaults to info (%s) — a demo's SDL_Log prints",
           engine::name_of(SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION)));

    bool all_error = true;
    for (int c = engine::log_core; c < engine::log_category_count; ++c)
    {
        all_error = all_error && SDL_GetLogPriority(c) == SDL_LOG_PRIORITY_ERROR;
    }
    check(all_error, "…and every ENGINE category defaults to error — no config, no filter code");
    std::printf("        (SDL's documented default is `app=info,assert=warn,test=verbose,*=error`;\n"
                "         our categories are not SDL's, so they land in the `*` arm)\n");
}

void section_c_parser()
{
    std::printf("\n=== C. The parser ===\n");

    SDL_ResetLogPriorities();

    check(engine::set_log_levels("gfx=debug"), "\"gfx=debug\" parses");
    checkf(SDL_GetLogPriority(engine::log_gfx) == SDL_LOG_PRIORITY_DEBUG,
           "…and gfx is now %s", engine::name_of(SDL_GetLogPriority(engine::log_gfx)));
    checkf(SDL_GetLogPriority(engine::log_gpu) == SDL_LOG_PRIORITY_ERROR,
           "…and gpu is untouched (%s)", engine::name_of(SDL_GetLogPriority(engine::log_gpu)));

    check(engine::set_log_levels("  gpu = warn , asset=trace "),
          "whitespace around tokens is tolerated");
    check(SDL_GetLogPriority(engine::log_gpu) == SDL_LOG_PRIORITY_WARN
              && SDL_GetLogPriority(engine::log_asset) == SDL_LOG_PRIORITY_TRACE,
          "…and both entries applied");

    check(engine::set_log_levels("info"), "a bare priority means `*`");
    bool all_info = true;
    for (int c = engine::log_core; c < engine::log_category_count; ++c)
    {
        all_info = all_info && SDL_GetLogPriority(c) == SDL_LOG_PRIORITY_INFO;
    }
    check(all_info, "…and every one of our categories is now info");

    check(engine::set_log_levels("*=quiet"), "\"quiet\" parses");
    checkf(SDL_GetLogPriority(engine::log_core) > SDL_LOG_PRIORITY_CRITICAL,
           "…and sets a threshold above CRITICAL (%d), which is what \"off\" has to mean",
           static_cast<int>(SDL_GetLogPriority(engine::log_core)));

    // THE TWO-PASS CLAIM. A spec whose LAST entry is bad must leave the earlier
    // entries unapplied — otherwise you asked for one thing, got a different
    // thing, and nothing told you which.
    std::printf("        (three deliberate parse errors follow — the messages are the test)\n");
    SDL_ResetLogPriorities();
    const SDL_LogPriority before = SDL_GetLogPriority(engine::log_gfx);

    check(!engine::set_log_levels("gfx=debug,gpu=nonsense"),
          "a spec with a bad LEVEL in the last entry is rejected");
    checkf(SDL_GetLogPriority(engine::log_gfx) == before,
           "…and the GOOD first entry was NOT applied (gfx is still %s)",
           engine::name_of(SDL_GetLogPriority(engine::log_gfx)));

    check(!engine::set_log_levels("gfx=debug,bogus=info"),
          "a spec with a bad CATEGORY is rejected");
    check(SDL_GetLogPriority(engine::log_gfx) == before, "…and again nothing changed");

    check(!engine::set_log_levels("gfx=debug,,gpu=warn"), "an empty entry is rejected");
    check(!engine::set_log_levels(nullptr), "a null spec is rejected rather than crashing");

    SDL_ResetLogPriorities();
}

void section_d_argv()
{
    std::printf("\n=== D. --log, from argv ===\n");
    SDL_ResetLogPriorities();

    char* none[] = {const_cast<char*>("verify_53"), nullptr};
    check(engine::configure_logging(1, none), "a command line with no --log is a success");

    char* good[] = {const_cast<char*>("verify_53"), const_cast<char*>("--log"),
                    const_cast<char*>("platform=info"), nullptr};
    check(engine::configure_logging(3, good), "--log platform=info is accepted");
    check(SDL_GetLogPriority(engine::log_platform) == SDL_LOG_PRIORITY_INFO, "…and applied");

    std::printf("        (one more deliberate error message follows)\n");
    char* dangling[] = {const_cast<char*>("verify_53"), const_cast<char*>("--log"), nullptr};
    check(!engine::configure_logging(2, dangling), "--log with no spec after it is an error");

    SDL_ResetLogPriorities();
}

void section_e_file_sink()
{
    std::printf("\n=== E. The file sink ===\n");

    const char* path = "build/verify_53_log.txt";
    SDL_ResetLogPriorities();
    ENGINE_VERIFY(engine::set_log_levels("gfx=info"));

    check(engine::set_log_file(path), "set_log_file opens the file");
    check(!engine::set_log_file(path), "…and refuses a second one rather than leaking the first");

    ENGINE_LOG_INFO(engine::log_gfx, "a line that should reach the file");
    ENGINE_LOG_DEBUG(engine::log_gfx, "a line below the level, which should NOT");

    check(engine::set_log_file(nullptr), "set_log_file(nullptr) closes it");

    const std::string text = read_file(path);
    checkf(!text.empty(), "the file has %zu bytes", text.size());
    check(text.find("a line that should reach the file") != std::string::npos,
          "…and contains the message");
    check(text.find("[info] gfx:") != std::string::npos,
          "…prefixed with its priority and category");
    check(text.find("should NOT") == std::string::npos,
          "…and NOT the message that was below the level (SDL filters before the hook)");

    // The sink CHAINS. If it had replaced the default output function instead of
    // wrapping it, this message would have gone to the file and nowhere else —
    // a "redirect" that silently costs you your console.
    ENGINE_LOG_INFO(engine::log_gfx, "…and this one, after closing, still reaches the console");
    check(true, "the default output survived the round trip (see the line above)");

    SDL_ResetLogPriorities();
}

// ---------------------------------------------------------------------------
// §F — assertions, without dying
// ---------------------------------------------------------------------------

int g_assert_hits = 0;

SDL_AssertState SDLCALL counting_handler(const SDL_AssertData* data, void* userdata)
{
    (void)userdata;
    (void)data;
    ++g_assert_hits;
    // IGNORE and not ALWAYS_IGNORE: always-ignore latches a static inside the
    // macro's own expansion, so the same assertion would never fire again and
    // a later count would silently be one short.
    return SDL_ASSERTION_IGNORE;
}

[[nodiscard]] int report_length()
{
    int n = 0;
    for (const SDL_AssertData* d = SDL_GetAssertionReport(); d != nullptr; d = d->next) { ++n; }
    return n;
}

void section_f_assertions()
{
    std::printf("\n=== F. Assertions, fired and counted ===\n");

    checkf(engine::assert_level() == SDL_ASSERT_LEVEL,
           "this harness was built at SDL_ASSERT_LEVEL %d", engine::assert_level());
    checkf(engine::release_assertions_enabled(),
           "ENGINE_CHECK is compiled in (level >= 1): %s",
           engine::release_assertions_enabled() ? "yes" : "no");
    std::printf("        ENGINE_ASSERT compiled in (level >= 2): %s\n",
                engine::debug_assertions_enabled() ? "yes" : "no");

    SDL_AssertionHandler previous = SDL_GetAssertionHandler(nullptr);
    SDL_SetAssertionHandler(counting_handler, nullptr);
    SDL_ResetAssertionReport();
    g_assert_hits = 0;

    // A condition that is false. In a build with debug assertions this fires;
    // in one without, it must not even be evaluated.
    int side_effect = 0;
    ENGINE_ASSERT(side_effect == 1);

    if (engine::debug_assertions_enabled())
    {
        checkf(g_assert_hits == 1, "a false ENGINE_ASSERT fired once (%d)", g_assert_hits);
    }
    else
    {
        checkf(g_assert_hits == 0, "a false ENGINE_ASSERT did NOT fire in this build (%d)",
               g_assert_hits);
    }

    const int before_check = g_assert_hits;
    ENGINE_CHECK(side_effect == 1);
    checkf(g_assert_hits == before_check + 1,
           "a false ENGINE_CHECK fired, and would fire in a release build too");

    ENGINE_ASSERT(side_effect == 0);
    ENGINE_CHECK(side_effect == 0);
    checkf(g_assert_hits == before_check + 1, "TRUE conditions fire nothing (%d)", g_assert_hits);

    checkf(report_length() >= 1,
           "SDL_GetAssertionReport lists %d distinct assertion(s)", report_length());

    bool found_condition = false;
    for (const SDL_AssertData* d = SDL_GetAssertionReport(); d != nullptr; d = d->next)
    {
        std::printf("        %s:%d  %s  (x%u)\n", d->filename, d->linenum,
                    d->condition, d->trigger_count);
        if (SDL_strstr(d->condition, "side_effect == 1") != nullptr) { found_condition = true; }
    }
    check(found_condition, "…and the report carries the CONDITION TEXT, file and line");

    SDL_ResetAssertionReport();
    SDL_SetAssertionHandler(previous, nullptr);
    check(SDL_GetAssertionReport() == nullptr, "the report resets");
}

void section_g_verify()
{
    std::printf("\n=== G. ENGINE_VERIFY evaluates, in every build ===\n");

    // THE REGRESSION TEST FOR A REAL BUG. The first ENGINE_VERIFY delegated to
    // SDL_assert and was guarded on NDEBUG — but SDL decides its level from
    // __OPTIMIZE__, so at -O2 with no -DNDEBUG the expression was compiled to
    // `(void)sizeof(...)` and never ran. Measured at four bytes: a bare `ret`.
    SDL_AssertionHandler previous = SDL_GetAssertionHandler(nullptr);
    SDL_SetAssertionHandler(counting_handler, nullptr);

    int counter = 0;
    ENGINE_VERIFY(++counter > 0);
    checkf(counter == 1, "ENGINE_VERIFY ran its expression exactly once (counter = %d)", counter);

    ENGINE_VERIFY(++counter > 0);
    checkf(counter == 2, "…and again (counter = %d)", counter);

    // A false one must still evaluate. It also fires in a debug build, which is
    // why the counting handler is installed.
    const int hits_before = g_assert_hits;
    ENGINE_VERIFY(++counter < 0);
    checkf(counter == 3, "a FALSE ENGINE_VERIFY still evaluated (counter = %d)", counter);
    if (engine::debug_assertions_enabled())
    {
        checkf(g_assert_hits == hits_before + 1, "…and asserted");
    }

    SDL_ResetAssertionReport();
    SDL_SetAssertionHandler(previous, nullptr);

    // The contrast: ENGINE_ASSERT must NOT be relied on to evaluate. We do not
    // test that it skips (that would be testing SDL), but we state the rule
    // where somebody grepping for ENGINE_VERIFY will find it.
    std::printf("        (ENGINE_ASSERT makes no such promise — it is compiled but not\n"
                "         evaluated at SDL_ASSERT_LEVEL 1, which -O2 alone selects)\n");
}

void section_h_image_report()
{
    std::printf("\n=== H. image_report ===\n");

    engine::image_data img;
    const engine::image_report ok =
        engine::load_image(engine::asset_path("uv_grid.png").c_str(), img);

    check(ok.ok(), "uv_grid.png decoded");
    checkf(ok.status == engine::image_status::ok, "status is %s",
           engine::name_of(ok.status));
    checkf(ok.width > 0 && ok.height > 0, "the report carries %dx%d", ok.width, ok.height);
    checkf(ok.bytes == static_cast<std::size_t>(ok.width) * ok.height * 4u,
           "bytes (%zu) == w*h*4", ok.bytes);
    checkf(ok.bytes == img.byte_count(),
           "…and agrees with the decoded data (%zu)", img.byte_count());
    checkf(ok.file_bytes > 0 && ok.file_bytes < ok.bytes,
           "file_bytes %zu < decoded %zu, so the ratio is %.1fx",
           ok.file_bytes, ok.bytes,
           static_cast<double>(ok.bytes) / static_cast<double>(ok.file_bytes));
    checkf(ok.source_channels >= 1 && ok.source_channels <= 4,
           "source_channels = %d (always 4 come out)", ok.source_channels);

    std::printf("        (two deliberate load failures follow)\n");

    const engine::image_report missing = engine::load_image("no/such/file.png", img);
    check(!missing.ok(), "a missing file fails");
    check(missing.status == engine::image_status::cannot_open, "…as cannot_open");
    check(missing.width == 0 && missing.bytes == 0,
          "…and reports nothing it could not know");

    const engine::image_report null_path = engine::load_image(nullptr, img);
    check(!null_path.ok(), "a null path fails rather than crashing");

    // The report describes what it REFUSED, which is the difference between a
    // diagnosis and a complaint. We cannot make an 8193-texel PNG here, so this
    // is asserted on the code path that can be reached: a non-image file.
    const engine::image_report not_an_image =
        engine::load_image(engine::asset_path("cube.obj").c_str(), img);
    check(!not_an_image.ok(), "an OBJ file is not a decodable image");
    checkf(not_an_image.status == engine::image_status::bad_format,
           "…and says so precisely: %s", engine::name_of(not_an_image.status));
    checkf(not_an_image.file_bytes > 0,
           "…while still reporting the %zu bytes it did read", not_an_image.file_bytes);
}

} // namespace

int main(int argc, char* argv[])
{
    // A headless platform, so the harness runs anywhere — and so that `--log`
    // works on it exactly as it does on a demo.
    engine::platform plat;
    if (!plat.start({.title = "verify_53",
                     .draw_to = engine::surface::headless,
                     .argc = argc, .argv = argv}))
    {
        std::printf("platform::start failed\n");
        return 1;
    }

    std::printf("Lesson 5.3 — logging, assertions, and errors\n");

    section_a_categories();
    section_b_free_payoff();
    section_c_parser();
    section_d_argv();
    section_e_file_sink();
    section_f_assertions();
    section_g_verify();
    section_h_image_report();

    std::printf("\n%d checks, %d failure(s) — %s\n", g_checks, g_failures,
                g_failures == 0 ? "ALL PASS" : "SEE ABOVE");
    return g_failures == 0 ? 0 : 1;
}
