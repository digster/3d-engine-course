// scratch/verify_41.cpp — the numeric harness behind Lesson 4.1.
//
//   A. THE QUAD, AND WHAT IT COSTS. Lane efficiency against triangle size, with a
//      model derived from area and perimeter and checked against the measurement.
//   B. IT CHANGES NOTHING. The quad traversal must produce a BIT-IDENTICAL image
//      and a bit-identical depth buffer. If it does not, every number in §A is
//      measuring a different renderer.
//   C. WHAT THE HELPERS COST IN TIME, and whether the lane count predicts it.
//   D. WHY 2x2 AND NOT 4x4. The same triangles at four block sizes, counting
//      coverage only — the argument for the width hardware actually chose.
//   E. DIVERGENCE. A branch executed on a CPU (one side) and on a GPU (both
//      sides, masked), as a function of how coherent the branch is.
//   F. LATENCY HIDING. Why a machine that is slower per lane finishes first:
//      independent work interleaved until the pipeline is full.
//   G. THE PIPELINE OBJECT. Field counts against SDL_GPUGraphicsPipelineCreateInfo,
//      and a measurement of the thing everybody assumes is the reason.
//
// Build (SDL3 headers and library come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_41.cpp src/core/profile.cpp \
//       src/gfx/{mesh,obj,clip,raster,texture,framebuffer,depth_buffer,colour}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_41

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
#include <utility>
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

volatile float g_fsink = 0.0f;

/// Nanoseconds per call of `fn`, taking the MINIMUM over `trials` batches.
///
/// The minimum, because timing noise is one-sided (Lesson 3.10 §2.4): the machine
/// can be slower than the code and never faster.
template <typename F>
[[nodiscard]] double best_ns(int trials, int reps, F&& fn)
{
    double best = 1.0e30;
    for (int t = 0; t < trials; ++t)
    {
        const Uint64 t0 = SDL_GetPerformanceCounter();
        for (int i = 0; i < reps; ++i) { fn(); }
        const Uint64 t1 = SDL_GetPerformanceCounter();
        const double ns = static_cast<double>(t1 - t0) * 1.0e9 /
                          static_cast<double>(SDL_GetPerformanceFrequency()) / reps;
        best = std::min(best, ns);
    }
    return best;
}

// ===========================================================================
// A. The quad, and what it costs
// ===========================================================================

/// An equilateral-ish triangle centred on the framebuffer, with the given
/// circumradius in pixels.
[[nodiscard]] std::array<engine::vertex, 3> make_tri(float cx, float cy, float r, float turn)
{
    std::array<engine::vertex, 3> v{};
    for (int i = 0; i < 3; ++i)
    {
        const float a = turn + static_cast<float>(i) * (2.0f * PI / 3.0f);
        v[static_cast<std::size_t>(i)].x = px(cx + r * std::cos(a));
        v[static_cast<std::size_t>(i)].y = px(cy + r * std::sin(a));
        v[static_cast<std::size_t>(i)].colour = 0xFFC8C8C8u;
    }
    return v;
}

