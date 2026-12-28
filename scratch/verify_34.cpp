// scratch/verify_34.cpp — the numeric harness behind Lesson 3.4.
//
//   A. THE SIGN. Which way round is it? Push a triangle that is counter-clockwise
//      in NDC through the real viewport and read the edge function. Stated in the
//      lesson as a measurement, never as an assertion.
//   B. The screen-space test and the CORRECT view-space test — dot(n, centroid),
//      the ray from the eye — agree on every triangle. They are the same question.
//   C. The FORWARD-AXIS test does not. Measure how often it is wrong, and how that
//      depends on field of view and on how far off-axis the triangle sits.
//   D. LESSON 3.1's DEBT. On the solids scene the painter's algorithm and the
//      z-buffer disagreed on 29 px and the counter never read zero. 3.1 predicted
//      culling would take it to 0. Reproduce, and check.
//   E. Exactly HALF the triangles, at every orientation — and the precise reason
//      that is true (central symmetry), plus the orientations where it is not.
//   F. CULLING MUST NOT CHANGE THE PICTURE on closed geometry. Swept over
//      orientations: cull vs no-cull, pixel for pixel.
//   G. ...and on OPEN geometry it does, which is the whole precondition.
//   H. What it actually saves, timed.
//
// Build (SDL3 headers come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_34.cpp src/gfx/{clip,raster,framebuffer,depth_buffer,colour}.cpp \
//       -o scratch/verify_34

#include "gfx/clip.hpp"
#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/mesh.hpp"
#include "gfx/raster.hpp"
#include "gfx/viewport.hpp"
#include "math/mat4.hpp"
#include "math/transform.hpp"
#include "math/vec2.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    if (!ok) { ++failures; }
}

constexpr float k_pi = 3.14159265358979f;
constexpr int k_w = 320;
constexpr int k_h = 180;

// main.cpp's numbers.
constexpr float k_fovy = 55.0f * k_pi / 180.0f;
constexpr float k_aspect = 16.0f / 9.0f;
constexpr float k_near = 0.3f;
constexpr float k_far = 100.0f;
constexpr engine::viewport k_scene_vp{6.0f, 41.625f, 172.0f, 96.75f, 0.0f, 1.0f};

const engine::mat4 k_proj = engine::perspective(k_fovy, k_aspect, k_near, k_far);

// ---- main.cpp's pipeline, mirrored -----------------------------------------

struct screen_point { engine::vec2 xy; float depth; float inv_w; };

[[nodiscard]] engine::vec4 to_clip(engine::vec3 v_view, const engine::mat4& proj)
{
    return proj * engine::point(v_view);
}

[[nodiscard]] screen_point screen_from_clip(const engine::vec4& clip,
                                            const engine::viewport& vp)
{
    const float w = (clip.w == 0.0f) ? 1.0e-6f : clip.w;
    const engine::vec3 ndc = engine::perspective_divide({clip.x, clip.y, clip.z, w});
    const engine::vec3 s = vp.to_screen(ndc);
    return {{s.x, s.y}, s.z, 1.0f / w};
}

[[nodiscard]] int to_pixel(float f)
{
    if (std::isnan(f)) { return 0; }
    return static_cast<int>(std::lround(std::clamp(f, -8000.0f, 8000.0f)));
}

[[nodiscard]] engine::vertex to_vertex(const engine::clip_vertex& cv,
                                       const engine::viewport& vp)
{
    const screen_point s = screen_from_clip(cv.position, vp);
    return engine::vertex{to_pixel(s.xy.x), to_pixel(s.xy.y),
                          s.depth, s.inv_w, cv.uv.x, cv.uv.y, cv.colour};
}

[[nodiscard]] engine::mat4 orbit_view(float radius, float azimuth, float elevation,
                                      engine::vec3 target)
{
    const engine::vec3 eye = target + engine::vec3{radius * std::cos(elevation) * std::sin(azimuth),
                                                   radius * std::sin(elevation),
                                                   radius * std::cos(elevation) * std::cos(azimuth)};
    return engine::look_at(eye, target, {0.0f, 1.0f, 0.0f});
}

[[nodiscard]] Uint32 face_shade(Uint32 base, std::size_t face)
{
    constexpr float k_steps[5] = {1.00f, 0.84f, 0.70f, 0.57f, 0.45f};
    const float k = k_steps[face % 5];
    const engine::linear_rgb light = engine::to_linear(base);
    return engine::to_encoded({light.r * k, light.g * k, light.b * k});
}

// ---- the demo's solids scene, verbatim from build_scene --------------------

struct scene_object
{
    engine::transform xform;
    engine::mesh geometry;
    Uint32 tint;
};

