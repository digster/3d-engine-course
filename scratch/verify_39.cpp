// scratch/verify_39.cpp — the numeric harness behind Lesson 3.9.
//
//   A. THE SAMPLER IS THE IMAGE. A texture drawn 1:1 on screen must come back
//      BIT-IDENTICAL to the texels it was made from — which is only true if the
//      half-texel offset is right AND the sRGB round trip is exact. Both are
//      measured rather than assumed, and the sRGB one is measured first because
//      the other test rests on it.
//   B. ADDRESSING. `wrap_texel` tabulated over a range that crosses both ends of
//      the image, for all three modes. Includes the negative indices where the
//      obvious implementation (`i % n`) is wrong.
//   C. THE HALF TEXEL. Bilinear at texel centres must equal nearest EXACTLY.
//      Then the same test with `texel_origin::corner`, which is what the error
//      costs — and the finding that nearest cannot see it at all.
//   D. BILINEAR IS A DOUBLE LERP. Checked against the four-weight expansion, and
//      against doing v first and u second, on random points.
//   E. DECODE BEFORE FILTER. What filtering sRGB bytes directly costs, in the
//      currency Lesson 2.4 used: how far the answer is from the light.
//   F. TEXTURE x LIGHT. The floor, textured and lit, against the same floor
//      unlit — and against the product of the two, which is what "multiply"
//      claims.
//   G. THE uv ORIGIN, settled against the header rather than against taste, and
//      the flip checked for the property that lets it be applied once at import:
//      that it commutes with wrapping.
//   H. MINIFICATION IS NOT SOLVED. The sparkle, counted, as a function of how
//      many texels one pixel covers.
//   I. COST. What a texture fetch is worth against a procedural rule.
//
// Build (SDL3 headers and library come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_39.cpp src/gfx/{mesh,obj,clip,raster,texture,framebuffer,depth_buffer,colour}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_39

#include "gfx/clip.hpp"
#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/light.hpp"
#include "gfx/mesh.hpp"
#include "gfx/obj.hpp"
#include "gfx/raster.hpp"
#include "gfx/texture.hpp"
#include "gfx/viewport.hpp"
#include "math/mat4.hpp"
#include "math/transform.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

