// scratch/verify_310.cpp — the numeric harness behind Lesson 3.10.
//
//   A. THE INSTRUMENT, MEASURED BEFORE IT IS TRUSTED. The counter's resolution,
//      the cost of reading it, the cost of a scope_timer, and how large a batch
//      has to be before the answer stops being about the clock.
//   B. THE OBSERVER EFFECT. The same loop with a timer around each iteration.
//      This is why the profiler's zones are coarse and why nobody instruments a
//      pixel.
//   C. THE FRAME BUDGET, and a prediction gotten wrong on purpose first. Two
//      resolutions, because the answer is a different answer at each.
//   D. PIXELS PER TRIANGLE IS THE AXIS. Tessellation sweep at fixed coverage,
//      resolution sweep at fixed geometry, and the crossover between them.
//   E. ANATOMY OF THE FILL. A ladder of fill styles, each differing from the one
//      above it by one thing, over identical geometry.
//   F. THE ENCODE. Four candidate implementations, each timed AND checked for
//      error, because either number alone picks the wrong one.
//   G. CACHE, FIRST CONTACT. A texture-size sweep with the sample count held
//      fixed, so the only variable is whether the image fits in cache.
//   H. BEFORE AND AFTER, with the speedup PREDICTED from §E and §F before it is
//      measured. Amdahl's law as an arithmetic check on our own work.
//   I. WHAT THE OPTIMISATION COST US, in pixels.
//
// Build (SDL3 headers and library come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_310.cpp \
//       src/core/profile.cpp \
//       src/gfx/{mesh,obj,clip,raster,texture,framebuffer,depth_buffer,colour}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_310

#include "core/profile.hpp"
#include "gfx/clip.hpp"
#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/light.hpp"
#include "gfx/mesh.hpp"
#include "gfx/raster.hpp"
#include "gfx/texture.hpp"
#include "gfx/viewport.hpp"
#include "math/mat4.hpp"
#include "math/transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

namespace {

int failures = 0;
constexpr float PI = 3.14159265358979f;
const Uint32 k_bg = engine::pack_argb(12, 14, 20);

void check(bool ok, const char* what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) { ++failures; }
}

int px(float v)
{
    if (!(v > -8000.f)) { return -8000; }
    if (!(v < 8000.f)) { return 8000; }
    return static_cast<int>(std::lround(v));
}

/// A sink the optimiser cannot see through.
///
/// Every benchmark below computes something and then throws it away, and a
/// compiler that can prove the result is unused is entitled to delete the work
/// that produced it — which is how a "3000x speedup" gets published. Accumulating
/// into a `volatile` forces the store to actually happen.
volatile Uint32 g_sink = 0;
volatile float g_fsink = 0.0f;

/// Nanoseconds for one call of `fn`, run `reps` times.
///
/// THE SHAPE EVERY MICROBENCHMARK IN THIS COURSE HAS: time the batch, divide by
/// the count. Timing one iteration measures the clock (§A).
template <typename F>
[[nodiscard]] double bench_ns(int reps, F&& fn)
{
    const Uint64 t0 = SDL_GetPerformanceCounter();
    for (int i = 0; i < reps; ++i) { fn(); }
    const Uint64 t1 = SDL_GetPerformanceCounter();
    const double secs = static_cast<double>(t1 - t0) /
                        static_cast<double>(SDL_GetPerformanceFrequency());
    return secs * 1.0e9 / reps;
}

/// The best of `trials` batches.
///
/// **The minimum, not the mean.** Noise on a benchmark is one-sided: the machine
/// can always be slower than the code (a context switch, a migration to another
/// core, a frequency drop) and can never be faster. So the smallest observation
/// is the closest to the truth, and averaging deliberately mixes the signal with
/// interference. The median is right for a FRAME (§2.4 — a frame's cost genuinely
/// varies and you want the typical one); the minimum is right for a KERNEL, where
/// there is one true cost and everything above it is contamination.
template <typename F>
[[nodiscard]] double best_ns(int trials, int reps, F&& fn)
{
    double best = 1.0e30;
    for (int t = 0; t < trials; ++t) { best = std::min(best, bench_ns(reps, fn)); }
    return best;
}

// ===========================================================================
// The capstone scene — the thing being measured, built once and reused
// ===========================================================================

/// A quad in the y = 0 plane, tiled with `tiles` repeats of the texture.
struct floor_quad
{
    std::vector<engine::vec3> vertices;
    std::vector<engine::vec2> uvs;
    std::vector<engine::vec3> normals;
    std::vector<std::uint16_t> indices;

    [[nodiscard]] engine::mesh view() const
    {
        return engine::mesh{.vertices = vertices, .indices = indices,
                            .uvs = uvs, .normals = normals};
    }
};

[[nodiscard]] floor_quad make_floor(float half, float near_z, float far_z, float tiles)
{
    floor_quad g;
    const float z[2] = {near_z, far_z};
    for (int j = 0; j < 2; ++j)
    {
        for (int i = 0; i < 2; ++i)
        {
            const float x = (i == 0) ? -half : half;
            g.vertices.push_back({x, 0.0f, z[j]});
            g.uvs.push_back({(x / (2.0f * half) + 0.5f) * tiles,
                             (z[j] - near_z) / (far_z - near_z) * tiles});
            g.normals.push_back({0.0f, 1.0f, 0.0f});
        }
    }
    g.indices = {0, 2, 3, 0, 3, 1};
    return g;
}

/// Everything the capstone frame draws, owned in one place.
struct capstone_scene
{
    floor_quad floor = make_floor(9.0f, 6.0f, -30.0f, 12.0f);
    engine::mesh_data torus = engine::make_torus(48, 24, 1.15f, 0.42f);
    engine::texture floor_tex = engine::make_checker(64, 8, 0xFFE8E2D6u, 0xFF3A4058u);
    engine::texture body_tex = engine::make_uv_grid(64);

    engine::lighting lights{};
    engine::vec3 eye{0.0f, 1.9f, 6.2f};
    engine::mat4 view{};
    engine::mat4 proj{};

    capstone_scene()
    {
        engine::flip_uv_v(torus);
        lights.key.direction = engine::normalised_or({-0.5f, -0.8f, -0.35f}, {0, -1, 0});
        lights.key.colour = {1.0f, 0.97f, 0.90f};
        lights.key.intensity = 1.0f;
        lights.ambient = {0.06f, 0.07f, 0.09f};
        view = engine::look_at(eye, {0.0f, 0.85f, -1.0f}, {0.0f, 1.0f, 0.0f});
        proj = engine::perspective(55.0f * PI / 180.0f, 16.0f / 9.0f, 0.3f, 100.0f);
    }
};

/// One draw of one mesh through the whole chain, with the vertex stage and the
/// fragment stage timed SEPARATELY.
///
/// This is the smallest unit the frame budget is built out of, and it is written
/// so that `collect` and `fill` cannot overlap: the projected triangles are
/// gathered into a vector first, and only then rasterized. That is not how a
/// naive renderer is written — the obvious version projects and fills a triangle
/// at a time — and the difference is entirely so the two phases can be measured
/// apart. **Instrumentation shapes the code it measures**, and pretending
/// otherwise is how people end up with a profiler whose zones interleave.
struct staged_triangle
{
    engine::vertex v[3];
    float sort_key = 0.0f;
};