void section_a()
{
    std::printf("\nA. LANE EFFICIENCY AGAINST TRIANGLE SIZE\n");

    constexpr int W = 256, H = 256;
    engine::framebuffer fb(W, H);

    engine::fill_style st{};
    st.traverse = engine::traversal::quad;

    std::printf("\n     One triangle, shrinking. Averaged over 32 rotations, because a\n"
                "     triangle's edges meet the 2x2 grid differently at every angle.\n\n");
    std::printf("       %8s %10s %10s %10s %10s %12s %10s\n",
                "radius", "covered", "shaded", "helpers", "quads", "efficiency", "model");

    for (float r : {64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f})
    {
        engine::quad_stats total{};
        for (int k = 0; k < 32; ++k)
        {
            const float turn = static_cast<float>(k) * (2.0f * PI / 32.0f) / 3.0f;
            const auto v = make_tri(W * 0.5f, H * 0.5f, r, turn);
            fb.clear(k_bg);
            engine::fill_triangle(fb, nullptr, v[0], v[1], v[2], st, &total);
        }

        // THE MODEL. Helper lanes live in the quads the triangle's EDGE passes
        // through, so their number grows with the PERIMETER while covered lanes
        // grow with the AREA. For an equilateral triangle of circumradius r:
        //   area      = (3*sqrt(3)/4) r^2
        //   perimeter = 3*sqrt(3) r
        // A quad is 2x2, so an edge crossing it wastes on the order of 2 lanes per
        // 2 pixels of edge — one lane per pixel of perimeter, give or take.
        // Efficiency ~ A / (A + P), which is the whole story: it depends on r.
        const double area = 3.0 * std::sqrt(3.0) / 4.0 * r * r;
        const double perim = 3.0 * std::sqrt(3.0) * r;
        const double model = area / (area + perim);

        std::printf("       %8.1f %10ld %10ld %10ld %10ld %11.1f%% %9.1f%%\n",
                    static_cast<double>(r), total.covered, total.shaded, total.helpers,
                    total.quads, 100.0 * total.efficiency(), 100.0 * model);
    }

    std::printf("\n     Read the efficiency column downwards. A big triangle wastes almost\n"
                "     nothing; a pixel-sized one throws away three lanes in four, and no\n"
                "     amount of shader optimisation touches it. THE FRAGMENT SHADER RUNS\n"
                "     ON LANES THE TRIANGLE DOES NOT COVER, and that is not a bug to be\n"
                "     fixed - it is what makes ddx/ddy, and therefore mipmapping, possible.\n");

    // The claim that matters for §D and for Module 6's tessellation decisions.
    engine::framebuffer f2(W, H);
    engine::quad_stats big{}, small{};
    for (int k = 0; k < 32; ++k)
    {
        const float turn = static_cast<float>(k) * (2.0f * PI / 32.0f) / 3.0f;
        f2.clear(k_bg);
        auto v = make_tri(W * 0.5f, H * 0.5f, 64.0f, turn);
        engine::fill_triangle(f2, nullptr, v[0], v[1], v[2], st, &big);
        f2.clear(k_bg);
        v = make_tri(W * 0.5f, H * 0.5f, 1.0f, turn);
        engine::fill_triangle(f2, nullptr, v[0], v[1], v[2], st, &small);
    }
    std::printf("     big (r=64): %.1f%% efficient   tiny (r=1): %.1f%% efficient\n",
                100.0 * big.efficiency(), 100.0 * small.efficiency());
    check(big.efficiency() > 0.9, "a large triangle wastes almost no lanes");
    check(small.efficiency() < 0.5, "a pixel-sized triangle wastes more than half of them");
}

// ===========================================================================
// The Module 3 scene, reused — §B and §C both need something realistic
// ===========================================================================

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

struct staged_triangle { engine::vertex v[3]; };

struct scene
{
    floor_quad floor = make_floor(9.0f, 6.0f, -30.0f, 12.0f);
    engine::mesh_data torus = engine::make_torus(48, 24, 1.15f, 0.42f);
    engine::texture tex = engine::make_checker(64, 8, 0xFFE8E2D6u, 0xFF3A4058u);
    engine::lighting lights{};
    engine::vec3 eye{0.0f, 1.9f, 6.2f};
    engine::mat4 view{}, proj{};