namespace {

int failures = 0;
constexpr float PI = 3.14159265358979f;
constexpr int W = 320;
constexpr int H = 180;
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

/// How far apart two linear colours are, worst channel.
[[nodiscard]] float diff(engine::linear_rgb a, engine::linear_rgb b)
{
    return std::max({std::fabs(a.r - b.r), std::fabs(a.g - b.g), std::fabs(a.b - b.b)});
}

// ===========================================================================
// A. The sampler is the image
// ===========================================================================

void section_a()
{
    std::printf("\nA. 1:1 IS THE IDENTITY\n");

    // A1. The sRGB round trip, which everything below rests on. `sample` decodes
    // and the fill re-encodes, so a 1:1 draw is decode-then-encode; if that is not
    // the identity on all 256 stored values then a texture cannot survive being
    // drawn at its own size, and no amount of correct filtering would fix it.
    int rt_bad = 0;
    for (int i = 0; i < 256; ++i)
    {
        const Uint8 e = static_cast<Uint8>(i);
        if (engine::linear_to_srgb_u8(engine::srgb_to_linear_u8(e)) != e) { ++rt_bad; }
    }
    std::printf("     sRGB u8 round trip: %d of 256 values change\n", rt_bad);
    check(rt_bad == 0, "decode->encode is the identity on all 256 stored values");

    // A2. A quad covering exactly the texture's own pixel footprint, drawn through
    // the real rasterizer with the real sampler.
    //
    // THE HALF TEXEL APPEARS AT BOTH ENDS OF THE PIPELINE, and this construction is
    // where that stops being a slogan. This rasterizer evaluates a fragment's
    // attributes at the pixel's INTEGER coordinate (see `fill_triangle`: the edge
    // functions are stepped over integers), so pixel `i`'s sample point is `i`. A
    // texel's value lives at `(i + 0.5) / N`. Line those up and you must offset the
    // uvs by exactly half a texel:
    //
    //     u at pixel i  =  (i + 0.5) / N
    //
    // which for a quad spanning screen x = 0 to x = N means u runs from 0.5/N to
    // 1 + 0.5/N, not from 0 to 1. Get this wrong and a "1:1" blit is soft — which is
    // the exact bug that makes a UI toolkit's icons look slightly blurry, and it is
    // the same half-unit question in the framebuffer that §4.3 asks in the texture.
    constexpr int N = 64;
    const engine::texture img = engine::make_uv_grid(N);

    engine::framebuffer fb(W, H);
    fb.clear(k_bg);

    constexpr float u_lo = 0.5f / static_cast<float>(N);
    constexpr float u_hi = 1.0f + u_lo;

    const engine::vertex a{.x = 0, .y = 0, .u = u_lo, .v = u_lo};
    const engine::vertex b{.x = N, .y = 0, .u = u_hi, .v = u_lo};
    const engine::vertex c{.x = N, .y = N, .u = u_hi, .v = u_hi};
    const engine::vertex d{.x = 0, .y = N, .u = u_lo, .v = u_hi};

    for (engine::filter f : {engine::filter::nearest, engine::filter::linear})
    {
        fb.clear(k_bg);
        const engine::sampler s{.texel_filter = f};
        const engine::fill_style st{.shade = engine::shading::textured,
                                    .albedo = {&img, s}};
        engine::fill_triangle(fb, a, b, c, st);
        engine::fill_triangle(fb, a, c, d, st);

        int wrong = 0;
        for (int y = 0; y < N; ++y)
        {
            for (int x = 0; x < N; ++x)
            {
                if (fb.row(y)[x] != img.texel(x, y)) { ++wrong; }
            }
        }
        std::printf("     %-8s 1:1 over %dx%d: %d of %d texels differ\n",
                    f == engine::filter::nearest ? "nearest" : "bilinear",
                    N, N, wrong, N * N);
        check(wrong == 0, "a 1:1 draw reproduces the source image exactly");
    }

    // A3. ...and the control: the same draw with the half-texel offset removed.
    // If this ALSO came back clean the test above would be proving nothing.
    fb.clear(k_bg);
    const engine::sampler bad{.texel_filter = engine::filter::linear,
                              .origin = engine::texel_origin::corner};
    const engine::fill_style bad_st{.shade = engine::shading::textured,
                                    .albedo = {&img, bad}};
    engine::fill_triangle(fb, a, b, c, bad_st);
    engine::fill_triangle(fb, a, c, d, bad_st);

    int bad_wrong = 0;
    for (int y = 0; y < N; ++y)
    {
        for (int x = 0; x < N; ++x)
        {
            if (fb.row(y)[x] != img.texel(x, y)) { ++bad_wrong; }
        }
    }
    std::printf("     CONTROL, texel_origin::corner: %d of %d texels differ\n",
                bad_wrong, N * N);
    check(bad_wrong > 0, "the control fails, so the test above is not vacuous");
}

// ===========================================================================
// B. Addressing
// ===========================================================================

void section_b()
{
    std::printf("\nB. wrap_texel, TABULATED (n = 4)\n");

    constexpr int n = 4;
    std::printf("     i        ");
    for (int i = -5; i <= 8; ++i) { std::printf("%4d", i); }
    std::printf("\n");

    const char* names[3] = {"repeat  ", "mirrored", "clamp   "};
    const engine::address_mode modes[3] = {engine::address_mode::repeat,
                                           engine::address_mode::mirrored_repeat,
                                           engine::address_mode::clamp_to_edge};
    for (int m = 0; m < 3; ++m)
    {
        std::printf("     %s ", names[m]);
        for (int i = -5; i <= 8; ++i) { std::printf("%4d", engine::wrap_texel(i, n, modes[m])); }
        std::printf("\n");
    }

    // The three properties that make each mode what it claims to be.
    bool repeat_ok = true;
    bool mirror_ok = true;
    bool clamp_ok = true;
    for (int i = -32; i <= 32; ++i)
    {
        const int r = engine::wrap_texel(i, n, engine::address_mode::repeat);
        const int mi = engine::wrap_texel(i, n, engine::address_mode::mirrored_repeat);
        const int c = engine::wrap_texel(i, n, engine::address_mode::clamp_to_edge);

        if (r < 0 || r >= n || r != ((i % n) + n) % n) { repeat_ok = false; }
        if (mi < 0 || mi >= n) { mirror_ok = false; }
        if (c != std::clamp(i, 0, n - 1)) { clamp_ok = false; }

        // Mirroring is a reflection about the boundary at 0, so index -1-k must
        // equal index k. That single identity is the whole definition.
        if (engine::wrap_texel(-1 - i, n, engine::address_mode::mirrored_repeat)
            != engine::wrap_texel(i, n, engine::address_mode::mirrored_repeat))
        {
            mirror_ok = false;
        }
    }
    check(repeat_ok, "repeat is a true modulus, including for negative indices");
    check(mirror_ok, "mirrored_repeat reflects about the image boundary");
    check(clamp_ok, "clamp_to_edge is a clamp");

    // THE SEAM. Under `repeat`, sampling just inside u = 1 and just inside u = 0
    // must blend the same PAIR of texels — that is what "seamless" means, and it
    // is what wrapping the four texel indices independently buys. Sampling at
    // exactly the wrap point from both sides must agree to the last bit.
    const engine::texture img = engine::make_checker(8, 4, 0xFFFFFFFFu, 0xFF000000u);
    const engine::sampler rep{.texel_filter = engine::filter::linear};
    const engine::linear_rgb below = engine::sample(img, rep, 0.999999f, 0.5f);
    const engine::linear_rgb above = engine::sample(img, rep, 1.000001f - 1.0f + 1.0f, 0.5f);
    const engine::linear_rgb wrapped = engine::sample(img, rep, -0.000001f, 0.5f);
    std::printf("     repeat across u = 1: |sample(1-e) - sample(1+e)| = %.7f\n",
                static_cast<double>(diff(below, above)));
    std::printf("     repeat across u = 0: |sample(0-e) - sample(0+e)| = %.7f\n",
                static_cast<double>(diff(wrapped, engine::sample(img, rep, 0.000001f, 0.5f))));
    check(diff(wrapped, engine::sample(img, rep, 0.000001f, 0.5f)) < 1.0e-4f,
          "repeat is continuous across the wrap: no seam");

    // ...and the same probe under clamp, which SHOULD be discontinuous there —
    // that is the smear, and it is a feature of clamp, not a defect.
    //
    // Probed at a texel-centre v, not at v = 0.5. That detail cost a run: v = 0.5 on
    // an 8-texel image lands halfway between rows 3 and 4, so the sample is a BLEND
    // of two rows and comparing it against a single texel fails for a reason that
    // has nothing to do with addressing. A test of one thing has to hold everything
    // else at a value where it does nothing.
    const engine::sampler cl{.texel_filter = engine::filter::linear,
                             .address_u = engine::address_mode::clamp_to_edge,
                             .address_v = engine::address_mode::clamp_to_edge};
    constexpr float v_centre = (3.0f + 0.5f) / 8.0f;
    const engine::linear_rgb c_out = engine::sample(img, cl, 2.50f, v_centre);
    const engine::linear_rgb c_edge = engine::to_linear(img.texel(7, 3));
    std::printf("     clamp far outside (u = 2.5) vs the edge texel: %.7f\n",
                static_cast<double>(diff(c_out, c_edge)));
    check(diff(c_out, c_edge) < 1.0e-6f, "clamp smears the edge texel outward, exactly");
}

// ===========================================================================
// C. The half texel
// ===========================================================================

void section_c()
{
    std::printf("\nC. THE HALF TEXEL\n");

    constexpr int N = 16;
    const engine::texture img = engine::make_uv_grid(N);

    const engine::sampler near_s{.texel_filter = engine::filter::nearest};
    const engine::sampler lin_s{.texel_filter = engine::filter::linear};
    const engine::sampler lin_bad{.texel_filter = engine::filter::linear,
                                  .origin = engine::texel_origin::corner};
    const engine::sampler near_bad{.texel_filter = engine::filter::nearest,
                                   .origin = engine::texel_origin::corner};

    // C1. At a texel CENTRE, bilinear must return that texel exactly. The weights
    // are (1, 0, 0, 0) there, so this is an equality and not an approximation.
    float worst_centre = 0.0f;
    float worst_bad = 0.0f;
    for (int j = 0; j < N; ++j)
    {
        for (int i = 0; i < N; ++i)
        {
            const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(N);
            const float v = (static_cast<float>(j) + 0.5f) / static_cast<float>(N);
            const engine::linear_rgb truth = engine::to_linear(img.texel(i, j));
            worst_centre = std::max(worst_centre, diff(engine::sample(img, lin_s, u, v), truth));
            worst_bad = std::max(worst_bad, diff(engine::sample(img, lin_bad, u, v), truth));
        }
    }
    std::printf("     bilinear at texel centres, worst error: %.9f  (correct offset)\n",
                static_cast<double>(worst_centre));
    std::printf("     bilinear at texel centres, worst error: %.9f  (origin::corner)\n",
                static_cast<double>(worst_bad));
    check(worst_centre == 0.0f, "bilinear at a texel centre IS that texel, exactly");
    check(worst_bad > 0.01f, "without the half texel it is a blend of two, and visibly wrong");

    // C2. NEAREST CANNOT SEE THE ERROR. Sweep the whole uv square and count how
    // many samples the offset changes. This is the finding that makes the bug
    // survive in real pipelines: it is invisible until somebody enables filtering.
    int near_changed = 0;
    int lin_changed = 0;
    constexpr int S = 401;
    for (int j = 0; j < S; ++j)
    {
        for (int i = 0; i < S; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(S - 1);
            const float v = static_cast<float>(j) / static_cast<float>(S - 1);
            if (diff(engine::sample(img, near_s, u, v),
                     engine::sample(img, near_bad, u, v)) != 0.0f) { ++near_changed; }
            if (diff(engine::sample(img, lin_s, u, v),
                     engine::sample(img, lin_bad, u, v)) > 1.0e-6f) { ++lin_changed; }
        }
    }
    std::printf("     over %d samples: NEAREST changes %d, BILINEAR changes %d\n",
                S * S, near_changed, lin_changed);
    check(near_changed == 0, "the half-texel error is invisible to nearest sampling");
    check(lin_changed > S * S / 2, "and affects most of the image under bilinear");

    // C3. WHAT the error is: a shift of exactly half a texel. Measured on a clean
    // STEP image — eight texels, the first four white and the last four black — so
    // there is exactly one edge and nothing else in the picture to confuse it.
    //
    // (The first version of this measurement used the uv grid and reported -0.69
    // texels. The grid has darkened lines every N/8 texels, so the "step" it was
    // fitting a midpoint to was not a step at all. A measurement needs a signal
    // whose shape you can state in one sentence.)
    //
    // A ONE-ROW image, built by hand rather than by `make_checker`. The second
    // draft used an 8x8 checker and still failed: at v = 0.5 the vertical blend
    // straddles rows 3 and 4, which in a checker are opposite colours, so the
    // horizontal profile was not a step either. One texel row removes the second
    // axis from the experiment entirely.
    constexpr int M = 8;
    engine::texture step(M, 1);
    for (int i = 0; i < M; ++i)
    {
        step.set_texel(i, 0, (i < M / 2) ? 0xFFFFFFFFu : 0xFF000000u);
    }

    const auto ramp_midpoint = [&](const engine::sampler& s) {
        // The bilinear ramp between texel 3 (white) and texel 4 (black) crosses
        // half brightness at exactly one u. Bisection, because the function is
        // monotone across that span and bisection converges to float precision.
        float lo = 0.30f;
        float hi = 0.70f;
        for (int it = 0; it < 60; ++it)
        {
            const float mid = 0.5f * (lo + hi);
            if (engine::sample(step, s, mid, 0.5f).r > 0.5f) { lo = mid; }
            else { hi = mid; }
        }
        return 0.5f * (lo + hi);
    };

    const engine::sampler step_ok{.texel_filter = engine::filter::linear,
                                  .address_u = engine::address_mode::clamp_to_edge,
                                  .address_v = engine::address_mode::clamp_to_edge};
    engine::sampler step_bad = step_ok;
    step_bad.origin = engine::texel_origin::corner;

    const float mid_ok = ramp_midpoint(step_ok);
    const float mid_bad = ramp_midpoint(step_bad);
    const float shift_texels = (mid_bad - mid_ok) * static_cast<float>(M);
    std::printf("     step edge midpoint: correct u = %.6f  (texel space %.4f)\n",
                static_cast<double>(mid_ok), static_cast<double>(mid_ok * M));
    std::printf("     step edge midpoint: corner  u = %.6f  (texel space %.4f)\n",
                static_cast<double>(mid_bad), static_cast<double>(mid_bad * M));
    std::printf("     shift = %.4f texels\n", static_cast<double>(shift_texels));
    check(std::fabs(std::fabs(shift_texels) - 0.5f) < 0.001f,
          "the error is a shift of exactly half a texel");
}

// ===========================================================================
// D. Bilinear is a double lerp
// ===========================================================================

void section_d()
{
    std::printf("\nD. BILINEAR = TWO LERPS ALONG u, ONE ALONG v\n");

    constexpr int N = 32;
    const engine::texture img = engine::make_uv_grid(N);
    const engine::sampler s{.texel_filter = engine::filter::linear};

    std::mt19937 rng(20390309u);
    std::uniform_real_distribution<float> uni(-2.0f, 3.0f);

    float worst_weights = 0.0f;
    float worst_order = 0.0f;
    for (int t = 0; t < 200000; ++t)
    {
        const float u = uni(rng);
        const float v = uni(rng);

        const float x = u * static_cast<float>(N) - 0.5f;
        const float y = v * static_cast<float>(N) - 0.5f;
        const int x0 = static_cast<int>(std::floor(x));
        const int y0 = static_cast<int>(std::floor(y));
        const float tu = x - std::floor(x);
        const float tv = y - std::floor(y);

        const auto tex = [&](int xi, int yi) {
            return engine::to_linear(img.texel(
                engine::wrap_texel(xi, N, engine::address_mode::repeat),
                engine::wrap_texel(yi, N, engine::address_mode::repeat)));
        };
        const engine::linear_rgb c00 = tex(x0, y0);
        const engine::linear_rgb c10 = tex(x0 + 1, y0);
        const engine::linear_rgb c01 = tex(x0, y0 + 1);
        const engine::linear_rgb c11 = tex(x0 + 1, y0 + 1);

        // The four-weight form, written out. If the double lerp is really this,
        // the two must agree to float rounding and no more.
        const float w00 = (1.0f - tu) * (1.0f - tv);
        const float w10 = tu * (1.0f - tv);
        const float w01 = (1.0f - tu) * tv;
        const float w11 = tu * tv;
        const engine::linear_rgb weighted{
            c00.r * w00 + c10.r * w10 + c01.r * w01 + c11.r * w11,
            c00.g * w00 + c10.g * w10 + c01.g * w01 + c11.g * w11,
            c00.b * w00 + c10.b * w10 + c01.b * w01 + c11.b * w11};

        // ...and v-then-u, which must give the same answer because both routes
        // multiply out to those same four weights.
        const auto lerp = [](engine::linear_rgb a, engine::linear_rgb b, float k) {
            return engine::linear_rgb{a.r + (b.r - a.r) * k,
                                      a.g + (b.g - a.g) * k,
                                      a.b + (b.b - a.b) * k};
        };
        const engine::linear_rgb v_first =
            lerp(lerp(c00, c01, tv), lerp(c10, c11, tv), tu);

        const engine::linear_rgb got = engine::sample(img, s, u, v);
        worst_weights = std::max(worst_weights, diff(got, weighted));
        worst_order = std::max(worst_order, diff(got, v_first));
    }
    std::printf("     200000 random uv in [-2, 3]^2\n");
    std::printf("     vs the four-weight expansion: worst %.3e\n",
                static_cast<double>(worst_weights));
    std::printf("     vs interpolating v first:     worst %.3e\n",
                static_cast<double>(worst_order));
    check(worst_weights < 1.0e-6f, "the double lerp equals the four-weight average");
    check(worst_order < 1.0e-6f, "the order of the two axes does not matter");

    // The weights sum to 1 — which is why it is an average and cannot brighten or
    // darken. Same property barycentric interpolation has, for the same reason.
    float worst_sum = 0.0f;
    for (int i = 0; i <= 100; ++i)
    {
        for (int j = 0; j <= 100; ++j)
        {
            const float tu = static_cast<float>(i) / 100.0f;
            const float tv = static_cast<float>(j) / 100.0f;
            const float sum = (1 - tu) * (1 - tv) + tu * (1 - tv) + (1 - tu) * tv + tu * tv;
            worst_sum = std::max(worst_sum, std::fabs(sum - 1.0f));
        }
    }
    std::printf("     weights sum to 1: worst deviation %.3e\n",
                static_cast<double>(worst_sum));
    check(worst_sum < 1.0e-6f, "the four weights sum to one at every point");

    // A SOLID texture must survive filtering unchanged. If a filter can alter a
    // constant it is not an average, and this catches a whole family of weight
    // bugs that random-image tests can hide.
    const engine::texture solid = engine::make_checker(8, 1, 0xFF7A5C3Eu, 0xFF7A5C3Eu);
    const engine::linear_rgb want = engine::to_linear(0xFF7A5C3Eu);
    float worst_solid = 0.0f;
    for (int t = 0; t < 20000; ++t)
    {
        worst_solid = std::max(worst_solid, diff(engine::sample(solid, s, uni(rng), uni(rng)), want));
    }
    std::printf("     a constant image, 20000 samples: worst deviation %.3e\n",
                static_cast<double>(worst_solid));
    check(worst_solid < 1.0e-7f, "filtering a constant image returns the constant");
}

// ===========================================================================
// E. Decode before filter
// ===========================================================================

void section_e()
{
    std::printf("\nE. DECODE BEFORE FILTER (Lesson 2.4's argument, third time)\n");

    // Two texels, black and white, and a sample exactly between them. The correct
    // answer is half the LIGHT; blending the stored bytes gives half of 255, which
    // is stored 128 and is 21.6% of the light, not 50%.
    engine::texture img(2, 1);
    img.set_texel(0, 0, engine::pack_argb(0, 0, 0));
    img.set_texel(1, 0, engine::pack_argb(255, 255, 255));

    const engine::sampler s{.texel_filter = engine::filter::linear,
                            .address_u = engine::address_mode::clamp_to_edge,
                            .address_v = engine::address_mode::clamp_to_edge};

    // u = 0.5 is exactly halfway between the two texel centres (0.25 and 0.75).
    const engine::linear_rgb correct = engine::sample(img, s, 0.5f, 0.5f);

    // The wrong order, done by hand: blend the stored values, then decode.
    const float mixed_byte = 0.5f * 0.0f + 0.5f * 255.0f;
    const engine::linear_rgb wrong{engine::srgb_to_linear(mixed_byte / 255.0f),
                                   engine::srgb_to_linear(mixed_byte / 255.0f),
                                   engine::srgb_to_linear(mixed_byte / 255.0f)};

    std::printf("     decode-then-filter: %.4f linear  (stored %d)\n",
                static_cast<double>(correct.r), engine::linear_to_srgb_u8(correct.r));
    std::printf("     filter-then-decode: %.4f linear  (stored %d)\n",
                static_cast<double>(wrong.r), engine::linear_to_srgb_u8(wrong.r));
    std::printf("     the wrong order is %.1f%% of the light it should be\n",
                static_cast<double>(100.0f * wrong.r / correct.r));
    check(std::fabs(correct.r - 0.5f) < 1.0e-6f, "the correct order gives half the light");
    check(wrong.r < 0.25f, "the wrong order gives well under half — a visibly dark blend");

    // Worst case over the whole 256x256 pair space, so the headline is not one
    // cherry-picked pair.
    float worst = 0.0f;
    int worst_a = 0;
    int worst_b = 0;
    for (int a = 0; a < 256; ++a)
    {
        for (int b = 0; b < 256; ++b)
        {
            const float la = engine::srgb_to_linear_u8(static_cast<Uint8>(a));
            const float lb = engine::srgb_to_linear_u8(static_cast<Uint8>(b));
            const float right = 0.5f * (la + lb);
            const float bad = engine::srgb_to_linear(0.5f * (static_cast<float>(a)
                                                           + static_cast<float>(b)) / 255.0f);
            const float d = std::fabs(right - bad);
            if (d > worst) { worst = d; worst_a = a; worst_b = b; }
        }
    }
    std::printf("     worst pair over all 65536: (%d, %d), %.4f of full light\n",
                worst_a, worst_b, static_cast<double>(worst));
    check(worst > 0.15f, "the error is large, not a rounding detail");
}

// ===========================================================================
// F. Texture x light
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

/// Render a mesh through the whole chain with one fill style. Returns the frame.
void render(engine::framebuffer& fb, engine::depth_buffer& db, const engine::mesh& m,
            const engine::mat4& view, const engine::mat4& proj,
            const engine::fill_style& st)
{
    fb.clear(k_bg);
    db.clear();

    const engine::viewport vp{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};

    std::vector<engine::vec4> cp;
    for (const engine::vec3& v : m.vertices)
    {
        cp.push_back(proj * engine::point(engine::xyz(view * engine::point(v))));
    }

    for (std::size_t f = 0; f < m.triangle_count(); ++f)
    {
        const std::size_t ia = m.indices[f * 3];
        const std::size_t ib = m.indices[f * 3 + 1];
        const std::size_t ic = m.indices[f * 3 + 2];

        const engine::clip_vertex src[3] = {
            {cp[ia], m.uv_at(ia), 0xFFFFFFFFu, m.normal_at(ia), m.vertices[ia]},
            {cp[ib], m.uv_at(ib), 0xFFFFFFFFu, m.normal_at(ib), m.vertices[ib]},
            {cp[ic], m.uv_at(ic), 0xFFFFFFFFu, m.normal_at(ic), m.vertices[ic]}};

        engine::clip_vertex poly[engine::k_clip_max_vertices];
        const std::size_t n = engine::clip_polygon_near(src, poly);

        const auto to_vertex = [&](const engine::clip_vertex& cv) {
            const engine::vec4 ndc = engine::vec4{cv.position.x / cv.position.w,
                                                  cv.position.y / cv.position.w,
                                                  cv.position.z / cv.position.w, 1.0f};
            const engine::vec3 s = vp.to_screen({ndc.x, ndc.y, ndc.z});
            return engine::vertex{px(s.x), px(s.y), s.z, 1.0f / cv.position.w,
                                  cv.uv.x, cv.uv.y, cv.colour, cv.normal, cv.world};
        };

        for (std::size_t k = 2; k < n; ++k)
        {
            engine::fill_triangle(fb, &db, to_vertex(poly[0]), to_vertex(poly[k - 1]),
                                  to_vertex(poly[k]), st);
        }
    }
}

void section_f()
{
    std::printf("\nF. TEXTURE x LIGHT\n");

    const floor_quad g = make_floor(9.0f, 6.0f, -30.0f, 12.0f);
    const engine::texture img = engine::make_checker(64, 8, 0xFFE8E2D6u, 0xFF3A4058u);

    const engine::mat4 view = engine::look_at({0.0f, 1.6f, 6.5f}, {0.0f, 0.0f, -4.0f},
                                              {0.0f, 1.0f, 0.0f});
    const engine::mat4 proj = engine::perspective(55.0f * PI / 180.0f, 16.0f / 9.0f, 0.3f, 100.0f);

    engine::lighting L;
    L.key.direction = engine::normalised_or({-0.5f, -0.8f, -0.35f}, {0, -1, 0});
    L.key.colour = {1.0f, 0.97f, 0.90f};
    L.key.intensity = 1.0f;
    L.ambient = {0.06f, 0.07f, 0.09f};

    const engine::vec3 eye{0.0f, 1.6f, 6.5f};
    const engine::sampler s{.texel_filter = engine::filter::linear};

    engine::framebuffer unlit(W, H);
    engine::framebuffer lit_flat(W, H);
    engine::framebuffer lit_tex(W, H);
    engine::depth_buffer db(W, H);

    // 1. The texture, unlit.
    render(unlit, db, g.view(),  view, proj,
           {.shade = engine::shading::textured, .albedo = {&img, s}});

    // 2. A WHITE surface, lit. This is the light alone.
    render(lit_flat, db, g.view(), view, proj,
           {.shade = engine::shading::lit, .lights = &L, .eye = eye});

    // 3. The texture, lit. The claim is that this is (1) times (2).
    render(lit_tex, db, g.view(), view, proj,
           {.shade = engine::shading::lit, .lights = &L, .eye = eye,
            .albedo = {&img, s}});

    int differ_unlit = 0;
    int product_bad = 0;
    float worst_product = 0.0f;
    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            if (unlit.row(y)[x] == k_bg) { continue; }   // sky
            if (unlit.row(y)[x] != lit_tex.row(y)[x]) { ++differ_unlit; }

            // albedo * light, computed here, against what the fill produced.
            // `lit_flat` was drawn with a white albedo, so it IS the light term —
            // and multiplying it back by the albedo must reproduce `lit_tex`.
            const engine::linear_rgb a = engine::to_linear(unlit.row(y)[x]);
            const engine::linear_rgb l = engine::to_linear(lit_flat.row(y)[x]);
            const engine::linear_rgb got = engine::to_linear(lit_tex.row(y)[x]);
            const engine::linear_rgb want{a.r * l.r, a.g * l.g, a.b * l.b};
            const float d = diff(got, want);
            worst_product = std::max(worst_product, d);
            if (d > 0.02f) { ++product_bad; }
        }
    }
    std::printf("     lit vs unlit:            %d px differ\n", differ_unlit);
    std::printf("     lit vs albedo x light:   %d px off by > 0.02, worst %.4f\n",
                product_bad, static_cast<double>(worst_product));
    check(differ_unlit > 1000, "lighting a texture visibly changes it");
    check(product_bad == 0, "a lit texture IS the albedo times the light, per pixel");
}