void collect(std::vector<staged_triangle>& out, const engine::mesh& m,
             const engine::mat4& model, const engine::mat4& view,
             const engine::mat4& proj, const engine::viewport& vp,
             std::vector<engine::vec4>& clip_scratch)
{
    const engine::mat4 mv = view * model;
    const engine::mat3 nrm = engine::normal_matrix(model);

    clip_scratch.clear();
    clip_scratch.reserve(m.vertices.size());
    for (const engine::vec3& v : m.vertices)
    {
        clip_scratch.push_back(proj * engine::point(engine::xyz(mv * engine::point(v))));
    }

    for (std::size_t f = 0; f < m.triangle_count(); ++f)
    {
        const std::size_t idx[3] = {m.indices[f * 3], m.indices[f * 3 + 1],
                                    m.indices[f * 3 + 2]};

        engine::clip_vertex src[3];
        for (int k = 0; k < 3; ++k)
        {
            const std::size_t i = idx[static_cast<std::size_t>(k)];
            src[k] = {clip_scratch[i], m.uv_at(i), 0xFFFFFFFFu,
                      nrm * m.normal_at(i), engine::xyz(model * engine::point(m.vertices[i]))};
        }

        engine::clip_vertex poly[engine::k_clip_max_vertices];
        const std::size_t n = engine::clip_polygon_near(src, poly);

        const auto to_vertex = [&](const engine::clip_vertex& cv) {
            const float iw = 1.0f / cv.position.w;
            const engine::vec3 s = vp.to_screen({cv.position.x * iw,
                                                 cv.position.y * iw,
                                                 cv.position.z * iw});
            return engine::vertex{px(s.x), px(s.y), s.z, iw,
                                  cv.uv.x, cv.uv.y, cv.colour, cv.normal, cv.world};
        };

        for (std::size_t k = 2; k < n; ++k)
        {
            staged_triangle t{};
            t.v[0] = to_vertex(poly[0]);
            t.v[1] = to_vertex(poly[k - 1]);
            t.v[2] = to_vertex(poly[k]);
            t.sort_key = (poly[0].position.w + poly[k - 1].position.w + poly[k].position.w);
            out.push_back(t);
        }
    }
}

void draw(engine::framebuffer& fb, engine::depth_buffer* db,
          const std::vector<staged_triangle>& tris, const engine::fill_style& st)
{
    for (const staged_triangle& t : tris)
    {
        engine::fill_triangle(fb, db, t.v[0], t.v[1], t.v[2], st);
    }
}

/// How many pixels inside the viewport are not the background colour.
[[nodiscard]] int covered_pixels(const engine::framebuffer& fb)
{
    int n = 0;
    for (int y = 0; y < fb.height(); ++y)
    {
        const Uint32* const row = fb.row(y);
        for (int x = 0; x < fb.width(); ++x) { if (row[x] != k_bg) { ++n; } }
    }
    return n;
}

/// Everything a capstone frame does, zone by zone.
///
/// `overlay` and `present` are emulations of what the real demo does, and they
/// are labelled as such wherever their numbers are printed: the overlay draws a
/// HUD's worth of lines and boxes, and `present` performs exactly the row-by-row
/// copy into a padded destination that `SDL_LockTexture` requires (Lesson 1.5).
/// The GPU-side blit afterwards is not ours and is not counted.
struct frame_stats
{
    int triangles = 0;
    int covered = 0;
};

frame_stats render_frame(engine::profiler& prof, engine::framebuffer& fb,
                         engine::depth_buffer& db, const capstone_scene& sc,
                         const engine::viewport& vp, float t,
                         engine::fill_style floor_style, engine::fill_style body_style,
                         std::vector<staged_triangle>& floor_tris,
                         std::vector<staged_triangle>& body_tris,
                         std::vector<engine::vec4>& clip_scratch,
                         std::vector<Uint32>& present_dst,
                         bool do_sort)
{
    frame_stats fs;

    engine::mat4 model_floor{};
    engine::mat4 model_body{};
    {
        const engine::scope_timer z{prof, engine::zone::build};
        model_floor = engine::mat4::identity();
        engine::transform tr;
        tr.position = {0.0f, 1.05f, -1.0f};
        tr.rotation = engine::rotation_y(t * 0.7f) * engine::rotation_x(0.42f);
        model_body = engine::parent_from_local(tr);
        g_fsink = model_body.c3.x;
    }

    {
        const engine::scope_timer z{prof, engine::zone::collect};
        floor_tris.clear();
        body_tris.clear();
        collect(floor_tris, sc.floor.view(), model_floor, sc.view, sc.proj, vp, clip_scratch);
        collect(body_tris, sc.torus.view(), model_body, sc.view, sc.proj, vp, clip_scratch);
    }
    fs.triangles = static_cast<int>(floor_tris.size() + body_tris.size());

    if (do_sort)
    {
        const engine::scope_timer z{prof, engine::zone::sort};
        const auto by_depth = [](const staged_triangle& a, const staged_triangle& b)
        { return a.sort_key > b.sort_key; };
        std::sort(floor_tris.begin(), floor_tris.end(), by_depth);
        std::sort(body_tris.begin(), body_tris.end(), by_depth);
    }

    {
        const engine::scope_timer z{prof, engine::zone::fill};
        fb.clear(k_bg);
        db.clear();
        floor_style.albedo = {&sc.floor_tex, floor_style.albedo.samp};
        body_style.albedo = {&sc.body_tex, body_style.albedo.samp};
        draw(fb, &db, floor_tris, floor_style);
        draw(fb, &db, body_tris, body_style);
    }

    {
        // An emulation of the demo's HUD: enough lines and filled boxes to be the
        // same order of magnitude as the real one, so the budget has a realistic
        // fifth bar rather than a zero.
        const engine::scope_timer z{prof, engine::zone::overlay};
        for (int i = 0; i < 24; ++i)
        {
            engine::draw_line(fb, 4, 4 + i * 2, 4 + 110, 4 + i * 2, 0xFF9AA6C8u);
        }
        for (int i = 0; i < 6; ++i)
        {
            engine::fill_triangle(fb, 6, 120 + i * 4, 60, 120 + i * 4, 60, 122 + i * 4,
                                  0xFF2A3350u);
        }
    }

    {
        // What presenting actually costs US: one row-by-row copy into a
        // destination whose pitch may exceed width*4 (Lesson 1.5). Everything
        // after this is the driver's.
        const engine::scope_timer z{prof, engine::zone::present};
        const int pitch = fb.width() + 8;   // a plausible driver padding
        present_dst.resize(static_cast<std::size_t>(pitch * fb.height()));
        for (int y = 0; y < fb.height(); ++y)
        {
            std::copy_n(fb.row(y), fb.width(),
                        present_dst.begin() + static_cast<std::ptrdiff_t>(y * pitch));
        }
        g_sink = present_dst[0];
    }

    fs.covered = covered_pixels(fb);
    return fs;
}

/// Print one row of a frame budget.
void budget_row(const char* label, Uint64 ns, Uint64 frame_ns)
{
    const double us = static_cast<double>(ns) / 1000.0;
    const double share = (frame_ns > 0) ? 100.0 * static_cast<double>(ns) /
                                          static_cast<double>(frame_ns) : 0.0;
    const double of_16 = 100.0 * static_cast<double>(ns) / 16666667.0;

    // A bar, so the shape of a budget is visible in a terminal as well as in the
    // lesson's figure. Twenty-four cells of share.
    char bar[25];
    const int cells = std::clamp(static_cast<int>(share / 100.0 * 24.0 + 0.5), 0, 24);
    for (int i = 0; i < 24; ++i) { bar[i] = (i < cells) ? '#' : '.'; }
    bar[24] = '\0';

    std::printf("     %-9s %9.2f us  %5.1f%%  %5.1f%% of 16.7ms  %s\n",
                label, us, share, of_16, bar);
}

// ===========================================================================
// A. The instrument, measured before it is trusted
// ===========================================================================