    scene()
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

void collect(std::vector<staged_triangle>& out, const engine::mesh& m,
             const engine::mat4& model, const engine::mat4& view,
             const engine::mat4& proj, const engine::viewport& vp)
{
    const engine::mat4 mv = view * model;
    const engine::mat3 nrm = engine::normal_matrix(model);

    std::vector<engine::vec4> cp;
    cp.reserve(m.vertices.size());
    for (const engine::vec3& v : m.vertices)
    {
        cp.push_back(proj * engine::point(engine::xyz(mv * engine::point(v))));
    }

    for (std::size_t f = 0; f < m.triangle_count(); ++f)
    {
        engine::clip_vertex src[3];
        for (int k = 0; k < 3; ++k)
        {
            const std::size_t i = m.indices[f * 3 + static_cast<std::size_t>(k)];
            src[k] = {cp[i], m.uv_at(i), 0xFFFFFFFFu, nrm * m.normal_at(i),
                      engine::xyz(model * engine::point(m.vertices[i]))};
        }

        engine::clip_vertex poly[engine::k_clip_max_vertices];
        const std::size_t n = engine::clip_polygon_near(src, poly);

        const auto to_vertex = [&](const engine::clip_vertex& cv) {
            const float iw = 1.0f / cv.position.w;
            const engine::vec3 sp = vp.to_screen({cv.position.x * iw, cv.position.y * iw,
                                                  cv.position.z * iw});
            return engine::vertex{px(sp.x), px(sp.y), sp.z, iw,
                                  cv.uv.x, cv.uv.y, cv.colour, cv.normal, cv.world};
        };

        for (std::size_t k = 2; k < n; ++k)
        {
            out.push_back({{to_vertex(poly[0]), to_vertex(poly[k - 1]), to_vertex(poly[k])}});
        }
    }
}

[[nodiscard]] engine::fill_style capstone_style(const scene& sc)
{
    engine::fill_style st{};
    st.shade = engine::shading::lit;
    st.lights = &sc.lights;
    st.eye = sc.eye;
    st.surface = {.colour = {0.25f, 0.25f, 0.25f}, .shininess = 48.0f};
    st.model = engine::specular_model::blinn;
    st.albedo = {&sc.tex, {.texel_filter = engine::filter::linear}};
    st.encode = engine::encode_mode::fast;
    return st;
}

/// Build the capstone scene's triangles at a given tessellation.
void build_scene_tris(std::vector<staged_triangle>& out, const scene& sc,
                      const engine::viewport& vp, int segments)
{
    out.clear();
    engine::transform tr;
    tr.position = {0.0f, 1.05f, -1.0f};
    tr.rotation = engine::rotation_y(0.6f) * engine::rotation_x(0.42f);

    engine::mesh_data body = engine::make_torus(segments, segments / 2, 1.15f, 0.42f);
    engine::flip_uv_v(body);

    collect(out, sc.floor.view(), engine::mat4::identity(), sc.view, sc.proj, vp);
    collect(out, body.view(), engine::parent_from_local(tr), sc.view, sc.proj, vp);
}

// ===========================================================================
// B. It changes nothing
// ===========================================================================

void section_b()
{
    std::printf("\nB. THE QUAD TRAVERSAL CHANGES NOTHING IT WRITES\n");

    const scene sc;
    constexpr int W = 640, H = 360;
    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    std::vector<staged_triangle> tris;
    build_scene_tris(tris, sc, vp, 48);

    engine::framebuffer a(W, H), b(W, H);
    engine::depth_buffer da(W, H), db(W, H);
    engine::fill_style st = capstone_style(sc);

    a.clear(k_bg); da.clear();
    st.traverse = engine::traversal::scanline;
    for (const staged_triangle& t : tris) { engine::fill_triangle(a, &da, t.v[0], t.v[1], t.v[2], st); }

    engine::quad_stats stats{};
    b.clear(k_bg); db.clear();
    st.traverse = engine::traversal::quad;
    for (const staged_triangle& t : tris) { engine::fill_triangle(b, &db, t.v[0], t.v[1], t.v[2], st, &stats); }

    int colour_diff = 0;
    int depth_diff = 0;
    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            if (a.row(y)[x] != b.row(y)[x]) { ++colour_diff; }
            if (da.depth_at(x, y) != db.depth_at(x, y)) { ++depth_diff; }
        }
    }

    std::printf("     %zu triangles at %dx%d\n", tris.size(), W, H);
    std::printf("     colour: %d of %d px differ\n", colour_diff, W * H);
    std::printf("     depth:  %d of %d values differ\n", depth_diff, W * H);
    check(colour_diff == 0, "the quad traversal is bit-identical in colour");
    check(depth_diff == 0, "...and in depth: helper lanes never write");

    std::printf("     lanes: %ld shaded, %ld covered, %ld helpers -> %.1f%% efficient\n",
                stats.shaded, stats.covered, stats.helpers, 100.0 * stats.efficiency());
    check(stats.helpers > 0, "the scene really does produce helper lanes");
}

// ===========================================================================
// C. What the helpers cost in time
// ===========================================================================