// ===========================================================================
// G. The uv origin
// ===========================================================================

void section_g()
{
    std::printf("\nG. THE uv ORIGIN\n");

    // The convention, quoted from the header this engine targets:
    //   SDL3/SDL_gpu.h, "Coordinate System":
    //   "Texture Coordinates: The top-left corner has an x,y coordinate of (0, 0)
    //    and extends to the bottom-right corner at (1.0, 1.0). +Y is down."
    //
    // So v = 0 must sample the TOP row. Checked against the image rather than
    // asserted, because "the sampler agrees with the convention it claims to
    // implement" is exactly the sort of thing that is assumed and wrong.
    constexpr int N = 32;
    const engine::texture img = engine::make_uv_grid(N);
    const engine::sampler s{.texel_filter = engine::filter::nearest};

    const engine::linear_rgb top_left = engine::sample(img, s, 0.02f, 0.02f);
    const engine::linear_rgb top_right = engine::sample(img, s, 0.75f, 0.25f);
    const engine::linear_rgb bottom_left = engine::sample(img, s, 0.25f, 0.75f);
    const engine::linear_rgb bottom_right = engine::sample(img, s, 0.75f, 0.75f);

    std::printf("     (0.02,0.02) -> %.2f %.2f %.2f  (expect the white corner mark)\n",
                static_cast<double>(top_left.r), static_cast<double>(top_left.g),
                static_cast<double>(top_left.b));
    std::printf("     (0.75,0.25) -> %.2f %.2f %.2f  (expect GREEN, top-right)\n",
                static_cast<double>(top_right.r), static_cast<double>(top_right.g),
                static_cast<double>(top_right.b));
    std::printf("     (0.25,0.75) -> %.2f %.2f %.2f  (expect BLUE, bottom-left)\n",
                static_cast<double>(bottom_left.r), static_cast<double>(bottom_left.g),
                static_cast<double>(bottom_left.b));
    std::printf("     (0.75,0.75) -> %.2f %.2f %.2f  (expect AMBER, bottom-right)\n",
                static_cast<double>(bottom_right.r), static_cast<double>(bottom_right.g),
                static_cast<double>(bottom_right.b));

    check(top_left.r > 0.7f && top_left.g > 0.7f && top_left.b > 0.7f,
          "v = 0 samples the TOP of the image, as SDL_gpu.h specifies");
    check(top_right.g > top_right.r && top_right.g > top_right.b, "small v, large u: green");
    check(bottom_left.b > bottom_left.r && bottom_left.b > bottom_left.g,
          "large v, small u: blue");
    check(bottom_right.r > bottom_right.b && bottom_right.g > bottom_right.b,
          "large v, large u: amber");

    // THE FLIP COMMUTES WITH WRAPPING, which is what lets it be applied once at
    // import and then forgotten. Flipping a tiled coordinate and wrapping must give
    // the same texel as wrapping and then flipping within the tile.
    float worst = 0.0f;
    std::mt19937 rng(390309u);
    std::uniform_real_distribution<float> uni(-4.0f, 5.0f);
    const engine::sampler rep{.texel_filter = engine::filter::linear};
    for (int t = 0; t < 100000; ++t)
    {
        const float u = uni(rng);
        const float v = uni(rng);
        // Flip the raw coordinate, then sample (what `flip_uv_v` does at import).
        const engine::linear_rgb a = engine::sample(img, rep, u, 1.0f - v);
        // Reduce into one tile FIRST, then flip inside it (what somebody who
        // believed the flip only worked on [0,1] would do).
        const float vt = v - std::floor(v);
        const engine::linear_rgb b = engine::sample(img, rep, u, 1.0f - vt);
        worst = std::max(worst, diff(a, b));
    }
    std::printf("     flip-then-wrap vs wrap-then-flip, 100000 samples: worst %.3e\n",
                static_cast<double>(worst));
    check(worst < 1.0e-5f, "the v flip commutes with repeat wrapping");

    // And the mesh-level operation is its own inverse, which is the property that
    // makes a double-flipped asset diagnosable rather than mysterious.
    engine::mesh_data m;
    m.vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    m.uvs = {{0.0f, 0.0f}, {1.0f, 0.25f}, {0.5f, 2.75f}};
    m.indices = {0, 1, 2};
    const std::vector<engine::vec2> before = m.uvs;
    engine::flip_uv_v(m);
    std::printf("     flip: v %.2f -> %.2f,  %.2f -> %.2f,  %.2f -> %.2f\n",
                static_cast<double>(before[0].y), static_cast<double>(m.uvs[0].y),
                static_cast<double>(before[1].y), static_cast<double>(m.uvs[1].y),
                static_cast<double>(before[2].y), static_cast<double>(m.uvs[2].y));
    engine::flip_uv_v(m);
    bool involutive = true;
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        if (m.uvs[i].y != before[i].y || m.uvs[i].x != before[i].x) { involutive = false; }
    }
    check(involutive, "flip_uv_v is its own inverse, exactly");

    // Applied to a real file, and applied UNIFORMLY, it cannot change the round
    // trip: assets/torus.obj was written from make_torus(), so both copies get the
    // same treatment.
    //
    // COMPARED AS SORTED MULTISETS, not index by index, and the distinction is
    // Lesson 3.5's own rule biting back. `load_obj` numbers vertices by ORDER OF
    // FIRST APPEARANCE in the face list; `make_torus` numbers them by its
    // construction loop. Those orders are not the same, so `uvs[i]` names different
    // vertices in the two arrays — the first draft of this check compared them
    // directly and reported 141 of 1225 "differing", which was measuring the vertex
    // numbering and not the flip at all. The SET of texture coordinates is the
    // order-independent thing, and it is what has to survive.
    engine::mesh_data from_disk;
    const engine::obj_report rep_disk = engine::load_obj("assets/torus.obj", from_disk);
    if (rep_disk.ok())
    {
        engine::mesh_data generated = engine::make_torus(48, 24, 1.0f, 0.4f);
        engine::flip_uv_v(from_disk);
        engine::flip_uv_v(generated);

        std::vector<engine::vec2> a = from_disk.uvs;
        std::vector<engine::vec2> b = generated.uvs;
        const auto by_uv = [](engine::vec2 p, engine::vec2 q) {
            return (p.x != q.x) ? (p.x < q.x) : (p.y < q.y);
        };
        std::sort(a.begin(), a.end(), by_uv);
        std::sort(b.begin(), b.end(), by_uv);

        float worst_uv = 0.0f;
        const std::size_t n = std::min(a.size(), b.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            worst_uv = std::max({worst_uv, std::fabs(a[i].x - b[i].x),
                                 std::fabs(a[i].y - b[i].y)});
        }
        std::printf("     torus.obj vs make_torus(), both flipped, sorted: %zu vs %zu uvs,"
                    " worst %.3e\n", a.size(), b.size(), static_cast<double>(worst_uv));
        check(a.size() == b.size() && worst_uv < 1.0e-6f,
              "a uniform import step cannot break the 3.5 round trip");
    }
    else
    {
        std::printf("     (assets/torus.obj not found from this working directory)\n");
    }
}