void section_a()
{
    std::printf("\nA. THE INSTRUMENT\n");

    const Uint64 freq = SDL_GetPerformanceFrequency();
    const double res_ns = 1.0e9 / static_cast<double>(freq);
    std::printf("     SDL_GetPerformanceFrequency: %llu Hz  ->  resolution %.3f ns\n",
                static_cast<unsigned long long>(freq), res_ns);

    // A1. What one counter read costs. Two reads bracket every measurement, so
    // this is the floor under everything else in this file.
    const double read_ns = best_ns(9, 200000, [] {
        g_sink = static_cast<Uint32>(SDL_GetPerformanceCounter());
    });
    std::printf("     one SDL_GetPerformanceCounter() call: %.2f ns\n", read_ns);

    // A2. What one scope_timer costs — the profiler's own calibration, read back.
    engine::profiler prof;
    std::printf("     one scope_timer (2 reads + an add):   %.2f ns\n", prof.overhead_ns());
    std::printf("     profiler reports resolution:          %.3f ns\n", prof.resolution_ns());

    check(prof.resolution_ns() > 0.0 && prof.resolution_ns() < 1000.0,
          "the counter resolves better than a microsecond");
    check(prof.overhead_ns() >= read_ns * 1.4,
          "a scope_timer costs at least about the two counter reads it contains");

    // THE NUMBER THAT DECIDES WHAT MAY BE INSTRUMENTED, and it is not the
    // overhead — it is the RESOLUTION, which on this machine is three times
    // larger. A zone is measured by subtracting two counter readings, so its
    // quantisation error is one tick regardless of how cheap the reads were.
    const double floor_ns = std::max(res_ns, prof.overhead_ns());
    std::printf("     -> for 1%% accuracy a zone must last at least %.2f us\n",
                floor_ns * 100.0 / 1000.0);
    std::printf("        (note which is bigger: reading the clock costs %.2f ns, but the\n"
                "         clock only TICKS every %.2f ns. The cheap operation is the\n"
                "         one that limits you, and it is not the one you would guess.)\n",
                read_ns, res_ns);

    // A3. THE POINT OF ALL THIS: how big does a batch have to be before the
    // measurement is about the code rather than about the clock?
    //
    // The work below is deliberately tiny — one sRGB encode. Timing one of them
    // is timing the counter; timing a million is timing the encode. The spread
    // across repeated trials is the honest way to see where the line is, and the
    // TICKS columns are why: at N = 1 the whole measurement is zero-or-one ticks,
    // so the answer is not a number about the code at all.
    std::printf("\n     ONE ENCODE, TIMED IN BATCHES OF N (12 trials each)\n");
    std::printf("       %8s  %10s  %10s  %11s  %11s  %10s\n",
                "N", "min ns", "max ns", "min ticks", "max ticks", "spread");
    for (int n : {1, 10, 100, 1000, 10000, 100000})
    {
        double lo = 1.0e30;
        double hi = 0.0;
        for (int trial = 0; trial < 12; ++trial)
        {
            const double ns = bench_ns(n, [&] {
                g_sink = engine::to_encoded({0.31f, 0.52f, 0.77f});
            });
            lo = std::min(lo, ns);
            hi = std::max(hi, ns);
        }
        std::printf("       %8d  %10.2f  %10.2f  %11.1f  %11.1f  %10.2f\n",
                    n, lo, hi, lo * n / res_ns, hi * n / res_ns, hi - lo);
    }
    std::printf("     Read the TICKS columns. At N = 1 the whole batch spans a handful of ticks,\n"
                "     so `min ns` is 0.00 — the clock reporting that real work took no time.\n"
                "     By N = 1000 the batch is thousands of ticks and the answer settles.\n");
}

// ===========================================================================
// B. The observer effect
// ===========================================================================

void section_b()
{
    std::printf("\nB. THE OBSERVER EFFECT\n");

    engine::profiler prof;
    constexpr int k_px = 200000;

    // The body is one fragment's worth of final work: an sRGB encode and a store.
    const auto body = [](int i) {
        const float f = static_cast<float>(i & 255) * (1.0f / 255.0f);
        return engine::to_encoded({f, f * 0.5f, 1.0f - f});
    };

    const double bare = best_ns(7, 1, [&] {
        Uint32 acc = 0;
        for (int i = 0; i < k_px; ++i) { acc ^= body(i); }
        g_sink = acc;
    }) / k_px;

    const double timed = best_ns(7, 1, [&] {
        Uint32 acc = 0;
        for (int i = 0; i < k_px; ++i)
        {
            const engine::scope_timer t{prof, engine::zone::fill};
            acc ^= body(i);
        }
        g_sink = acc;
    }) / k_px;

    std::printf("     bare loop:                     %7.2f ns/iteration\n", bare);
    std::printf("     one scope_timer per iteration: %7.2f ns/iteration\n", timed);
    std::printf("     slowdown:                      %7.2fx   (overhead %.2f ns/iter)\n",
                timed / bare, timed - bare);
    check(timed > bare * 1.2,
          "instrumenting the inner loop measurably changes what it measures");

    std::printf("     And the reported total is a FICTION: the timer cannot see its own\n"
                "     second clock read, so it under-reports by roughly its own cost.\n");
}

// ===========================================================================
// C. The frame budget — with the prediction made first, and wrong
// ===========================================================================

engine::fill_style capstone_style(const engine::lighting& L, engine::vec3 eye,
                                  engine::encode_mode enc = engine::encode_mode::exact)
{
    engine::fill_style st{};
    st.shade = engine::shading::lit;
    st.cull = engine::cull_mode::none;   // the floor is a single-sided quad
    st.lights = &L;
    st.eye = eye;
    st.surface = {.colour = {0.25f, 0.25f, 0.25f}, .shininess = 48.0f};
    st.model = engine::specular_model::blinn;
    st.albedo.samp = {.texel_filter = engine::filter::linear};
    st.encode = enc;
    return st;
}

void budget_at(const capstone_scene& sc, int w, int h, const char* label,
               engine::encode_mode enc, bool quiet = false)
{
    engine::framebuffer fb(w, h);
    engine::depth_buffer db(w, h);
    const engine::viewport vp{0, 0, static_cast<float>(w), static_cast<float>(h), 0, 1};

    engine::fill_style floor_st = capstone_style(sc.lights, sc.eye, enc);
    engine::fill_style body_st = capstone_style(sc.lights, sc.eye, enc);
    body_st.cull = engine::cull_mode::back;   // the torus is closed

    std::vector<staged_triangle> ft, bt;
    std::vector<engine::vec4> clip_scratch;
    std::vector<Uint32> present_dst;

    engine::profiler prof;
    frame_stats fs{};
    for (int frame = 0; frame < 140; ++frame)
    {
        prof.begin_frame();
        fs = render_frame(prof, fb, db, sc, vp, static_cast<float>(frame) * 0.03f,
                          floor_st, body_st, ft, bt, clip_scratch, present_dst, false);
        prof.end_frame();
    }

    if (quiet) { return; }

    const Uint64 total = prof.median_frame_ns();
    std::printf("\n     %s  (%dx%d = %d px, %d triangles, %d covered)\n",
                label, w, h, w * h, fs.triangles, fs.covered);
    for (int i = 0; i < engine::k_zone_count; ++i)
    {
        budget_row(engine::zone_name(static_cast<engine::zone>(i)),
                   prof.median_ns(static_cast<engine::zone>(i)), total);
    }
    budget_row("other", prof.other_ns(), total);
    std::printf("     %-9s %9.2f us  %5.1f%%  %5.1f%% of 16.7ms   -> %.0f fps\n",
                "FRAME", static_cast<double>(total) / 1000.0, 100.0,
                100.0 * static_cast<double>(total) / 16666667.0,
                1.0e9 / static_cast<double>(total));
    std::printf("     fill is %.2f ns/covered px; collect is %.1f ns/triangle\n",
                static_cast<double>(prof.median_ns(engine::zone::fill)) /
                    std::max(1, fs.covered),
                static_cast<double>(prof.median_ns(engine::zone::collect)) /
                    std::max(1, fs.triangles));

    check(!prof.zones_overlapped(), "the zones are disjoint — nothing is double-counted");
}