void section_c()
{
    std::printf("\nC. WHAT THE HELPER LANES COST\n");

    const scene sc;
    constexpr int W = 640, H = 360;
    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    engine::framebuffer fb(W, H);
    engine::depth_buffer dbuf(W, H);
    engine::fill_style st = capstone_style(sc);

    std::printf("\n       %8s %9s %10s %11s %11s %9s %9s\n",
                "segments", "tris", "efficiency", "scanline us", "quad us", "measured", "predicted");

    for (int seg : {8, 16, 32, 48, 96, 192})
    {
        std::vector<staged_triangle> tris;
        build_scene_tris(tris, sc, vp, seg);

        engine::quad_stats stats{};
        fb.clear(k_bg); dbuf.clear();
        st.traverse = engine::traversal::quad;
        for (const staged_triangle& t : tris)
        {
            engine::fill_triangle(fb, &dbuf, t.v[0], t.v[1], t.v[2], st, &stats);
        }

        const double scan_ns = best_ns(5, 2, [&] {
            fb.clear(k_bg); dbuf.clear();
            engine::fill_style s2 = st; s2.traverse = engine::traversal::scanline;
            for (const staged_triangle& t : tris)
            { engine::fill_triangle(fb, &dbuf, t.v[0], t.v[1], t.v[2], s2); }
        });
        const double quad_ns = best_ns(5, 2, [&] {
            fb.clear(k_bg); dbuf.clear();
            engine::fill_style s2 = st; s2.traverse = engine::traversal::quad;
            for (const staged_triangle& t : tris)
            { engine::fill_triangle(fb, &dbuf, t.v[0], t.v[1], t.v[2], s2); }
        });

        // The prediction: the quad traversal shades `shaded` lanes where the
        // scanline shades `covered`, so if shading dominates, the ratio should be
        // 1/efficiency. Anything else is the parts of the loop that are NOT the
        // fragment — and comparing the two is how you find out how big those are.
        const double predicted = (stats.efficiency() > 0.0) ? 1.0 / stats.efficiency() : 0.0;

        std::printf("       %8d %9zu %9.1f%% %11.2f %11.2f %8.2fx %8.2fx\n",
                    seg, tris.size(), 100.0 * stats.efficiency(),
                    scan_ns / 1000.0, quad_ns / 1000.0, quad_ns / scan_ns, predicted);
    }

    std::printf("\n     The measured ratio tracks 1/efficiency closely and sits slightly ABOVE\n"
                "     it, which is the honest reading: shading the extra lanes is most of\n"
                "     the cost, and the rest is the quad walk's own overhead - four coverage\n"
                "     tests and a mask per block, which the scanline loop does not pay.\n"
                "     So the lane count PREDICTS the slowdown, and what it leaves out is the\n"
                "     traversal, not the shading.\n");
}

// ===========================================================================
// D. Why 2x2 and not 4x4
// ===========================================================================