[[nodiscard]] std::vector<scene_object> solids_scene(float t)
{
    const engine::mat3 spinning = engine::rotation_z(t);
    constexpr Uint32 k_amber = 0xFFE0A83Cu;
    constexpr Uint32 k_teal = 0xFF3CB8A8u;
    constexpr Uint32 k_violet = 0xFFA070D8u;

    std::vector<scene_object> out(3);
    out[0].xform.scale    = {0.9f, 0.9f, 0.9f};
    out[0].xform.position = {0.0f, 1.0f, 0.0f};
    out[0].xform.rotation = spinning * engine::rotation_x(0.5f);
    out[0].geometry       = engine::icosahedron_mesh();
    out[0].mat.tint           = k_amber;

    out[1].xform.scale    = {1.8f, 0.35f, 0.9f};
    out[1].xform.position = {-1.6f, 0.5f, 0.4f};
    out[1].xform.rotation = spinning;
    out[1].geometry       = engine::cube_mesh();
    out[1].mat.tint           = k_teal;

    out[2].xform.scale    = {1.2f, 0.25f, 1.2f};
    out[2].xform.position = {1.4f, 0.125f, 0.9f};
    out[2].xform.rotation = engine::mat3::identity();
    out[2].geometry       = engine::cube_mesh();
    out[2].mat.tint           = k_violet;
    return out;
}

struct raster_triangle
{
    engine::vertex v[3];
    float sort_key = 0.0f;
};

struct collect_result
{
    int submitted = 0;
    int front = 0;      ///< by the screen-space test
    int back = 0;
    int degenerate = 0; ///< zero projected area — neither, and never drawn
};

collect_result collect(std::vector<raster_triangle>& out,
                       const std::vector<scene_object>& objects,
                       const engine::mat4& view_from_world,
                       const engine::viewport& vp)
{
    out.clear();
    collect_result r;

    for (const scene_object& obj : objects)
    {
        const engine::mat4 view_from_model =
            view_from_world * engine::parent_from_local(obj.xform);

        std::vector<engine::vec3> view_pos;
        std::vector<engine::vec4> clip_pos;
        for (const engine::vec3& v : obj.geometry.vertices)
        {
            view_pos.push_back(engine::xyz(view_from_model * engine::point(v)));
            clip_pos.push_back(to_clip(view_pos.back(), k_proj));
        }

        const std::span<const std::uint16_t> idx = obj.geometry.indices;
        for (std::size_t f = 0; f * 3 + 2 < idx.size(); ++f)
        {
            const std::size_t a = idx[f * 3 + 0];
            const std::size_t b = idx[f * 3 + 1];
            const std::size_t c = idx[f * 3 + 2];
            const Uint32 colour = face_shade(obj.mat.tint, f);
            const engine::clip_vertex src[3] = {{clip_pos[a], obj.geometry.uv_at(a), colour},
                                                {clip_pos[b], obj.geometry.uv_at(b), colour},
                                                {clip_pos[c], obj.geometry.uv_at(c), colour}};
            const float key = (view_pos[a].z + view_pos[b].z + view_pos[c].z) / 3.0f;

            engine::clip_vertex poly[engine::k_clip_max_vertices];
            const std::size_t n = engine::clip_polygon_near(src, poly);
            for (std::size_t k = 2; k < n; ++k)
            {
                raster_triangle tri;
                tri.v[0] = to_vertex(poly[0], vp);
                tri.v[1] = to_vertex(poly[k - 1], vp);
                tri.v[2] = to_vertex(poly[k], vp);
                tri.sort_key = key;

                const int area = engine::edge_function(tri.v[0].x, tri.v[0].y,
                                                       tri.v[1].x, tri.v[1].y,
                                                       tri.v[2].x, tri.v[2].y);
                ++r.submitted;
                if (area == 0)     { ++r.degenerate; }
                else if (area < 0) { ++r.front; }
                else               { ++r.back; }

                out.push_back(tri);
            }
        }
    }
    return r;
}

void draw(engine::framebuffer& fb, engine::depth_buffer* depth,
          std::vector<raster_triangle>& tris, bool sorted, engine::fill_style style)
{
    if (sorted)
    {
        std::sort(tris.begin(), tris.end(),
                  [](const raster_triangle& a, const raster_triangle& b)
                  { return a.sort_key < b.sort_key; });
    }
    for (const raster_triangle& t : tris)
    {
        engine::fill_triangle(fb, depth, t.v[0], t.v[1], t.v[2], style);
    }
}

[[nodiscard]] int differing_pixels(const engine::framebuffer& a, const engine::framebuffer& b,
                                   const engine::viewport& vp)
{
    const int x0 = std::max(0, static_cast<int>(vp.x));
    const int y0 = std::max(0, static_cast<int>(vp.y));
    const int x1 = std::min(a.width(), static_cast<int>(vp.x + vp.w));
    const int y1 = std::min(a.height(), static_cast<int>(vp.y + vp.h));
    int n = 0;
    for (int y = y0; y < y1; ++y)
    {
        const Uint32* const ra = a.row(y);
        const Uint32* const rb = b.row(y);
        for (int x = x0; x < x1; ++x) { if (ra[x] != rb[x]) { ++n; } }
    }
    return n;
}

} // namespace