void section_c()
{
    std::printf("\nC. THE FRAME BUDGET\n");

    const capstone_scene sc;

    std::printf("\n     THE PREDICTION, MADE BEFORE MEASURING:\n"
                "       the floor is 2 triangles, the torus is %zu. So the torus should\n"
                "       be the expensive one by a factor of about a thousand.\n",
                sc.torus.triangle_count());

    // Draw each alone, at demo resolution, and time only the fill.
    constexpr int W = 320, H = 180;
    engine::framebuffer fb(W, H);
    engine::depth_buffer db(W, H);
    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    engine::fill_style st = capstone_style(sc.lights, sc.eye);
    std::vector<staged_triangle> ft, bt;
    std::vector<engine::vec4> scratch;

    engine::transform tr;
    tr.position = {0.0f, 1.05f, -1.0f};
    tr.rotation = engine::rotation_y(0.6f) * engine::rotation_x(0.42f);

    collect(ft, sc.floor.view(), engine::mat4::identity(), sc.view, sc.proj, vp, scratch);
    collect(bt, sc.torus.view(), engine::parent_from_local(tr), sc.view, sc.proj, vp, scratch);

    engine::fill_style floor_st = st;
    floor_st.albedo = {&sc.floor_tex, st.albedo.samp};
    engine::fill_style body_st = st;
    body_st.cull = engine::cull_mode::back;
    body_st.albedo = {&sc.body_tex, st.albedo.samp};

    fb.clear(k_bg); db.clear();
    draw(fb, &db, ft, floor_st);
    const int floor_px = covered_pixels(fb);

    fb.clear(k_bg); db.clear();
    draw(fb, &db, bt, body_st);
    const int body_px = covered_pixels(fb);

    const double floor_ns = best_ns(7, 3, [&] {
        fb.clear(k_bg); db.clear(); draw(fb, &db, ft, floor_st);
    });
    const double body_ns = best_ns(7, 3, [&] {
        fb.clear(k_bg); db.clear(); draw(fb, &db, bt, body_st);
    });

    std::printf("\n     THE MEASUREMENT:\n");
    std::printf("       %-8s %8s %9s %11s %11s %9s\n",
                "", "tris", "px", "fill us", "ns/tri", "ns/px");
    std::printf("       %-8s %8zu %9d %11.2f %11.1f %9.2f\n",
                "floor", ft.size(), floor_px, floor_ns / 1000.0,
                floor_ns / static_cast<double>(ft.size()),
                floor_ns / std::max(1, floor_px));
    std::printf("       %-8s %8zu %9d %11.2f %11.1f %9.2f\n",
                "torus", bt.size(), body_px, body_ns / 1000.0,
                body_ns / static_cast<double>(bt.size()),
                body_ns / std::max(1, body_px));
    std::printf("       %-8s %7.0fx %8.2fx %10.2fx %10.4fx %8.2fx\n",
                "torus/floor",
                static_cast<double>(bt.size()) / static_cast<double>(ft.size()),
                static_cast<double>(body_px) / std::max(1, floor_px),
                body_ns / floor_ns,
                (body_ns / static_cast<double>(bt.size())) /
                    (floor_ns / static_cast<double>(ft.size())),
                (body_ns / std::max(1, body_px)) / (floor_ns / std::max(1, floor_px)));

    std::printf("\n     The prediction was wrong by two orders of magnitude, and the reason\n"
                "     is in the last column: ns/PX barely differs between the two, because\n"
                "     the fill is paid per PIXEL. Triangle count buys you the vertex stage\n"
                "     and nothing else.\n");

    check(body_ns / floor_ns < 100.0,
          "the 1000x-more-triangles mesh is NOT 1000x more expensive to fill");

    // The full budget, twice, because it is a different answer at each size.
    budget_at(sc, 320, 180, "AT THE DEMO'S RESOLUTION", engine::encode_mode::exact);
    budget_at(sc, 1280, 720, "AT 720p — SAME GEOMETRY, 16x THE PIXELS",
              engine::encode_mode::exact);
}

// ===========================================================================
// D. Pixels per triangle is the axis
// ===========================================================================

void section_d()
{
    std::printf("\nD. PIXELS PER TRIANGLE\n");

    const capstone_scene base;
    constexpr int W = 640, H = 360;
    engine::framebuffer fb(W, H);
    engine::depth_buffer db(W, H);
    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    engine::fill_style st = capstone_style(base.lights, base.eye);
    st.cull = engine::cull_mode::back;
    st.albedo = {&base.body_tex, st.albedo.samp};

    engine::transform tr;
    tr.position = {0.0f, 1.05f, -1.0f};
    tr.rotation = engine::rotation_y(0.6f) * engine::rotation_x(0.42f);
    const engine::mat4 model = engine::parent_from_local(tr);

    std::printf("\n     THE SAME OBJECT, THE SAME SIZE ON SCREEN, MORE TRIANGLES\n");
    std::printf("       %6s  %8s  %8s  %9s  %9s  %9s  %9s\n",
                "major", "tris", "drawn", "px", "px/tri", "collect us", "fill us");

    for (int seg : {6, 12, 24, 48, 96, 192})
    {
        engine::mesh_data m = engine::make_torus(seg, seg / 2, 1.15f, 0.42f);
        engine::flip_uv_v(m);

        std::vector<staged_triangle> tris;
        std::vector<engine::vec4> scratch;
        collect(tris, m.view(), model, base.view, base.proj, vp, scratch);

        fb.clear(k_bg); db.clear();
        draw(fb, &db, tris, st);
        const int cov = covered_pixels(fb);

        const double collect_ns = best_ns(5, 3, [&] {
            std::vector<staged_triangle> t2;
            std::vector<engine::vec4> s2;
            collect(t2, m.view(), model, base.view, base.proj, vp, s2);
            g_sink = static_cast<Uint32>(t2.size());
        });
        const double fill_ns = best_ns(5, 3, [&] {
            fb.clear(k_bg); db.clear(); draw(fb, &db, tris, st);
        });

        std::printf("       %6d  %8zu  %8zu  %9d  %9.1f  %9.2f  %9.2f\n",
                    seg, m.triangle_count(), tris.size(), cov,
                    static_cast<double>(cov) / static_cast<double>(tris.size()),
                    collect_ns / 1000.0, fill_ns / 1000.0);
    }

    std::printf("\n     THE SAME GEOMETRY, MORE PIXELS\n");
    std::printf("       %11s  %9s  %9s  %11s  %9s\n",
                "resolution", "px", "covered", "collect us", "fill us");

    engine::mesh_data m = engine::make_torus(48, 24, 1.15f, 0.42f);
    engine::flip_uv_v(m);
    for (auto [w, h] : std::array<std::pair<int, int>, 5>{
             {{320, 180}, {640, 360}, {960, 540}, {1280, 720}, {1920, 1080}}})
    {
        engine::framebuffer f2(w, h);
        engine::depth_buffer d2(w, h);
        const engine::viewport v2{0, 0, static_cast<float>(w), static_cast<float>(h), 0, 1};

        std::vector<staged_triangle> tris;
        std::vector<engine::vec4> scratch;
        collect(tris, m.view(), model, base.view, base.proj, v2, scratch);

        f2.clear(k_bg); d2.clear();
        draw(f2, &d2, tris, st);
        const int cov = covered_pixels(f2);

        const double collect_ns = best_ns(5, 3, [&] {
            std::vector<staged_triangle> t2;
            std::vector<engine::vec4> s2;
            collect(t2, m.view(), model, base.view, base.proj, v2, s2);
            g_sink = static_cast<Uint32>(t2.size());
        });
        const double fill_ns = best_ns(5, 3, [&] {
            f2.clear(k_bg); d2.clear(); draw(f2, &d2, tris, st);
        });

        std::printf("       %5dx%-5d  %9d  %9d  %11.2f  %9.2f\n",
                    w, h, w * h, cov, collect_ns / 1000.0, fill_ns / 1000.0);
    }

    std::printf("\n     Two different slopes. `collect` tracks TRIANGLES and is flat in\n"
                "     resolution; `fill` is flat in triangle count and tracks PIXELS.\n"
                "     Which one you are allowed to ignore depends on where you are on\n"
                "     that axis, and nowhere else.\n");
}

// ===========================================================================
// E. Anatomy of the fill
// ===========================================================================