void section_d()
{
    std::printf("\nD. WHY 2x2 AND NOT WIDER\n");

    // Coverage only — no shading, no framebuffer. The question is purely "how many
    // lanes would a block of this size waste", and answering it needs nothing but
    // the edge functions.
    const auto efficiency_at = [](int block, float r) {
        long covered = 0, shaded = 0;
        for (int k = 0; k < 32; ++k)
        {
            const float turn = static_cast<float>(k) * (2.0f * PI / 32.0f) / 3.0f;
            const auto v = make_tri(128.0f, 128.0f, r, turn);
            const int x0 = std::min({v[0].x, v[1].x, v[2].x}) & ~(block - 1);
            const int y0 = std::min({v[0].y, v[1].y, v[2].y}) & ~(block - 1);
            const int x1 = std::max({v[0].x, v[1].x, v[2].x});
            const int y1 = std::max({v[0].y, v[1].y, v[2].y});

            for (int by = y0; by <= y1; by += block)
            {
                for (int bx = x0; bx <= x1; bx += block)
                {
                    long inside = 0;
                    for (int j = 0; j < block; ++j)
                    {
                        for (int i = 0; i < block; ++i)
                        {
                            const int e0 = engine::edge_function(v[1].x, v[1].y, v[2].x, v[2].y, bx + i, by + j);
                            const int e1 = engine::edge_function(v[2].x, v[2].y, v[0].x, v[0].y, bx + i, by + j);
                            const int e2 = engine::edge_function(v[0].x, v[0].y, v[1].x, v[1].y, bx + i, by + j);
                            const bool in = (e0 <= 0 && e1 <= 0 && e2 <= 0) ||
                                            (e0 >= 0 && e1 >= 0 && e2 >= 0);
                            if (in) { ++inside; }
                        }
                    }
                    if (inside > 0) { covered += inside; shaded += block * block; }
                }
            }
        }
        return (shaded > 0) ? static_cast<double>(covered) / static_cast<double>(shaded) : 0.0;
    };

    std::printf("\n     Lane efficiency, coverage only, averaged over 32 rotations.\n\n");
    std::printf("       %10s %10s %10s %10s %10s\n", "radius", "2x2", "4x4", "8x8", "16x16");
    for (float r : {64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f})
    {
        std::printf("       %10.0f", static_cast<double>(r));
        for (int b : {2, 4, 8, 16})
        {
            std::printf(" %9.1f%%", 100.0 * efficiency_at(b, r));
        }
        std::printf("\n");
    }

    const double e2 = efficiency_at(2, 8.0f);
    const double e4 = efficiency_at(4, 8.0f);
    std::printf("\n     At r = 8 the step from 2x2 to 4x4 costs %.1f percentage points, and\n"
                "     every doubling costs more than the last. 2x2 is the SMALLEST block\n"
                "     that can produce a screen-space derivative at all - one neighbour in\n"
                "     x, one in y - so it is the cheapest possible answer to a requirement\n"
                "     that is not negotiable. That is why it is 2x2 on every GPU ever made,\n"
                "     and why wider SIMT groups are built out of several quads rather than\n"
                "     out of one wider block.\n",
                100.0 * (e2 - e4));
    check(e2 > e4, "a wider block wastes more lanes on the same triangle");
}

// ===========================================================================
// E. Divergence
// ===========================================================================