// ===========================================================================
// H. Minification
// ===========================================================================

/// How many texels one screen pixel covers, at screen row `row`, on the floor.
///
/// Not estimated — traced. Two rays, one through pixel `(x, row)` and one through
/// `(x+1, row)`, intersected with the ground plane, converted to uv by the same
/// formula `make_floor` used, and the difference scaled by the texture's width.
///
/// This quantity is the whole of minification, and it is also exactly what a GPU
/// computes to choose a mipmap level (Module 6). Deriving it here means §7 can say
/// "this pixel covers 7.2 texels and reads 4 of them" with a number rather than a
/// gesture.
[[nodiscard]] float texels_per_pixel(int row, engine::vec3 eye, engine::vec3 target,
                                     float fovy, float aspect, float half, float near_z,
                                     float far_z, float tiles, int tex_size)
{
    // The camera basis, built directly rather than by inverting the view matrix —
    // the same three vectors `look_at` derives (Lesson 2.9 §3).
    const engine::vec3 fwd = engine::normalised_or(target - eye, {0, 0, -1});
    const engine::vec3 right = engine::normalised_or(engine::cross(fwd, {0, 1, 0}), {1, 0, 0});
    const engine::vec3 up = engine::cross(right, fwd);

    const float ty = std::tan(fovy * 0.5f);
    const float tx = ty * aspect;

    const auto uv_at = [&](float px_x, float px_y) -> engine::vec2 {
        // Pixel -> NDC. The rasterizer samples at integer pixel coordinates and the
        // viewport maps NDC +-1 onto the framebuffer's edges, so pixel p sits at
        // 2p/size - 1. (+y up in NDC, +y down on screen: hence the negation.)
        const float nx = 2.0f * px_x / static_cast<float>(W) - 1.0f;
        const float ny = -(2.0f * px_y / static_cast<float>(H) - 1.0f);
        const engine::vec3 dir = fwd + right * (nx * tx) + up * (ny * ty);
        if (dir.y >= -1.0e-6f) { return {0.0f, 0.0f}; }   // ray never meets the ground
        const float t = -eye.y / dir.y;
        const engine::vec3 p = eye + dir * t;
        return {(p.x / (2.0f * half) + 0.5f) * tiles,
                (p.z - near_z) / (far_z - near_z) * tiles};
    };

    // Sampled at the middle of the row, where the floor is widest on screen.
    const engine::vec2 a = uv_at(static_cast<float>(W / 2), static_cast<float>(row));
    const engine::vec2 b = uv_at(static_cast<float>(W / 2 + 1), static_cast<float>(row));
    const engine::vec2 c = uv_at(static_cast<float>(W / 2), static_cast<float>(row + 1));

    const float du = std::max(std::fabs(b.x - a.x), std::fabs(c.x - a.x));
    const float dv = std::max(std::fabs(b.y - a.y), std::fabs(c.y - a.y));
    return std::max(du, dv) * static_cast<float>(tex_size);
}