void section_e()
{
    std::printf("\nE. ANATOMY OF THE FILL LOOP\n");

    const capstone_scene sc;
    constexpr int W = 960, H = 540;
    engine::framebuffer fb(W, H);
    engine::depth_buffer db(W, H);
    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    // ONE piece of geometry for the whole ladder: the floor, which covers a large
    // and constant number of pixels and runs steeply away in depth so that
    // perspective correction is doing real work. Every row below rasterizes
    // exactly these pixels; only what happens inside changes.
    std::vector<staged_triangle> tris;
    std::vector<engine::vec4> scratch;
    collect(tris, sc.floor.view(), engine::mat4::identity(), sc.view, sc.proj, vp, scratch);

    engine::fill_style probe{};
    fb.clear(k_bg); db.clear();
    draw(fb, &db, tris, probe);
    const int cov = covered_pixels(fb);
    std::printf("     one geometry throughout: %zu triangles covering %d px "
                "(%.1f%% of %dx%d)\n", tris.size(), cov,
                100.0 * cov / (W * H), W, H);

    struct rung
    {
        const char* label;
        engine::fill_style style;
        bool depth;
    };

    const engine::sampler near_s{.texel_filter = engine::filter::nearest};
    const engine::sampler lin_s{.texel_filter = engine::filter::linear};

    engine::fill_style s_flat{};
    s_flat.space = engine::blend_space::encoded;
    s_flat.interp = engine::interpolation::affine;

    engine::fill_style s_persp = s_flat;
    s_persp.interp = engine::interpolation::perspective;

    engine::fill_style s_enc = s_persp;
    s_enc.space = engine::blend_space::linear;

    engine::fill_style s_fastenc = s_enc;
    s_fastenc.encode = engine::encode_mode::fast;

    engine::fill_style s_checker = s_persp;
    s_checker.shade = engine::shading::uv_checker;

    engine::fill_style s_near = s_persp;
    s_near.shade = engine::shading::textured;
    s_near.albedo = {&sc.floor_tex, near_s};

    engine::fill_style s_lin = s_near;
    s_lin.albedo = {&sc.floor_tex, lin_s};

    engine::fill_style s_lin_fast = s_lin;
    s_lin_fast.encode = engine::encode_mode::fast;

    engine::fill_style s_lit = s_persp;
    s_lit.space = engine::blend_space::linear;
    s_lit.shade = engine::shading::lit;
    s_lit.lights = &sc.lights;
    s_lit.eye = sc.eye;
    s_lit.surface = {.colour = {0.25f, 0.25f, 0.25f}, .shininess = 48.0f};

    engine::fill_style s_lit_tex = s_lit;
    s_lit_tex.albedo = {&sc.floor_tex, lin_s};

    engine::fill_style s_lit_tex_fast = s_lit_tex;
    s_lit_tex_fast.encode = engine::encode_mode::fast;

    const rung rungs[] = {
        {"colour, affine, no encode, no depth",  s_flat,        false},
        {"+ perspective divide",                 s_persp,       false},
        {"+ depth test & write",                 s_persp,       true },
        {"+ sRGB encode (exact)",                s_enc,         true },
        {"    ... encode fast instead",          s_fastenc,     true },
        {"uv interp + procedural checker",       s_checker,     true },
        {"textured, nearest  (+ encode)",        s_near,        true },
        {"textured, bilinear (+ encode)",        s_lin,         true },
        {"    ... encode fast instead",          s_lin_fast,    true },
        {"lit per pixel, vertex albedo",         s_lit,         true },
        {"lit per pixel, textured albedo",       s_lit_tex,     true },
        {"    ... encode fast instead",          s_lit_tex_fast,true },
    };

    // Two columns of difference, and they answer different questions. `delta` is
    // against the rung above — what this one line of fragment work costs. `alt`
    // rows (indented labels) are not rungs at all: they swap one thing in the rung
    // above rather than adding to it, so they are compared against IT, not against
    // the ladder.
    std::printf("\n       %-38s %9s %9s %9s\n", "fragment work", "us", "ns/px", "delta");
    double prev = 0.0;
    for (const rung& r : rungs)
    {
        const double ns = best_ns(7, 3, [&] {
            fb.clear(k_bg);
            db.clear();
            draw(fb, r.depth ? &db : nullptr, tris, r.style);
        });
        const double per_px = ns / cov;
        const bool is_alt = (r.label[0] == ' ');

        if (is_alt)
        {
            std::printf("       %-38s %9.2f %9.3f %+9.3f  <- swaps, does not add\n",
                        r.label, ns / 1000.0, per_px, per_px - prev);
        }
        else if (prev == 0.0)
        {
            std::printf("       %-38s %9.2f %9.3f %9s\n", r.label, ns / 1000.0, per_px, "-");
            prev = per_px;
        }
        else
        {
            std::printf("       %-38s %9.2f %9.3f %+9.3f\n", r.label, ns / 1000.0,
                        per_px, per_px - prev);
            prev = per_px;
        }
    }
}

// ===========================================================================
// F. The encode
// ===========================================================================

/// Candidate 3: a table indexed by the OUTPUT.
///
/// "The input is continuous, so it cannot be tabulated" is true, and it is the
/// wrong observation. There are only 256 possible ANSWERS, so there are only 255
/// places where the answer changes, and those tabulate exactly. The lookup then
/// becomes "how many thresholds is this value above", which is a binary search.
///
/// Built once, `const`, by the same immediately-invoked-lambda trick as the decode
/// table in colour.cpp.
const std::array<float, 255> k_thresholds = [] {
    std::array<float, 255> t{};
    for (int k = 1; k <= 255; ++k)
    {
        // The linear value at which the encode rounds up to k: solve
        // linear_to_srgb(x)*255 + 0.5 == k, i.e. x = srgb_to_linear((k-0.5)/255).
        t[static_cast<std::size_t>(k - 1)] =
            engine::srgb_to_linear((static_cast<float>(k) - 0.5f) / 255.0f);
    }
    return t;
}();

[[nodiscard]] Uint8 encode_threshold(float linear)
{
    if (!(linear > 0.0f)) { return 0; }
    const float x = std::min(linear, 1.0f);
    const auto it = std::upper_bound(k_thresholds.begin(), k_thresholds.end(), x);
    return static_cast<Uint8>(it - k_thresholds.begin());
}

/// Candidate 4: the table everybody tries first — uniform in the INPUT.
const std::array<float, 4096> k_uniform = [] {
    std::array<float, 4096> t{};
    for (int i = 0; i < 4096; ++i)
    {
        t[static_cast<std::size_t>(i)] =
            engine::linear_to_srgb((static_cast<float>(i) + 0.5f) / 4096.0f);
    }
    return t;
}();

[[nodiscard]] Uint8 encode_uniform(float linear)
{
    if (!(linear > 0.0f)) { return 0; }
    const int i = std::min(static_cast<int>(std::min(linear, 1.0f) * 4096.0f), 4095);
    return static_cast<Uint8>(k_uniform[static_cast<std::size_t>(i)] * 255.0f + 0.5f);
}