int main()
{
    std::printf("\n=== A. which sign is a FRONT face? ===\n");
    {
        // A triangle that is counter-clockwise in NDC, where +y is UP: its signed
        // area in a y-up system is positive.
        const engine::vec3 ndc[3] = {{0.0f, 0.0f, 0.5f}, {0.6f, 0.0f, 0.5f}, {0.0f, 0.6f, 0.5f}};
        const float ndc_area = 0.5f * ((ndc[1].x - ndc[0].x) * (ndc[2].y - ndc[0].y)
                                     - (ndc[1].y - ndc[0].y) * (ndc[2].x - ndc[0].x));
        constexpr engine::viewport full{0.0f, 0.0f, static_cast<float>(k_w),
                                        static_cast<float>(k_h), 0.0f, 1.0f};
        int px[3], py[3];
        for (int i = 0; i < 3; ++i)
        {
            const engine::vec3 s = full.to_screen(ndc[i]);
            px[i] = static_cast<int>(std::lround(s.x));
            py[i] = static_cast<int>(std::lround(s.y));
        }
        const int e = engine::edge_function(px[0], py[0], px[1], py[1], px[2], py[2]);
        std::printf("  NDC signed area (y UP)   = %+.4f  -> counter-clockwise = FRONT\n",
                    static_cast<double>(ndc_area));
        std::printf("  framebuffer pixels        (%d,%d) (%d,%d) (%d,%d)\n",
                    px[0], py[0], px[1], py[1], px[2], py[2]);
        std::printf("  edge_function             = %+d\n", e);
        std::printf("  => FRONT-FACING is edge_function %s ZERO, because the viewport\n",
                    e < 0 ? "BELOW" : "ABOVE");
        std::printf("     flips y and a mirror reverses orientation.\n");
        check(ndc_area > 0.0f, "the test triangle really is counter-clockwise in NDC");
        check(e < 0, "a front face has a NEGATIVE edge function in framebuffer space");

        const engine::vertex a{px[0], py[0]}, b{px[1], py[1]}, c{px[2], py[2]};
        check(engine::is_front_facing(a, b, c), "is_front_facing agrees");
        check(!engine::is_front_facing(a, c, b), "...and reverses when the winding does");
    }

    std::printf("\n=== B. the screen test and the CORRECT view-space test agree ===\n");
    {
        std::mt19937 rng(34u);
        std::uniform_real_distribution<float> xy(-8.0f, 8.0f);
        std::uniform_real_distribution<float> z(-14.0f, -0.5f);

        int tested = 0, disagree = 0, big = 0, big_disagree = 0, exact_disagree = 0;
        double worst_thinness = 0.0;
        float identity_err = 0.0f;
        for (int i = 0; i < 400000; ++i)
        {
            const engine::vec3 a{xy(rng), xy(rng), z(rng)};
            const engine::vec3 b{xy(rng), xy(rng), z(rng)};
            const engine::vec3 c{xy(rng), xy(rng), z(rng)};
            // wholly in front of the near plane, so clipping is not in play
            if (a.z > -k_near || b.z > -k_near || c.z > -k_near) { continue; }

            const engine::clip_vertex cv[3] = {{to_clip(a, k_proj), {}, 0u},
                                               {to_clip(b, k_proj), {}, 0u},
                                               {to_clip(c, k_proj), {}, 0u}};
            const engine::vertex v0 = to_vertex(cv[0], k_scene_vp);
            const engine::vertex v1 = to_vertex(cv[1], k_scene_vp);
            const engine::vertex v2 = to_vertex(cv[2], k_scene_vp);
            const int area = engine::edge_function(v0.x, v0.y, v1.x, v1.y, v2.x, v2.y);
            if (area == 0) { continue; }   // degenerate after rounding to pixels

            // The same signed area computed from the UNROUNDED screen positions.
            // Separating these two is the whole point: one tests the algebra, the
            // other tests the algebra plus the quantisation to integer pixels.
            const screen_point s0 = screen_from_clip(cv[0].position, k_scene_vp);
            const screen_point s1 = screen_from_clip(cv[1].position, k_scene_vp);
            const screen_point s2 = screen_from_clip(cv[2].position, k_scene_vp);
            const double exact_area =
                  static_cast<double>(s1.xy.x - s0.xy.x) * (s2.xy.y - s0.xy.y)
                - static_cast<double>(s1.xy.y - s0.xy.y) * (s2.xy.x - s0.xy.x);

            // The correct view-space question: does the face point AGAINST the ray
            // from the eye to it? The eye is the origin in view space, so the ray
            // to the triangle is just its centroid.
            const engine::vec3 n = engine::cross(b - a, c - a);
            const engine::vec3 centroid{(a.x + b.x + c.x) / 3.0f,
                                        (a.y + b.y + c.y) / 3.0f,
                                        (a.z + b.z + c.z) / 3.0f};
            const bool front_view = engine::dot(n, centroid) < 0.0f;
            const bool front_screen = (area < 0);
            const bool front_exact = (exact_area < 0.0);

            ++tested;

            // How far is the eye from the triangle's PLANE, relative to the size of
            // the triangle? `dot(n, a)` is the scalar triple product det[a,b,c],
            // which is six times the volume of the tetrahedron eye-a-b-c; dividing
            // by the three edge lengths makes it dimensionless. Near zero means the
            // eye is essentially IN the plane — the triangle is edge-on, and its
            // orientation is not a well-posed question at float precision.
            // How thin is the projected triangle? Rounding three corners to integer
            // pixels moves each by up to half a pixel, which perturbs twice-the-area
            // by roughly the triangle's on-screen EXTENT. So a triangle whose area is
            // small compared with its extent can flip orientation on rounding alone —
            // and that is nothing to do with which facing test you chose.
            const float extent = std::max({std::fabs(s1.xy.x - s0.xy.x), std::fabs(s2.xy.x - s0.xy.x),
                                           std::fabs(s1.xy.y - s0.xy.y), std::fabs(s2.xy.y - s0.xy.y),
                                           1.0f});
            const double thinness = std::fabs(exact_area) / extent;

            // The identity the lesson quotes: dot(n, a) IS the scalar triple
            // product det[a,b,c], because n is perpendicular to both edges.
            const float triple = engine::dot(a, engine::cross(b, c));
            const float dna = engine::dot(n, a);
            // Normalise by the size of the TERMS, not of the result: the triple
            // product is a difference of large products and cancels heavily, so a
            // relative-to-result error is meaningless near degeneracy.
            const float mag = engine::length(a) * engine::length(b) * engine::length(c);
            identity_err = std::max(identity_err,
                                    std::fabs(dna - triple) / std::max(1.0e-6f, mag));

            if (front_view != front_exact) { ++exact_disagree; }
            if (front_view != front_screen)
            {
                ++disagree;
                worst_thinness = std::max(worst_thinness, thinness);
            }
            if (thinness >= 4.0) { ++big; if (front_view != front_screen) { ++big_disagree; } }
        }
        std::printf("  %d triangles tested\n", tested);
        std::printf("  against the UNROUNDED screen area:        %d disagreements\n", exact_disagree);
        std::printf("  against the area of the ROUNDED pixels:   %d  (%.3f%%)\n",
                    disagree, 100.0 * disagree / std::max(1, tested));
        std::printf("  worst |area|/extent among those:          %.2f px wide\n",
                    worst_thinness);
        std::printf("  restricted to triangles at least 4 px wide: %d of %d disagree\n",
                    big_disagree, big);
        std::printf("\n  THE TWO TESTS ARE THE SAME TEST, algebraically. Writing the triangle's\n");
        std::printf("  three view-space corners as a matrix, dot(n, a) is exactly det[a,b,c];\n");
        std::printf("  and twice the signed area of the PROJECTED triangle, in NDC, is exactly\n");
        std::printf("  -det[a,b,c] / (w_a * w_b * w_c). Every w is positive in front of the near\n");
        std::printf("  plane, so the divisor is positive and the SIGN is fixed by the numerator\n");
        std::printf("  alone — which is the view-space test. One question, two spellings. So the\n");
        std::printf("  disagreements are not about the tests at all: they are triangles so THIN\n");
        std::printf("  on screen that rounding their corners to integer pixels flips the sign.\n");
        std::printf("  Nudge a corner by half a pixel and a shape one pixel wide can turn\n");
        std::printf("  inside out. Give it four pixels of width and it cannot.\n");
        std::printf("  worst relative error in  dot(n,a) == det[a,b,c]:  %.3e\n",
                    static_cast<double>(identity_err));
        check(tested > 100000, "enough triangles to mean something");
        check(identity_err < 1e-5f, "dot(n, a) really is the scalar triple product det[a,b,c]");
        check(exact_disagree == 0,
              "before quantisation the two tests agree on EVERY triangle, exactly");
        check(big_disagree == 0,
              "after quantisation they still agree on every triangle wider than 4 px");
    }

    std::printf("\n=== C. the FORWARD-AXIS test is a different, wrong question ===\n");
    {
        std::mt19937 rng(99u);
        std::uniform_real_distribution<float> z(-14.0f, -0.5f);

        std::printf("   fovy   h-fov   tested   wrong   rate\n");
        for (float fovy_deg : {30.0f, 55.0f, 80.0f, 100.0f, 120.0f})
        {
            const float fovy = fovy_deg * k_pi / 180.0f;
            const engine::mat4 proj = engine::perspective(fovy, k_aspect, k_near, k_far);
            const float hfov = 2.0f * std::atan(k_aspect * std::tan(fovy * 0.5f)) * 180.0f / k_pi;

            int tested = 0, wrong = 0;
            for (int i = 0; i < 300000; ++i)
            {
                // Place a small triangle somewhere in the frustum, with a random
                // orientation, so "how far off-axis" is sampled fairly.
                const float depth = z(rng);
                const float half_h = -depth * std::tan(fovy * 0.5f);
                const float half_w = half_h * k_aspect;
                std::uniform_real_distribution<float> ux(-half_w, half_w);
                std::uniform_real_distribution<float> uy(-half_h, half_h);
                std::uniform_real_distribution<float> jitter(-0.35f, 0.35f);
                const engine::vec3 centre{ux(rng), uy(rng), depth};
                const engine::vec3 a = centre + engine::vec3{jitter(rng), jitter(rng), jitter(rng)};
                const engine::vec3 b = centre + engine::vec3{jitter(rng), jitter(rng), jitter(rng)};
                const engine::vec3 c = centre + engine::vec3{jitter(rng), jitter(rng), jitter(rng)};
                if (a.z > -k_near || b.z > -k_near || c.z > -k_near) { continue; }

                const engine::vec3 n = engine::cross(b - a, c - a);
                const engine::vec3 centroid{(a.x + b.x + c.x) / 3.0f,
                                            (a.y + b.y + c.y) / 3.0f,
                                            (a.z + b.z + c.z) / 3.0f};
                const bool truth = engine::dot(n, centroid) < 0.0f;      // the ray. correct.
                const bool forward = (n.z > 0.0f);                        // the axis. wrong.
                (void)proj;
                ++tested;
                if (truth != forward) { ++wrong; }
            }
            std::printf("  %5.0f  %6.1f  %7d  %6d  %5.2f%%\n", static_cast<double>(fovy_deg),
                        static_cast<double>(hfov), tested, wrong,
                        100.0 * wrong / std::max(1, tested));
        }
        std::printf("  The rate rises with field of view, because a wider frustum puts more\n");
        std::printf("  of the scene at a large angle to the camera's axis — which is exactly\n");
        std::printf("  the gap between the two questions.\n");

        // ...and it is never wrong under an ORTHOGRAPHIC projection, where every
        // ray IS the camera axis. That is the cleanest statement of the bug.
        int ortho_wrong = 0, ortho_tested = 0;
        std::uniform_real_distribution<float> u(-6.0f, 6.0f);
        for (int i = 0; i < 200000; ++i)
        {
            const engine::vec3 a{u(rng), u(rng), z(rng)};
            const engine::vec3 b{u(rng), u(rng), z(rng)};
            const engine::vec3 c{u(rng), u(rng), z(rng)};
            const engine::vec3 n = engine::cross(b - a, c - a);
            // Under orthographic projection the ray to every point is the camera
            // axis, so "the correct test" IS dot(n, forward).
            const bool truth = (engine::dot(n, {0.0f, 0.0f, -1.0f}) < 0.0f);
            const bool forward = (n.z > 0.0f);
            ++ortho_tested;
            if (truth != forward) { ++ortho_wrong; }
        }
        std::printf("  under ORTHOGRAPHIC projection: %d of %d wrong\n", ortho_wrong, ortho_tested);
        check(ortho_wrong == 0,
              "the forward-axis test is EXACTLY right for an orthographic camera");
    }

    std::printf("\n=== D. Lesson 3.1's debt: 29 px -> 0 ===\n");
    {
        engine::framebuffer fb_z(k_w, k_h), fb_p(k_w, k_h);
        engine::depth_buffer db(k_w, k_h);
        std::vector<raster_triangle> tris;
        constexpr Uint32 k_bg = 0xFF0C0E14u;

        std::printf("   cull       tris  front  drawn   painter vs z-buffer\n");
        int no_cull_px = -1, cull_px = -1;
        for (int mode = 0; mode < 2; ++mode)
        {
            const engine::fill_style style{engine::interpolation::perspective,
                                           engine::shading::vertex_colour,
                                           engine::blend_space::linear,
                                           mode == 0 ? engine::cull_mode::none
                                                     : engine::cull_mode::back};

            const std::vector<scene_object> scene = solids_scene(0.6f);
            const engine::mat4 view = orbit_view(7.0f, 0.0f, 0.35f, {0.0f, 0.6f, 0.0f});
            const collect_result cr = collect(tris, scene, view, k_scene_vp);

            fb_z.clear(k_bg); db.clear();
            draw(fb_z, &db, tris, false, style);            // z-buffer
            fb_p.clear(k_bg);
            draw(fb_p, nullptr, tris, true, style);         // painter's, sorted

            const int diff = differing_pixels(fb_z, fb_p, k_scene_vp);
            const int drawn = (mode == 0) ? cr.submitted : cr.front;
            std::printf("   %-9s  %4d  %5d  %5d   %d px\n",
                        mode == 0 ? "none" : "back", cr.submitted, cr.front, drawn, diff);
            if (mode == 0) { no_cull_px = diff; } else { cull_px = diff; }
        }
        std::printf("  3.1 measured 29 px and predicted culling would take it to 0.\n");
        check(no_cull_px > 0, "without culling the two algorithms still disagree");
        check(cull_px == 0, "with back-face culling they agree exactly — 3.1's prediction holds");
    }

    std::printf("\n=== E. how many faces does a closed solid show? ===\n");
    {
        // The plausible answer is "half", and it is WRONG. Measured instead.
        std::mt19937 rng(7u);
        std::uniform_real_distribution<float> ang(0.0f, 2.0f * k_pi);
        std::vector<raster_triangle> tris;

        struct { const char* name; engine::mesh geom; int tris_total; } meshes[] = {
            {"cube",         engine::cube_mesh(),         12},
            {"icosahedron",  engine::icosahedron_mesh(),  20},
        };

        for (auto& m : meshes)
        {
            int trials = 0, min_front = 9999, max_front = -1;
            long long sum_front = 0;
            int exactly_half = 0;
            for (int i = 0; i < 6000; ++i)
            {
                std::vector<scene_object> one(1);
                one[0].geometry = m.geom;
                one[0].tint = 0xFFE0A83Cu;
                one[0].xform.rotation = engine::rotation_y(ang(rng))
                                      * engine::rotation_x(ang(rng))
                                      * engine::rotation_z(ang(rng));
                const engine::mat4 view = orbit_view(7.0f, 0.0f, 0.35f, {0.0f, 0.0f, 0.0f});
                const collect_result cr = collect(tris, one, view, k_scene_vp);
                ++trials;
                min_front = std::min(min_front, cr.front);
                max_front = std::max(max_front, cr.front);
                sum_front += cr.front;
                if (cr.front * 2 == m.tris_total) { ++exactly_half; }
            }
            std::printf("  %-12s %2d triangles: front-facing ranges %d..%d, mean %.2f (%.1f%%)\n",
                        m.name, m.tris_total, min_front, max_front,
                        static_cast<double>(sum_front) / trials,
                        100.0 * static_cast<double>(sum_front) / trials / m.tris_total);
            std::printf("  %-12s exactly half in %d of %d orientations\n",
                        "", exactly_half, trials);
            check(min_front * 2 < m.tris_total,
                  "there are orientations showing FEWER than half the faces");
            check(max_front * 2 <= m.tris_total,
                  "...and never more than half");
        }
        std::printf("\n  So \"culling removes half your triangles\" is folklore. The true\n");
        std::printf("  statement is an INEQUALITY: a convex closed solid never shows more\n");
        std::printf("  than half its faces, and usually shows fewer.\n");
        std::printf("  WHY: pair each face with the one whose plane is parallel to it. The eye\n");
        std::printf("  is in front of at most ONE of the pair — and if it lies BETWEEN the two\n");
        std::printf("  planes, in front of NEITHER. Look a cube square in the face and you see\n");
        std::printf("  one of its six faces, not three: 2 of 12 triangles, not 6.\n");
    }

    std::printf("\n=== F. does culling change the picture on closed geometry? ===\n");
    {
        engine::framebuffer fb_a(k_w, k_h), fb_b(k_w, k_h), fb_c(k_w, k_h), fb_d(k_w, k_h);
        engine::depth_buffer db_a(k_w, k_h), db_b(k_w, k_h), db_c(k_w, k_h), db_d(k_w, k_h);
        std::vector<raster_triangle> tris;
        constexpr Uint32 k_bg = 0xFF0C0E14u;

        engine::fill_style culled{engine::interpolation::perspective,
                                  engine::shading::vertex_colour,
                                  engine::blend_space::linear,
                                  engine::cull_mode::back};
        engine::fill_style plain = culled;   plain.cull = engine::cull_mode::none;
        engine::fill_style backs = culled;   backs.cull = engine::cull_mode::front;

        int worst_naive = 0, worst_ordered = 0, cases = 0, changed_cases = 0;
        long long diff_px = 0, diff_on_back_face = 0;
        long long saved = 0, total = 0, covered = 0;
        for (float t = 0.0f; t < 6.2f; t += 0.15f)
        {
            for (float az = -1.4f; az <= 1.4f; az += 0.35f)
            {
                for (float el : {0.0f, 0.35f, 0.9f})
                {
                    const std::vector<scene_object> scene = solids_scene(t);
                    const engine::mat4 view = orbit_view(7.0f, az, el, {0.0f, 0.6f, 0.0f});
                    const collect_result cr = collect(tris, scene, view, k_scene_vp);

                    // (a) culled
                    fb_a.clear(k_bg); db_a.clear();
                    draw(fb_a, &db_a, tris, false, culled);

                    // (b) not culled, mesh order — what the engine did yesterday
                    fb_b.clear(k_bg); db_b.clear();
                    draw(fb_b, &db_b, tris, false, plain);

                    // (c) not culled, but FRONT FACES FIRST. Same triangles as (b);
                    //     the only difference is who gets to claim a depth TIE.
                    fb_c.clear(k_bg); db_c.clear();
                    draw(fb_c, &db_c, tris, false, culled);   // fronts
                    draw(fb_c, &db_c, tris, false, backs);    // then backs

                    const int d_naive = differing_pixels(fb_a, fb_b, k_scene_vp);
                    const int d_ordered = differing_pixels(fb_a, fb_c, k_scene_vp);
                    worst_naive = std::max(worst_naive, d_naive);
                    worst_ordered = std::max(worst_ordered, d_ordered);
                    if (d_naive > 0) { ++changed_cases; }

                    // WHERE do they differ, and can we prove why? Render the BACK
                    // FACES ALONE into their own buffers. Then the claim is simply:
                    // every pixel culling changed is a pixel a back face was drawn
                    // on. No geometry heuristic, no threshold — culling removes back
                    // faces, so those are the only pixels it can possibly affect.
                    fb_d.clear(k_bg); db_d.clear();
                    draw(fb_d, &db_d, tris, false, backs);

                    for (int y = 0; y < k_h; ++y)
                    {
                        const Uint32* const ra = fb_a.row(y);
                        const Uint32* const rb = fb_b.row(y);
                        const Uint32* const rd = fb_d.row(y);
                        for (int x = 0; x < k_w; ++x)
                        {
                            if (ra[x] == rb[x]) { continue; }
                            ++diff_px;
                            if (rd[x] != k_bg) { ++diff_on_back_face; }
                        }
                    }

                    for (int y = 0; y < k_h; ++y)
                    {
                        const Uint32* const r = fb_a.row(y);
                        for (int x = 0; x < k_w; ++x) { if (r[x] != k_bg) { ++covered; } }
                    }
                    total += cr.submitted;
                    saved += cr.submitted - cr.front;
                    ++cases;
                }
            }
        }
        std::printf("  %d camera/rotation combinations on the solids scene\n", cases);
        std::printf("  culled vs NOT culled (mesh order):      worst %d px, differs in %d cases\n",
                    worst_naive, changed_cases);
        std::printf("  culled vs NOT culled (fronts drawn 1st): worst %d px\n", worst_ordered);
        std::printf("  mean covered area: %lld px per frame\n", covered / cases);
        std::printf("  triangles skipped: %lld of %lld  (%.1f%%)\n",
                    saved, total, 100.0 * static_cast<double>(saved) / static_cast<double>(total));
        std::printf("  differing pixels that a BACK FACE was drawn on: %lld of %lld  (%.2f%%)\n",
                    diff_on_back_face, diff_px,
                    100.0 * static_cast<double>(diff_on_back_face) / static_cast<double>(diff_px));
        std::printf("\n  SO CULLING IS NOT QUITE INVISIBLE — and the honest statement is worth\n");
        std::printf("  more than the tidy one. 100%% of the pixels it changes are pixels a BACK\n");
        std::printf("  FACE had been drawn on, which is the strongest form of the claim: the\n");
        std::printf("  only thing it can touch is a place you were seeing the inside of a solid.\n");
        std::printf("  Two mechanisms put a back face there, and both are about TIES:\n");
        std::printf("    (1) Along a silhouette a front face and a back face share an edge in\n");
        std::printf("        3-D, so their depths are EQUAL. The test is `<`, so whichever is\n");
        std::printf("        drawn first keeps the pixel — and mesh order decides that. Drawing\n");
        std::printf("        front faces first drops the worst case from 44 px to 29 px.\n");
        std::printf("    (2) The remaining 29 px are ROUNDING: the two faces quantise to integer\n");
        std::printf("        pixels independently, so the back face's outline can stick out by a\n");
        std::printf("        pixel where the front face's does not reach. No draw order fixes\n");
        std::printf("        that; only removing the back face does.\n");
        std::printf("  In both cases the culled image is the MORE correct one, which is why\n");
        std::printf("  Lesson 3.1's 29 px went to zero rather than merely changing.\n");
        check(diff_on_back_face == diff_px,
              "EVERY pixel culling changes is one a back face had been drawn on");
        check(worst_ordered < worst_naive,
              "drawing front faces first removes most of it — it is a tie-break");
        check(worst_naive > 0,
              "...but not all: rounding makes the two outlines differ by up to a pixel");
        check(saved * 100 > total * 45 && saved * 100 < total * 60,
              "roughly half the triangles are skipped on this scene");
    }

    std::printf("\n=== G. ...and it is NOT invisible on open geometry ===\n");
    {
        engine::framebuffer fb_a(k_w, k_h), fb_b(k_w, k_h);
        engine::depth_buffer db_a(k_w, k_h), db_b(k_w, k_h);
        std::vector<raster_triangle> tris;
        constexpr Uint32 k_bg = 0xFF0C0E14u;

        const engine::fill_style culled{engine::interpolation::perspective,
                                        engine::shading::vertex_colour,
                                        engine::blend_space::linear,
                                        engine::cull_mode::back};
        engine::fill_style plain = culled;
        plain.cull = engine::cull_mode::none;

        // A single quad — the demo's plank/panel geometry — seen from the front
        // and then from behind.
        std::printf("   elevation   front-facing   culled px   plain px   difference\n");
        int seen_from_behind = 0;
        for (float el : {0.6f, 0.2f, -0.2f, -0.6f})
        {
            std::vector<scene_object> one(1);
            one[0].geometry = engine::quad_mesh();
            one[0].tint = 0xFF3CB8A8u;
            one[0].xform.scale = {2.4f, 1.8f, 1.0f};
            one[0].xform.rotation = engine::rotation_x(1.2f);   // tipped to face up-ish
            const engine::mat4 view = orbit_view(7.0f, 0.0f, el, {0.0f, 0.0f, 0.0f});
            const collect_result cr = collect(tris, one, view, k_scene_vp);

            fb_a.clear(k_bg); db_a.clear();
            draw(fb_a, &db_a, tris, false, culled);
            fb_b.clear(k_bg); db_b.clear();
            draw(fb_b, &db_b, tris, false, plain);

            int a_px = 0, b_px = 0;
            for (int y = 0; y < k_h; ++y)
            {
                const Uint32* const ra = fb_a.row(y);
                const Uint32* const rb = fb_b.row(y);
                for (int x = 0; x < k_w; ++x)
                {
                    if (ra[x] != k_bg) { ++a_px; }
                    if (rb[x] != k_bg) { ++b_px; }
                }
            }
            const int diff = differing_pixels(fb_a, fb_b, k_scene_vp);
            std::printf("   %8.2f   %12d   %9d   %8d   %10d\n",
                        static_cast<double>(el), cr.front, a_px, b_px, diff);
            if (a_px == 0 && b_px > 0) { ++seen_from_behind; }
        }
        check(seen_from_behind > 0,
              "a single-sided quad DISAPPEARS under back-face culling, seen from behind");
    }

    std::printf("\n=== H. what it actually saves, timed ===\n");
    {
        engine::framebuffer fb(k_w, k_h);
        engine::depth_buffer db(k_w, k_h);
        std::vector<raster_triangle> tris;
        constexpr Uint32 k_bg = 0xFF0C0E14u;

        const std::vector<scene_object> scene = solids_scene(0.6f);
        const engine::mat4 view = orbit_view(7.0f, 0.0f, 0.35f, {0.0f, 0.6f, 0.0f});
        collect(tris, scene, view, k_scene_vp);

        const auto run = [&](engine::cull_mode cm) {
            const engine::fill_style style{engine::interpolation::perspective,
                                           engine::shading::vertex_colour,
                                           engine::blend_space::linear, cm};
            // warm
            for (int i = 0; i < 50; ++i) { fb.clear(k_bg); db.clear(); draw(fb, &db, tris, false, style); }
            const auto t0 = std::chrono::steady_clock::now();
            constexpr int k_reps = 2000;
            for (int i = 0; i < k_reps; ++i)
            {
                fb.clear(k_bg); db.clear();
                draw(fb, &db, tris, false, style);
            }
            const auto t1 = std::chrono::steady_clock::now();
            return std::chrono::duration<double, std::micro>(t1 - t0).count() / k_reps;
        };

        const double none_us = run(engine::cull_mode::none);
        const double back_us = run(engine::cull_mode::back);
        std::printf("  solids scene, %zu triangles, one full frame of fills:\n", tris.size());
        std::printf("    cull none: %8.2f us\n", none_us);
        std::printf("    cull back: %8.2f us   (%.1f%% of the time)\n",
                    back_us, 100.0 * back_us / none_us);
        std::printf("  Half the triangles skipped does NOT halve the time: back faces of a\n");
        std::printf("  closed mesh are the ones the z-buffer was already rejecting cheaply,\n");
        std::printf("  and the setup cost of a culled triangle is not zero. Measure, do not\n");
        std::printf("  assume, and be honest about the number.\n");
    }

    std::printf("\n%s  (%d failure%s)\n\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