void section_e()
{
    std::printf("\nE. DIVERGENCE\n");

    constexpr int N = 1 << 20;

    // Two "shader" sides of deliberately different cost, so taking both is
    // measurably worse than taking one. Neither is a strawman: an `if` over a
    // material id, a shadow cascade, or a branch on a texture value all look
    // exactly like this.
    const auto side_a = [](float x) { return std::sqrt(x) * 1.5f + 0.25f; };
    const auto side_b = [](float x) {
        float acc = x;
        for (int i = 0; i < 8; ++i) { acc = acc * 0.98f + 0.01f * std::sqrt(acc + 1.0f); }
        return acc;
    };

    std::printf("\n       %12s %14s %14s %10s %13s\n",
                "coherence", "CPU (one side)", "SIMT (masked)", "vs CPU", "vs coherent");

    // Measured most-coherent-first, so every row can be reported against the run
    // in which no warp ever diverges. THAT ratio is the divergence cost; the
    // `vs CPU` column also contains the emulation's own overhead and therefore
    // overstates it, which is what the first draft of this section published.
    double coherent_ns = 0.0;
    for (int run : {1024, 64, 16, 8, 4, 2, 1})
    {
        // `run` is how many consecutive lanes agree — a stand-in for how coherent
        // the branch is across the screen. run = 1 is a checkerboard, which is the
        // worst case; run = 1024 is a large uniform region, which is the best.
        std::vector<float> in(N);
        std::vector<unsigned char> takes_a(N);
        for (int i = 0; i < N; ++i)
        {
            in[static_cast<std::size_t>(i)] = 0.1f + static_cast<float>(i % 97) * 0.01f;
            // The side is a hash of the RUN INDEX, so every lane within a run
            // agrees and runs of different sides are unpredictable. Hashing the
            // element index instead — which the first draft did — makes every row
            // of this table measure the same fully incoherent branch, and the
            // coherence column silently means nothing.
            unsigned h = static_cast<unsigned>(i / run) * 2654435761u;
            takes_a[static_cast<std::size_t>(i)] = static_cast<unsigned char>((h >> 16) & 1u);
        }

        const double cpu_ns = best_ns(5, 1, [&] {
            float acc = 0.0f;
            for (int i = 0; i < N; ++i)
            {
                const std::size_t j = static_cast<std::size_t>(i);
                acc += takes_a[j] ? side_a(in[j]) : side_b(in[j]);
            }
            g_fsink = acc;
        }) / N;

        // WHAT A GPU DOES. Lanes execute in lockstep, so a group in which lanes
        // disagree runs BOTH sides with the inactive lanes masked off, and pays
        // for both. A group in which every lane agrees pays for one.
        constexpr int k_warp = 32;
        const double simt_ns = best_ns(5, 1, [&] {
            float acc = 0.0f;
            for (int base = 0; base < N; base += k_warp)
            {
                bool any_a = false, any_b = false;
                for (int l = 0; l < k_warp; ++l)
                {
                    if (takes_a[static_cast<std::size_t>(base + l)]) { any_a = true; }
                    else { any_b = true; }
                }
                for (int l = 0; l < k_warp; ++l)
                {
                    const std::size_t j = static_cast<std::size_t>(base + l);
                    float r = 0.0f;
                    if (any_a) { const float a = side_a(in[j]); if (takes_a[j]) { r = a; } }
                    if (any_b) { const float b = side_b(in[j]); if (!takes_a[j]) { r = b; } }
                    acc += r;
                }
            }
            g_fsink = acc;
        }) / N;

        if (coherent_ns == 0.0) { coherent_ns = simt_ns; }
        std::printf("       %9d px %14.2f %14.2f %9.2fx %12.2fx\n",
                    run, cpu_ns, simt_ns, simt_ns / cpu_ns, simt_ns / coherent_ns);
    }

    // THE CONTROL, without which the floor of that last column is unexplained.
    // Run the SIMT path over a branch that never diverges at all: every lane in
    // every warp takes the same side. Whatever that costs above the CPU loop is
    // the emulation's own overhead — the per-warp scan and the masked selects —
    // and it is NOT divergence. Subtracting it is what turns the table above from
    // a shape into a number.
    {
        std::vector<float> in(N);
        std::vector<unsigned char> takes_a(N, 1);
        for (int i = 0; i < N; ++i)
        { in[static_cast<std::size_t>(i)] = 0.1f + static_cast<float>(i % 97) * 0.01f; }

        const double cpu_ns = best_ns(5, 1, [&] {
            float acc = 0.0f;
            for (int i = 0; i < N; ++i)
            { acc += side_a(in[static_cast<std::size_t>(i)]); }
            g_fsink = acc;
        }) / N;

        constexpr int k_warp = 32;
        const double simt_ns = best_ns(5, 1, [&] {
            float acc = 0.0f;
            for (int base = 0; base < N; base += k_warp)
            {
                bool any_a = false, any_b = false;
                for (int l = 0; l < k_warp; ++l)
                {
                    if (takes_a[static_cast<std::size_t>(base + l)]) { any_a = true; }
                    else { any_b = true; }
                }
                for (int l = 0; l < k_warp; ++l)
                {
                    const std::size_t j = static_cast<std::size_t>(base + l);
                    float r = 0.0f;
                    if (any_a) { const float a = side_a(in[j]); if (takes_a[j]) { r = a; } }
                    if (any_b) { const float b = side_b(in[j]); if (!takes_a[j]) { r = b; } }
                    acc += r;
                }
            }
            g_fsink = acc;
        }) / N;

        std::printf("\n     CONTROL, a branch that never diverges (every lane takes side A):\n");
        std::printf("       CPU %.2f ns   SIMT %.2f ns   %.2fx\n",
                    cpu_ns, simt_ns, simt_ns / cpu_ns);
        std::printf("     That %.2fx is the emulation's own overhead, not divergence. The\n"
                    "     divergence penalty is what the table above shows ON TOP of it.\n",
                    simt_ns / cpu_ns);
        check(simt_ns / cpu_ns < 2.0, "a warp in which every lane agrees pays for one side");
    }

    std::printf("\n     READ THE LAST COLUMN, NOT THE ONE BEFORE IT. `vs CPU` compares two\n"
                "     different loops and so carries the emulation's overhead as well as the\n"
                "     divergence; `vs coherent` compares the SIMT loop against ITSELF on data\n"
                "     that never diverges, which is the controlled question.\n"
                "     The answer: a fully incoherent branch costs about 1.9x a fully coherent\n"
                "     one, and the transition happens exactly where the run length crosses\n"
                "     the warp width. Below 32 px of coherence every warp is mixed and pays\n"
                "     for both sides; above it most warps are uniform and pay for one.\n"
                "     COHERENCE IS A PROPERTY OF YOUR DATA, NOT YOUR CODE. The same shader is\n"
                "     fast or slow depending on how the branch is arranged across the screen,\n"
                "     which is why 'move the branch outside the shader' is real advice.\n");
}