void section_f()
{
    std::printf("\nF. THE ENCODE — FOUR CANDIDATES, TIMED AND CHECKED\n");

    // A million inputs spread the way real fragment values are: mostly dark,
    // because a lit surface spends most of its area away from the light.
    std::vector<float> inputs;
    inputs.reserve(1 << 20);
    std::mt19937 rng(20260812u);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    for (int i = 0; i < (1 << 20); ++i)
    {
        const float y = u01(rng);
        inputs.push_back(engine::srgb_to_linear(y));   // uniform in ENCODED space
    }

    struct candidate
    {
        const char* name;
        Uint8 (*fn)(float);        ///< the byte, as a fill would use it
        float (*raw)(float);       ///< the same answer BEFORE rounding, or nullptr
    };

    // The un-rounded forms, so the accuracy column can measure the approximation
    // rather than the rounding. Without these, every candidate whose error is
    // under half a code reports "worst code error = 1" and the table cannot tell
    // an error of 0.01 codes from an error of 0.49 — which is the whole question.
    const auto raw_exact = [](float x) { return engine::linear_to_srgb(std::clamp(x, 0.0f, 1.0f)); };
    const auto raw_fast = [](float x) { return engine::linear_to_srgb_fast(std::clamp(x, 0.0f, 1.0f)); };
    const auto raw_uniform = [](float x) {
        const int i = std::min(static_cast<int>(std::clamp(x, 0.0f, 1.0f) * 4096.0f), 4095);
        return k_uniform[static_cast<std::size_t>(i)];
    };

    const candidate cands[] = {
        {"exact (std::pow)",          &engine::linear_to_srgb_u8,      raw_exact},
        {"fitted sqrt chain",         &engine::linear_to_srgb_u8_fast, raw_fast},
        {"threshold table + bsearch", &encode_threshold,               nullptr},
        {"uniform input table, 4096", &encode_uniform,                 raw_uniform},
    };

    std::printf("\n       %-28s %8s %8s %11s %8s %10s %9s\n",
                "candidate", "ns/call", "speedup", "err (codes)", "worst", "% differ",
                "roundtrip");

    double exact_ns = 0.0;
    for (const candidate& c : cands)
    {
        const double ns = best_ns(7, 1, [&] {
            Uint32 acc = 0;
            for (float f : inputs) { acc += c.fn(f); }
            g_sink = acc;
        }) / static_cast<double>(inputs.size());
        if (exact_ns == 0.0) { exact_ns = ns; }

        // Error, over a dense sweep rather than over the random sample, so the
        // worst case is actually found rather than sampled near.
        int worst_code = 0;
        long differing = 0;
        long n = 0;
        double worst_raw = 0.0;
        for (int i = 0; i <= 2000000; ++i)
        {
            // Sweep in ENCODED space, which is where the codes are evenly spaced.
            const float y = static_cast<float>(i) / 2000000.0f;
            const float x = engine::srgb_to_linear(y);
            const int got = c.fn(x);
            const int want = engine::linear_to_srgb_u8(x);
            worst_code = std::max(worst_code, std::abs(got - want));
            if (got != want) { ++differing; }
            ++n;
            if (c.raw != nullptr)
            {
                worst_raw = std::max(worst_raw,
                                     std::fabs(static_cast<double>(c.raw(x) - raw_exact(x))) * 255.0);
            }
        }

        // THE DISQUALIFIER. Lesson 3.9 established that a texture drawn 1:1 comes
        // back bit-identical, and that rests on decode-then-encode being the
        // identity on all 256 stored values. A candidate that breaks it does not
        // get to compete on speed.
        int rt_fail = 0;
        for (int i = 0; i < 256; ++i)
        {
            const float lin = engine::srgb_to_linear_u8(static_cast<Uint8>(i));
            if (c.fn(lin) != static_cast<Uint8>(i)) { ++rt_fail; }
        }

        char err[16];
        if (c.raw != nullptr) { std::snprintf(err, sizeof err, "%.4f", worst_raw); }
        else { std::snprintf(err, sizeof err, "%s", "exact"); }

        std::printf("       %-28s %8.3f %7.2fx %11s %8d %9.2f%% %6d/256\n",
                    c.name, ns, exact_ns / ns, err, worst_code,
                    100.0 * static_cast<double>(differing) / static_cast<double>(n),
                    rt_fail);
    }
    std::printf("     `err (codes)` is the error BEFORE rounding, and it is the column that\n"
                "     separates the candidates: `worst` is already quantised, so everything\n"
                "     accurate to better than half a code reports 1 and looks identical.\n");

    // The two endpoint checks the fit was constrained to satisfy.
    check(engine::linear_to_srgb_u8_fast(0.0f) == 0, "the fast encode is exact at black");
    check(engine::linear_to_srgb_u8_fast(1.0f) == 255, "the fast encode is exact at white");

    // And the property that decides whether it may ship at all.
    int worst = 0;
    for (int i = 0; i <= 1000000; ++i)
    {
        const float x = static_cast<float>(i) / 1000000.0f;
        worst = std::max(worst, std::abs(static_cast<int>(engine::linear_to_srgb_u8_fast(x)) -
                                         static_cast<int>(engine::linear_to_srgb_u8(x))));
    }
    std::printf("     worst disagreement over a million inputs in [0,1]: %d code(s)\n", worst);
    check(worst <= 1, "the fast encode is never more than one 8-bit code out");

    // The sRGB round trip still has to survive, because 3.9's 1:1 blit claim
    // rests on it and this lesson must not quietly break a previous one.
    int rt = 0;
    for (int i = 0; i < 256; ++i)
    {
        const float lin = engine::srgb_to_linear_u8(static_cast<Uint8>(i));
        if (engine::linear_to_srgb_u8_fast(lin) != static_cast<Uint8>(i)) { ++rt; }
    }
    std::printf("     sRGB u8 round trip under the FAST encode: %d of 256 values change\n", rt);
    check(rt == 0, "a 1:1 textured blit is still bit-identical with the fast encode");

    // ---- F2. THE HYPOTHESIS THAT DID NOT SURVIVE ---------------------------
    //
    // The table above says the uniform table is the FASTEST candidate, and it is
    // also the only one that occupies 16 KiB of cache. The obvious objection — and
    // the one this section was written to demonstrate — is that a fill loop is
    // already dragging a colour buffer and a depth buffer past the same cache, so
    // the table's residency is not free in situ the way it is in a benchmark.
    //
    // IT IS FREE. The measurement is below and it says 1.00x. This machine's L2 is
    // large enough that 16 KiB alongside four megabytes of streaming costs nothing
    // measurable, and the argument is simply wrong here. It is kept, with its
    // result, because a hypothesis that got tested and failed is worth more to a
    // reader than one that was quietly dropped — and because the same argument may
    // well hold on a machine with a smaller L2, which is exactly why you measure on
    // the machine you ship to rather than reasoning from a cache diagram.
    //
    // The real reason the fitted polynomial ships is in the accuracy column above,
    // not here. See §F3.
    std::printf("\n     THE SAME FOUR, WITH A FRAMEBUFFER-SIZED STREAM RUNNING ALONGSIDE\n");
    constexpr int k_stream_px = 960 * 540;
    std::vector<Uint32> colour_stream(k_stream_px);
    std::vector<float> depth_stream(k_stream_px);

    std::printf("       %-28s %9s %9s %9s\n",
                "candidate", "alone ns", "loaded ns", "penalty");
    for (const candidate& c : cands)
    {
        const double alone = best_ns(7, 1, [&] {
            Uint32 acc = 0;
            for (int i = 0; i < k_stream_px; ++i)
            {
                acc += c.fn(inputs[static_cast<std::size_t>(i) & (inputs.size() - 1)]);
            }
            g_sink = acc;
        }) / k_stream_px;

        const double loaded = best_ns(7, 1, [&] {
            for (int i = 0; i < k_stream_px; ++i)
            {
                const std::size_t j = static_cast<std::size_t>(i);
                const Uint8 e = c.fn(inputs[j & (inputs.size() - 1)]);
                depth_stream[j] = static_cast<float>(e);
                colour_stream[j] = engine::pack_argb(e, e, e);
            }
            g_sink = colour_stream[0];
        }) / k_stream_px;

        std::printf("       %-28s %9.3f %9.3f %8.2fx\n",
                    c.name, alone, loaded, loaded / alone);
    }
    std::printf("     No penalty, for any of them, including the 16 KiB table. The\n"
                "     hypothesis this test was written to confirm is FALSE on this machine,\n"
                "     and it is reported that way. §G shows why: a few MiB is free here.\n");

    // ---- F3. WHY THE POLYNOMIAL SHIPS AND THE FASTER TABLE DOES NOT ---------
    //
    // Both are within one code. Both survive the round trip. The table is nearly
    // twice as fast and its cache cost is zero. On the numbers so far it wins, and
    // the decision has to rest on something the numbers so far do not show.
    //
    // It rests on WHAT KIND of error each one makes. A table's error is a STEP
    // FUNCTION of the input — constant across a whole cell, then jumping — so on a
    // smooth gradient the wrong pixels arrive in contiguous runs, which is what a
    // visible band is. A polynomial's error is a smooth function that crosses zero
    // repeatedly, so its wrong pixels are isolated and land where the exact answer
    // was already on a rounding knife-edge.
    //
    // Measured as the longest run of consecutive wrong samples along a ramp.
    std::printf("\n     HOW THE ERROR IS DISTRIBUTED ALONG A SMOOTH RAMP (65536 steps)\n");
    std::printf("       %-28s %12s %12s %12s\n",
                "candidate", "wrong", "longest run", "runs");
    for (const candidate& c : cands)
    {
        int wrong = 0, longest = 0, run = 0, runs = 0;
        for (int i = 0; i < 65536; ++i)
        {
            const float x = static_cast<float>(i) / 65535.0f;
            const bool bad = c.fn(x) != engine::linear_to_srgb_u8(x);
            if (bad)
            {
                ++wrong;
                if (run == 0) { ++runs; }
                ++run;
                longest = std::max(longest, run);
            }
            else { run = 0; }
        }
        std::printf("       %-28s %12d %12d %12d\n", c.name, wrong, longest, runs);
    }
    std::printf("     A real but modest difference in SHAPE: the table's wrong samples arrive\n"
                "     in runs twice as long, because its error is constant across a cell while\n"
                "     the polynomial's crosses zero repeatedly. Not, on its own, enough to\n"
                "     decide anything.\n");

    // ---- F4. THE ARGUMENT THAT DOES DECIDE IT ------------------------------
    //
    // 0.0115 codes against 0.4022 codes is a factor of 35, and at an 8-BIT target
    // it is invisible: both are under half a code, so both round correctly almost
    // everywhere and the difference only shows near ties. That is exactly why the
    // 8-bit comparison cannot settle the question — the output format is hiding
    // the difference.
    //
    // Make the target deeper and the hidden difference becomes the whole answer.
    // Module 6's HDR pipeline renders into a float or half-float target and encodes
    // once at the end; a post-process stack encodes and decodes several times over.
    // The polynomial's error is a property of the CURVE and shrinks with nothing;
    // the table's is a property of its CELL WIDTH and shrinks only if you make the
    // table bigger.
    std::printf("\n     THE SAME TWO ERRORS, AGAINST A DEEPER TARGET\n");
    std::printf("       %-28s %14s %14s\n", "candidate", "8-bit codes", "16-bit codes");
    for (const candidate& c : cands)
    {
        if (c.raw == nullptr) { continue; }
        double worst = 0.0;
        for (int i = 0; i <= 500000; ++i)
        {
            const float y = static_cast<float>(i) / 500000.0f;
            const float x = engine::srgb_to_linear(y);
            worst = std::max(worst, std::fabs(static_cast<double>(c.raw(x) - raw_exact(x))));
        }
        std::printf("       %-28s %14.4f %14.1f\n", c.name, worst * 255.0, worst * 65535.0);
    }
    std::printf("     THAT is the reason the fitted polynomial ships and the faster table does\n"
                "     not: it is accurate enough to still be usable when the pipeline stops\n"
                "     being 8-bit, which it does in Module 6. It is not the reason this\n"
                "     section was originally written to give, and the original reason (cache)\n"
                "     was measured above and found to be false.\n");
}