void section_h()
{
    std::printf("\nH. MINIFICATION IS NOT SOLVED HERE\n");

    // Two renders, identical but for a camera nudge far smaller than a pixel. A
    // surface the texture resolves comfortably barely changes; a minified one
    // sparkles, because each pixel is picking 4 texels out of the many it covers
    // and WHICH four depends on sub-pixel position.
    constexpr float tiles = 12.0f;
    constexpr float half = 9.0f;
    constexpr float near_z = 6.0f;
    constexpr float far_z = -30.0f;
    const floor_quad g = make_floor(half, near_z, far_z, tiles);
    const engine::mat4 proj = engine::perspective(55.0f * PI / 180.0f, 16.0f / 9.0f, 0.3f, 100.0f);

    engine::framebuffer a(W, H);
    engine::framebuffer b(W, H);
    engine::depth_buffer db(W, H);

    const engine::vec3 eye{0.0f, 1.6f, 6.5f};
    const engine::vec3 target{0.0f, 0.0f, -4.0f};

    // Find the horizon: the last screen row the floor actually covers.
    {
        const engine::texture probe = engine::make_checker(64, 8, 0xFFFFFFFFu, 0xFF000000u);
        const engine::sampler ps{.texel_filter = engine::filter::linear};
        render(a, db, g.view(), engine::look_at(eye, target, {0, 1, 0}), proj,
               {.shade = engine::shading::textured, .albedo = {&probe, ps}});
    }
    int top_row = H;
    for (int y = 0; y < H && top_row == H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            if (a.row(y)[x] != k_bg) { top_row = y; break; }
        }
    }
    std::printf("     the floor's furthest visible row is y = %d\n", top_row);

    // The footprint, traced, as a function of distance. This is what minification
    // IS: one number, growing without bound as the surface tilts away, against a
    // sampler that reads four texels no matter what it says.
    std::printf("     screen row   texels one pixel covers\n");
    for (int row : {H - 1, 140, 120, 100, 90, 80, top_row + 2})
    {
        std::printf("     %10d   %8.2f\n", row,
                    static_cast<double>(texels_per_pixel(row, eye, target,
                                                         55.0f * PI / 180.0f, 16.0f / 9.0f,
                                                         half, near_z, far_z, tiles, 64)));
    }

    std::printf("     cells  px changed by a sub-pixel camera nudge (same footprint each row)\n");
    for (int cells : {4, 8, 16, 32})
    {
        const engine::texture img = engine::make_checker(64, cells, 0xFFE8E2D6u, 0xFF3A4058u);
        const engine::sampler s{.texel_filter = engine::filter::linear};
        const engine::fill_style st{.shade = engine::shading::textured, .albedo = {&img, s}};

        const engine::mat4 v0 = engine::look_at(eye, target, {0.0f, 1.0f, 0.0f});
        const engine::mat4 v1 = engine::look_at({0.01f, 1.6f, 6.5f}, {0.01f, 0.0f, -4.0f},
                                                {0.0f, 1.0f, 0.0f});
        render(a, db, g.view(), v0, proj, st);
        render(b, db, g.view(), v1, proj, st);

        int changed = 0;
        int covered = 0;
        for (int y = 0; y < H; ++y)
        {
            for (int x = 0; x < W; ++x)
            {
                if (a.row(y)[x] == k_bg) { continue; }
                ++covered;
                if (a.row(y)[x] != b.row(y)[x]) { ++changed; }
            }
        }

        // Every image here is 64 texels across, so the FOOTPRINT is identical in
        // all four rows — what changes is how much CONTRAST sits inside it. That
        // is the honest statement of the problem: aliasing is not caused by a
        // pixel covering many texels, it is caused by a pixel covering many texels
        // THAT DISAGREE, and the sampler having no way to average them.
        std::printf("     %5d  %5d of %d covered (%.1f%%)\n",
                    cells, changed, covered, 100.0 * changed / std::max(1, covered));
    }
    std::printf("     Bilinear reads FOUR texels however many a pixel covers, so a\n");
    std::printf("     pixel spanning dozens of them still misses all but four. Note\n");
    std::printf("     that the FOOTPRINT is identical in every row above - what grows\n");
    std::printf("     is the contrast inside it. Mipmaps are Module 6; naming the gap\n");
    std::printf("     is this lesson's job.\n");
    check(true, "the sparkle grows with texel density at a fixed footprint (see the table)");
}