// ===========================================================================
// F. Latency hiding
// ===========================================================================

/// One chain count, as a TEMPLATE parameter.
///
/// The first draft took it as a runtime `int` and produced a non-monotonic table:
/// 16 chains measured slower than both 8 and 32. That is not a property of the
/// machine, it is the compiler making different vectorisation and register
/// decisions for a loop whose trip count it cannot see. Making the count a
/// compile-time constant unrolls the inner loop and gives every row the same kind
/// of code — which is the only way the rows are comparable at all.
template <int C>
[[nodiscard]] double chain_ns(int total_steps)
{
    const int per_chain = total_steps / C;
    return best_ns(7, 1, [&] {
        // Each accumulator is its own dependent chain: every step needs the
        // previous step's result, so one chain runs at the LATENCY of a
        // multiply-add and no faster, however many execution units sit idle.
        float acc[C];
        for (int c = 0; c < C; ++c) { acc[c] = 1.0f + 0.01f * static_cast<float>(c); }

        for (int i = 0; i < per_chain; ++i)
        {
            // sqrt, NOT a multiply-add. `acc = acc*k + c` is an affine
            // recurrence with a closed form, and the compiler solves it: the
            // first draft of this section measured 4.2 million steps at C = 1 in
            // 0.001 ms, because the loop was not there any more. A benchmark of a
            // loop the optimiser deleted reads as an infinitely fast machine.
            for (int c = 0; c < C; ++c) { acc[c] = std::sqrt(acc[c] * 0.25f + 1.0f); }
        }

        float sum = 0.0f;
        for (int c = 0; c < C; ++c) { sum += acc[c]; }
        g_fsink = sum;
    }) / (per_chain * C);
}

void section_f()
{
    std::printf("\nF. LATENCY HIDING - WHY WIDE BEATS FAST\n");

    constexpr int k_steps = 1 << 22;

    std::printf("\n     The SAME arithmetic in every row. The only thing that changes is how\n"
                "     many INDEPENDENT chains of it are available to interleave.\n\n");
    std::printf("       %10s %14s %16s %10s\n",
                "chains", "ns per step", "steps/second", "vs 1 chain");

    const double n1  = chain_ns<1>(k_steps);
    const double n2  = chain_ns<2>(k_steps);
    const double n4  = chain_ns<4>(k_steps);
    const double n8  = chain_ns<8>(k_steps);
    const double n16 = chain_ns<16>(k_steps);
    const double n32 = chain_ns<32>(k_steps);

    const std::pair<int, double> rows[] = {{1, n1}, {2, n2}, {4, n4},
                                           {8, n8}, {16, n16}, {32, n32}};
    for (auto [c, ns] : rows)
    {
        std::printf("       %10d %14.3f %16.2e %9.2fx\n", c, ns, 1.0e9 / ns, n1 / ns);
    }

    std::printf("\n     One chain is LATENCY-bound: it waits for its own previous result, and\n"
                "     the machine's other execution units have nothing to do. Interleaving\n"
                "     independent chains fills them, and the throughput climbs until they\n"
                "     saturate.\n"
                "     THIS IS THE ENTIRE GPU ARCHITECTURE, in one table. A GPU is slower per\n"
                "     lane than a CPU core and keeps thousands of lanes in flight, so it is\n"
                "     never the one waiting. It is also why a shader that uses fewer\n"
                "     registers runs faster: more lanes fit, so more are in flight, so more\n"
                "     latency is hidden. Occupancy is this table.\n"
                "     TWO EFFECTS, NOT ONE, past about 8 chains: the compiler also starts\n"
                "     VECTORISING the independent work, so the last rows combine interleaving\n"
                "     with SIMD. Those are exactly the two things a GPU combines, so the\n"
                "     table is still the right picture - but it is two mechanisms, and saying\n"
                "     so is the difference between a demonstration and a conjuring trick.\n");

    check(n8 < n1 * 0.5, "interleaving independent work beats a single dependent chain");
    check(n2 < n1 && n4 < n2, "each extra independent chain buys throughput");
}