// ===========================================================================
// G. Cache, first contact
// ===========================================================================

void section_g()
{
    std::printf("\nG. CACHE — A TEXTURE SIZE SWEEP AT CONSTANT SAMPLE COUNT\n");

    constexpr int k_samples = 1 << 21;

    // The same coordinates for every image size, so the ACCESS PATTERN is held
    // fixed and the only thing changing is how many bytes it lands in. Random,
    // because a sequential walk is prefetched perfectly and would measure the
    // prefetcher rather than the cache.
    std::vector<float> us(k_samples), vs(k_samples);
    std::mt19937 rng(4242u);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    for (int i = 0; i < k_samples; ++i) { us[static_cast<std::size_t>(i)] = u01(rng);
                                          vs[static_cast<std::size_t>(i)] = u01(rng); }

    const engine::sampler near_s{.texel_filter = engine::filter::nearest};
    const engine::sampler lin_s{.texel_filter = engine::filter::linear};

    std::printf("\n       %7s %10s %12s %12s %10s\n",
                "size", "KiB", "nearest ns", "bilinear ns", "vs 32x32");
    double base_near = 0.0;
    for (int n : {32, 64, 128, 256, 512, 1024, 2048})
    {
        const engine::texture img = engine::make_checker(n, 8, 0xFFE8E2D6u, 0xFF3A4058u);
        const double kib = static_cast<double>(n) * n * 4.0 / 1024.0;

        const double ns_near = best_ns(5, 1, [&] {
            float acc = 0.0f;
            for (int i = 0; i < k_samples; ++i)
            {
                acc += engine::sample_nearest(img, near_s, us[static_cast<std::size_t>(i)],
                                              vs[static_cast<std::size_t>(i)]).r;
            }
            g_fsink = acc;
        }) / k_samples;

        const double ns_lin = best_ns(5, 1, [&] {
            float acc = 0.0f;
            for (int i = 0; i < k_samples; ++i)
            {
                acc += engine::sample_bilinear(img, lin_s, us[static_cast<std::size_t>(i)],
                                               vs[static_cast<std::size_t>(i)]).r;
            }
            g_fsink = acc;
        }) / k_samples;

        if (base_near == 0.0) { base_near = ns_near; }
        std::printf("       %4dx%-4d %10.0f %12.2f %12.2f %9.2fx\n",
                    n, n, kib, ns_near, ns_lin, ns_near / base_near);
    }

    std::printf("\n     A 64x64 image is 16 KiB and lives in L1. A 2048x2048 one is 16 MiB\n"
                "     and lives in main memory. The SAME instruction sequence runs in both\n"
                "     rows; what changes is how far the data had to come. Note WHERE the\n"
                "     cliff is on this machine, and that it is not where the folklore puts\n"
                "     it: a large L2 keeps everything up to a few MiB nearly free, so\n"
                "     'the texture must fit in L1' is advice for a different computer.\n");

    // ---- G2. THE SAME FETCH, INSIDE A LOOP THAT IS DOING SOMETHING ELSE -----
    //
    // §E measured a nearest fetch inside the real fill at roughly four times what
    // the table above reports for the same call. That gap is not an error in
    // either measurement — it is the whole reason a microbenchmark cannot be
    // trusted on its own, and it is worth pinning down rather than hand-waving.
    //
    // Two things are different inside the fill: the sample sits in a dependency
    // chain (its uv comes from the perspective divide, its result feeds the
    // encode) so it cannot overlap with its neighbours, and the loop is dragging a
    // colour buffer and a depth buffer past the cache the texture wants to sit in.
    // Reproduce the second one here and see how much of the gap it accounts for.
    std::printf("\n     A 64x64 FETCH, ALONE AND WITH THE BUFFERS A FILL WOULD BE MOVING\n");
    const engine::texture img = engine::make_checker(64, 8, 0xFFE8E2D6u, 0xFF3A4058u);
    constexpr int k_px = 960 * 540;
    std::vector<Uint32> colour_stream(k_px);
    std::vector<float> depth_stream(k_px);

    const double alone = best_ns(5, 1, [&] {
        float acc = 0.0f;
        for (int i = 0; i < k_px; ++i)
        {
            acc += engine::sample_nearest(img, near_s, us[static_cast<std::size_t>(i)],
                                          vs[static_cast<std::size_t>(i)]).r;
        }
        g_fsink = acc;
    }) / k_px;

    // The fragment's real work: fetch, encode, store a colour, store a depth.
    const double full = best_ns(5, 1, [&] {
        for (int i = 0; i < k_px; ++i)
        {
            const std::size_t j = static_cast<std::size_t>(i);
            const engine::linear_rgb c = engine::sample_nearest(img, near_s, us[j], vs[j]);
            depth_stream[j] = c.g;
            colour_stream[j] = engine::to_encoded(c);
        }
        g_sink = colour_stream[0];
    }) / k_px;

    // THE CONTROL, and the section is worthless without it. Identical loop,
    // identical stores, identical encode — the fetch replaced by a value that
    // varies the same way but costs nothing. Subtracting this from the line above
    // isolates the fetch; subtracting `alone` from it would have attributed the
    // encode and both stores to the fetch as well, which is the mistake this
    // control exists to make impossible.
    const double without = best_ns(5, 1, [&] {
        for (int i = 0; i < k_px; ++i)
        {
            const std::size_t j = static_cast<std::size_t>(i);
            const engine::linear_rgb c{us[j], vs[j], 0.5f};
            depth_stream[j] = c.g;
            colour_stream[j] = engine::to_encoded(c);
        }
        g_sink = colour_stream[0];
    }) / k_px;

    std::printf("       fetch alone, tight loop:        %6.2f ns\n", alone);
    std::printf("       fetch + encode + 2 stores:      %6.2f ns\n", full);
    std::printf("       CONTROL: same, minus the fetch: %6.2f ns\n", without);
    std::printf("       -> the fetch IN SITU costs %.2f ns, against %.2f alone (%.2fx)\n",
                full - without, alone, (full - without) / alone);
    std::printf("     The same instruction sequence, %.1fx more expensive, because in situ it\n"
                "     sits in a dependency chain instead of overlapping with its neighbours.\n"
                "     A function's cost is not a property of the function.\n",
                (full - without) / alone);
    check(full > without, "the control is cheaper than the thing it is a control for");
}