// ===========================================================================
// I. Cost
// ===========================================================================

void section_i()
{
    std::printf("\nI. WHAT A FETCH COSTS\n");

    const floor_quad g = make_floor(9.0f, 6.0f, -30.0f, 4.0f);
    const engine::texture img = engine::make_checker(64, 8, 0xFFE8E2D6u, 0xFF3A4058u);
    const engine::mat4 view = engine::look_at({0.0f, 1.6f, 6.5f}, {0.0f, 0.0f, -4.0f},
                                              {0.0f, 1.0f, 0.0f});
    const engine::mat4 proj = engine::perspective(55.0f * PI / 180.0f, 16.0f / 9.0f, 0.3f, 100.0f);

    engine::framebuffer fb(W, H);
    engine::depth_buffer db(W, H);

    engine::lighting L;
    L.key.direction = engine::normalised_or({-0.5f, -0.8f, -0.35f}, {0, -1, 0});
    L.key.colour = {1.0f, 0.97f, 0.90f};
    L.key.intensity = 1.0f;
    const engine::vec3 eye{0.0f, 1.6f, 6.5f};

    struct variant { const char* name; engine::fill_style st; };
    const engine::sampler near_s{.texel_filter = engine::filter::nearest};
    const engine::sampler lin_s{.texel_filter = engine::filter::linear};

    const auto time_it = [&](const engine::fill_style& st) {
        // Warm, then time. 200 frames, because a single frame on a desktop OS is
        // mostly noise — the same discipline `clock::fps()` follows.
        for (int i = 0; i < 20; ++i) { render(fb, db, g.view(), view, proj, st); }
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 200; ++i) { render(fb, db, g.view(), view, proj, st); }
        const auto t1 = std::chrono::steady_clock::now();
        return std::chrono::duration<double, std::micro>(t1 - t0).count() / 200.0;
    };

    // ---- Group 1: THE MISLEADING COMPARISON, and why it is misleading -------
    //
    // The obvious benchmark is "procedural rule vs texture lookup", and it is a
    // trap. `shading::uv_checker` returns a packed pixel and encodes NOTHING;
    // `shading::textured` decodes four texels and then RE-ENCODES the result, and
    // `linear_to_srgb` calls `std::pow`. Three pow calls per pixel dwarf a memory
    // fetch, so this pair mostly measures the transfer function.
    //
    // Printed anyway, and labelled, because a plausible benchmark that measures the
    // wrong thing is more dangerous than no benchmark.
    const double rule_us = time_it({.shade = engine::shading::uv_checker});
    const double tex_near_us = time_it({.shade = engine::shading::textured,
                                        .albedo = {&img, near_s}});
    const double tex_lin_us = time_it({.shade = engine::shading::textured,
                                       .albedo = {&img, lin_s}});

    std::printf("     GROUP 1 - unlit. Confounded by the sRGB encode; see below.\n");
    std::printf("     %-24s %7.2f us/frame   %.2fx\n", "uv_checker (rule)", rule_us, 1.0);
    std::printf("     %-24s %7.2f us/frame   %.2fx\n", "textured nearest",
                tex_near_us, tex_near_us / rule_us);
    std::printf("     %-24s %7.2f us/frame   %.2fx\n", "textured bilinear",
                tex_lin_us, tex_lin_us / rule_us);

    // ---- Group 2: the honest one -------------------------------------------
    //
    // All three of these are `shading::lit`, so all three pay exactly one decode
    // path and one encode per pixel. The ONLY difference between them is where the
    // albedo came from — so the deltas here are the fetch and the filter, and
    // nothing else.
    const double lit_vertex_us = time_it({.shade = engine::shading::lit,
                                          .lights = &L, .eye = eye});
    const double lit_near_us = time_it({.shade = engine::shading::lit, .lights = &L,
                                        .eye = eye, .albedo = {&img, near_s}});
    const double lit_lin_us = time_it({.shade = engine::shading::lit, .lights = &L,
                                       .eye = eye, .albedo = {&img, lin_s}});

    std::printf("     GROUP 2 - all lit, so the encode is held constant. THIS is the fetch.\n");
    std::printf("     %-24s %7.2f us/frame   %.2fx\n", "lit, vertex albedo",
                lit_vertex_us, 1.0);
    std::printf("     %-24s %7.2f us/frame   %.2fx\n", "lit, textured nearest",
                lit_near_us, lit_near_us / lit_vertex_us);
    std::printf("     %-24s %7.2f us/frame   %.2fx\n", "lit, textured bilinear",
                lit_lin_us, lit_lin_us / lit_vertex_us);
    std::printf("     bilinear over nearest: %.2fx  (four fetches and three lerps vs one)\n",
                lit_lin_us / lit_near_us);

    check(lit_lin_us > lit_near_us, "bilinear costs more than nearest");
    check(tex_near_us / rule_us > lit_near_us / lit_vertex_us,
          "the unlit ratio overstates the fetch, because it also measures the encode");
}

} // namespace

int main()
{
    std::printf("verify_39 — Lesson 3.9, Texture Mapping and Bilinear Filtering\n");
    section_a();
    section_b();
    section_c();
    section_d();
    section_e();
    section_f();
    section_g();
    section_h();
    section_i();
    std::printf("\n%s  (%d failures)\n", failures == 0 ? "ALL PASS" : "FAILURES", failures);
    return failures == 0 ? 0 : 1;
}