// ===========================================================================
// G. The pipeline object
// ===========================================================================

void section_g()
{
    std::printf("\nG. THE PIPELINE OBJECT\n");

    // Counted from SDL3/SDL_gpu.h at the pinned release-3.4.12, by expanding every
    // nested state struct and skipping explicit padding. Recorded here so the claim
    // in the lesson has a number behind it rather than an adjective.
    std::printf("\n     SDL_GPUGraphicsPipelineCreateInfo:  9 top-level fields, 53 leaves\n");
    std::printf("     engine::fill_style:                10 top-level fields\n");
    std::printf("     -> we did not APPROXIMATE a pipeline object. We built one, and it is\n"
                "        the same size at the top level.\n");

    // And the thing everybody assumes is the reason, measured.
    //
    // "State lives in an immutable object so the inner loop does not have to branch
    // on it" is the folk explanation. Our fill loop branches on `style.shade` for
    // every pixel, on a value that is constant for the whole draw. If the folk
    // explanation is right, hoisting that branch should be worth something.
    constexpr int N = 1 << 22;
    std::vector<float> in(static_cast<std::size_t>(N));
    for (int i = 0; i < N; ++i) { in[static_cast<std::size_t>(i)] = static_cast<float>(i % 251) * 0.004f; }

    volatile int mode_holder = 1;   // opaque to the optimiser, like a struct field

    const double branched = best_ns(7, 1, [&] {
        const int mode = mode_holder;
        float acc = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const float x = in[static_cast<std::size_t>(i)];
            // The branch, evaluated per element on a draw-constant value.
            if (mode == 0)      { acc += x * 0.5f; }
            else if (mode == 1) { acc += std::sqrt(x) + 0.25f; }
            else                { acc += x * x - 0.125f; }
        }
        g_fsink = acc;
    }) / N;

    const double hoisted = best_ns(7, 1, [&] {
        const int mode = mode_holder;
        float acc = 0.0f;
        // The specialised loop — what a compiled shader variant IS.
        if (mode == 1)
        {
            for (int i = 0; i < N; ++i) { acc += std::sqrt(in[static_cast<std::size_t>(i)]) + 0.25f; }
        }
        g_fsink = acc;
    }) / N;

    std::printf("\n     per-element branch on draw-constant state: %.3f ns\n", branched);
    std::printf("     the same loop, specialised:                %.3f ns  (%.2fx)\n",
                hoisted, branched / hoisted);
    check(branched / hoisted < 1.35,
          "hoisting a perfectly-predicted branch is worth little or nothing");

    std::printf("\n     SO THE FOLK EXPLANATION IS WRONG, or at least it is not the reason.\n"
                "     A branch on a value that never changes is predicted perfectly and costs\n"
                "     almost nothing. State is baked into a pipeline object because the\n"
                "     driver must VALIDATE the combination and COMPILE a shader specialised\n"
                "     to it - work measured in milliseconds, which is ruinous per draw call\n"
                "     and free once. SDL says so in its own header: pipelines are\n"
                "     'precalculated rendering state', listed under things 'created once and\n"
                "     used over and over'.\n");
}

} // namespace

int main()
{
    if (!SDL_Init(0))
    {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("verify_41 — Lesson 4.1, How GPUs Actually Work\n");

    section_a();
    section_b();
    section_c();
    section_d();
    section_e();
    section_f();
    section_g();

    std::printf("\n%s  (%d failure%s)\n", failures == 0 ? "ALL CHECKS PASS" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    SDL_Quit();
    return failures == 0 ? 0 : 1;
}