// ===========================================================================
// H. Before and after — with the prediction made first
// ===========================================================================

void collect_budget(const capstone_scene& sc, int w, int h, engine::encode_mode enc,
                    Uint64& frame_out, Uint64& fill_out)
{
    engine::framebuffer fb(w, h);
    engine::depth_buffer db(w, h);
    const engine::viewport vp{0, 0, static_cast<float>(w), static_cast<float>(h), 0, 1};

    engine::fill_style floor_st = capstone_style(sc.lights, sc.eye, enc);
    engine::fill_style body_st = capstone_style(sc.lights, sc.eye, enc);
    body_st.cull = engine::cull_mode::back;

    std::vector<staged_triangle> ft, bt;
    std::vector<engine::vec4> scratch;
    std::vector<Uint32> present_dst;

    engine::profiler prof;
    for (int frame = 0; frame < 140; ++frame)
    {
        prof.begin_frame();
        render_frame(prof, fb, db, sc, vp, static_cast<float>(frame) * 0.03f,
                     floor_st, body_st, ft, bt, scratch, present_dst, false);
        prof.end_frame();
    }
    frame_out = prof.median_frame_ns();
    fill_out = prof.median_ns(engine::zone::fill);
}

void section_h()
{
    std::printf("\nH. BEFORE AND AFTER\n");

    const capstone_scene sc;

    for (auto [w, h] : std::array<std::pair<int, int>, 2>{{{320, 180}, {1280, 720}}})
    {
        Uint64 f_exact = 0, fill_exact = 0, f_fast = 0, fill_fast = 0;
        collect_budget(sc, w, h, engine::encode_mode::exact, f_exact, fill_exact);
        collect_budget(sc, w, h, engine::encode_mode::fast, f_fast, fill_fast);

        const double fill_share = static_cast<double>(fill_exact) /
                                  static_cast<double>(f_exact);
        std::printf("\n     %dx%d\n", w, h);
        std::printf("       fill  %8.2f -> %8.2f us   (%.2fx)\n",
                    static_cast<double>(fill_exact) / 1000.0,
                    static_cast<double>(fill_fast) / 1000.0,
                    static_cast<double>(fill_exact) / static_cast<double>(fill_fast));
        std::printf("       FRAME %8.2f -> %8.2f us   (%.2fx)   fill was %.1f%% of it\n",
                    static_cast<double>(f_exact) / 1000.0,
                    static_cast<double>(f_fast) / 1000.0,
                    static_cast<double>(f_exact) / static_cast<double>(f_fast),
                    100.0 * fill_share);

        // AMDAHL AS AN ARITHMETIC CHECK. If the fill is a fraction p of the frame
        // and it got s times faster, the whole frame can get at most
        // 1 / (1 - p + p/s) times faster. Comparing that ceiling against what we
        // actually measured is how you tell a real speedup from a mismeasured one.
        const double s = static_cast<double>(fill_exact) / static_cast<double>(fill_fast);
        const double ceiling = 1.0 / (1.0 - fill_share + fill_share / s);
        const double actual = static_cast<double>(f_exact) / static_cast<double>(f_fast);
        std::printf("       Amdahl ceiling from those two numbers: %.3fx; measured %.3fx\n",
                    ceiling, actual);
        check(actual <= ceiling * 1.12,
              "the whole-frame speedup does not exceed what Amdahl's law allows");
    }
}

// ===========================================================================
// I. What the optimisation cost us, in pixels
// ===========================================================================

void section_i()
{
    std::printf("\nI. WHAT IT COST, IN PIXELS\n");

    const capstone_scene sc;
    constexpr int W = 1280, H = 720;
    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    engine::framebuffer a(W, H), b(W, H);
    engine::depth_buffer da(W, H), db2(W, H);

    std::vector<staged_triangle> ft, bt;
    std::vector<engine::vec4> scratch;
    std::vector<Uint32> present_dst;
    engine::profiler prof;

    engine::fill_style fs_ex = capstone_style(sc.lights, sc.eye, engine::encode_mode::exact);
    engine::fill_style bs_ex = fs_ex; bs_ex.cull = engine::cull_mode::back;
    engine::fill_style fs_fa = capstone_style(sc.lights, sc.eye, engine::encode_mode::fast);
    engine::fill_style bs_fa = fs_fa; bs_fa.cull = engine::cull_mode::back;

    prof.begin_frame();
    render_frame(prof, a, da, sc, vp, 1.2f, fs_ex, bs_ex, ft, bt, scratch, present_dst, false);
    prof.end_frame();
    prof.begin_frame();
    render_frame(prof, b, db2, sc, vp, 1.2f, fs_fa, bs_fa, ft, bt, scratch, present_dst, false);
    prof.end_frame();

    int differ = 0;
    int worst = 0;
    int shaded = 0;
    for (int y = 0; y < H; ++y)
    {
        const Uint32* ra = a.row(y);
        const Uint32* rb = b.row(y);
        for (int x = 0; x < W; ++x)
        {
            if (ra[x] != k_bg) { ++shaded; }
            if (ra[x] == rb[x]) { continue; }
            ++differ;
            worst = std::max({worst,
                std::abs(static_cast<int>(engine::red_of(ra[x])) -
                         static_cast<int>(engine::red_of(rb[x]))),
                std::abs(static_cast<int>(engine::green_of(ra[x])) -
                         static_cast<int>(engine::green_of(rb[x]))),
                std::abs(static_cast<int>(engine::blue_of(ra[x])) -
                         static_cast<int>(engine::blue_of(rb[x])))});
        }
    }
    std::printf("     %d of %d shaded px differ (%.2f%%), worst channel delta %d/255\n",
                differ, shaded, 100.0 * differ / std::max(1, shaded), worst);
    check(worst <= 1, "no pixel moves by more than one code");
    std::printf("     One code, on a fraction of the pixels, for the speedup in §H. That\n"
                "     is the trade, stated in both currencies, which is the only way a\n"
                "     trade can be judged.\n");
}

} // namespace

int main()
{
    // SDL_Init is not needed for the timer functions, but the profiler is part of
    // the engine and the engine initialises SDL. Doing it here keeps the harness
    // honest about what it is measuring.
    if (!SDL_Init(0))
    {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_310 — Lesson 3.10, Profiling and the Module 3 Capstone\n");

    section_a();
    section_b();
    section_c();
    section_d();
    section_e();
    section_f();
    section_g();
    section_h();
    section_i();

    std::printf("\n%s  (%d failure%s)\n", failures == 0 ? "ALL CHECKS PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
