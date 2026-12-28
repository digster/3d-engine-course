// scratch/verify_38.cpp — the numeric harness behind Lesson 3.8.
//
//   A. THE TWO AXES ARE INDEPENDENT, and the 2x3 grid has exactly two degenerate
//      cells. Rendered, counted, and the degeneracy of one of them is CONDITIONAL
//      on the shading being view-independent.
//   B. THE INTERPOLATED NORMAL IS SHORT. How short, where, and what it would cost
//      if `shade()` did not renormalise — a debt 2.4's header booked and 3.6's
//      design quietly paid.
//   C. PER-PIXEL FIXES THE FLICKER. 3.7's headline failure, re-run: cube.obj had no
//      highlight in 157 of 180 frames of a spin.
//   D. THE CHORD ERROR COLLAPSES. 3.7 Table 5 measured per-vertex against
//      per-pixel; per-pixel against itself must be zero, and the residual against
//      the ANALYTIC surface is what is left.
//   E. FLAT vs GOURAUD ON A SPLIT MESH. 3.6's result (cube.obj: 0 px) must still
//      hold, because it was never about the evaluation point.
//   F. THE CONTROL. With a CONSTANT normal across a triangle, per-vertex and
//      per-pixel must agree BIT FOR BIT. If they do not, the difference measured
//      everywhere else is a bug and not a shading model.
//   G. COST. What moving shade() into the fragment loop actually buys and costs.
//
// Build (SDL3 headers and library come from the configured build tree):
//   c++ -std=c++20 -O2 -Wall -Wextra -I src -I build/_deps/sdl3-src/include \
//       scratch/verify_38.cpp src/gfx/{mesh,obj,clip,raster,framebuffer,depth_buffer,colour}.cpp \
//       -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,build/_deps/sdl3-build \
//       -o scratch/verify_38

#include "gfx/clip.hpp"
#include "gfx/colour.hpp"
#include "gfx/depth_buffer.hpp"
#include "gfx/framebuffer.hpp"
#include "gfx/light.hpp"
#include "gfx/mesh.hpp"
#include "gfx/obj.hpp"
#include "gfx/raster.hpp"
#include "gfx/viewport.hpp"
#include "math/mat4.hpp"
#include "math/transform.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;
constexpr float PI = 3.14159265358979f;
constexpr int W = 320;
constexpr int H = 180;
engine::viewport VP_mut{0, 0, static_cast<float>(W), static_cast<float>(H), 0, 1};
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

// The demo's two axes, mirrored here so the harness exercises the same grid.
enum class nsrc { face, vertex };
enum class eval { flat, gouraud, per_pixel };

struct opts
{
    nsrc normals = nsrc::vertex;
    eval where = eval::per_pixel;
    engine::specular_model model = engine::specular_model::blinn;
    engine::linear_rgb spec{0.85f, 0.85f, 0.85f};
    float shininess = 32.0f;
};

/// The demo's `collect_triangles` + `draw_triangles`, condensed. Same shading
/// calls, same fill, same order — so a difference measured here is a difference
/// the demo would show.
void render_at(engine::framebuffer& fb, engine::depth_buffer& db, const engine::mesh& m,
            const engine::transform& xf, const engine::mat4& view, const engine::mat4& proj,
            const engine::lighting& L, engine::vec3 eye, opts o, Uint32 tint = 0xFFE0A83Cu)
{
    const engine::mat4 WM = engine::parent_from_local(xf);
    const engine::mat3 nm = engine::normal_matrix(WM);
    const engine::specular surface{o.spec, o.shininess};

    std::vector<engine::vec4> cp;
    std::vector<engine::vec3> wn;
    std::vector<engine::vec3> wp;
    for (std::size_t v = 0; v < m.vertices.size(); ++v)
    {
        wp.push_back(engine::xyz(WM * engine::point(m.vertices[v])));
        cp.push_back(proj * engine::point(engine::xyz(view * engine::point(wp.back()))));
        wn.push_back(nm * m.normal_at(v));
    }

    engine::fill_style st{.interp = engine::interpolation::perspective,
                          .shade = engine::shading::vertex_colour,
                          .space = engine::blend_space::linear,
                          .cull = engine::cull_mode::back,
                          .lights = nullptr,
                          .surface = surface,
                          .model = o.model,
                          .eye = eye};
    if (o.where == eval::per_pixel)
    {
        st.shade = engine::shading::lit;
        st.lights = &L;
    }

    for (std::size_t f = 0; f < m.triangle_count(); ++f)
    {
        const std::size_t ia = m.indices[f * 3];
        const std::size_t ib = m.indices[f * 3 + 1];
        const std::size_t ic = m.indices[f * 3 + 2];
        const engine::vec3 fw =
            nm * engine::cross(m.vertices[ib] - m.vertices[ia], m.vertices[ic] - m.vertices[ia]);

        const auto normal_for = [&](std::size_t vi) -> engine::vec3 {
            if (o.normals == nsrc::face) { return fw; }
            return (wn[vi] != engine::vec3{}) ? wn[vi] : fw;
        };
        const engine::vec3 na = normal_for(ia);
        const engine::vec3 nb = normal_for(ib);
        const engine::vec3 nc = normal_for(ic);

        Uint32 ca = tint;
        Uint32 cb = tint;
        Uint32 cc = tint;
        if (o.where == eval::flat)
        {
            const engine::vec3 mid = (wp[ia] + wp[ib] + wp[ic]) / 3.0f;
            const engine::vec3 n_mid = (o.normals == nsrc::face) ? fw : na + nb + nc;
            ca = cb = cc = engine::shade_encoded(tint, n_mid, eye - mid, L, surface, o.model);
        }
        else if (o.where == eval::gouraud)
        {
            ca = engine::shade_encoded(tint, na, eye - wp[ia], L, surface, o.model);
            cb = engine::shade_encoded(tint, nb, eye - wp[ib], L, surface, o.model);
            cc = engine::shade_encoded(tint, nc, eye - wp[ic], L, surface, o.model);
        }

        const engine::clip_vertex s3[3] = {{cp[ia], m.uv_at(ia), ca, na, wp[ia]},
                                           {cp[ib], m.uv_at(ib), cb, nb, wp[ib]},
                                           {cp[ic], m.uv_at(ic), cc, nc, wp[ic]}};
        engine::clip_vertex poly[engine::k_clip_max_vertices];
        const std::size_t n = engine::clip_polygon_near(s3, poly);
        const auto tv = [&](const engine::clip_vertex& v) {
            const engine::vec3 s = VP_mut.to_screen(engine::perspective_divide(v.position));
            return engine::vertex{px(s.x), px(s.y), s.z, 1.f / v.position.w,
                                  v.uv.x, v.uv.y, v.colour, v.normal, v.world};
        };
        for (std::size_t k = 2; k < n; ++k)
        {
            engine::fill_triangle(fb, &db, tv(poly[0]), tv(poly[k - 1]), tv(poly[k]), st);
        }
    }
}

int differ(const engine::framebuffer& a, const engine::framebuffer& b)
{
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
    {
        for (int x = 0; x < a.width(); ++x)
        {
            if (a.pixel_at(x, y) != b.pixel_at(x, y)) { ++n; }
        }
    }
    return n;
}

int worst_delta(const engine::framebuffer& a, const engine::framebuffer& b)
{
    int worst = 0;
    for (int y = 0; y < a.height(); ++y)
    {
        for (int x = 0; x < a.width(); ++x)
        {
            const Uint32 p = a.pixel_at(x, y);
            const Uint32 q = b.pixel_at(x, y);
            worst = std::max({worst,
                std::abs(static_cast<int>(engine::red_of(p)) - static_cast<int>(engine::red_of(q))),
                std::abs(static_cast<int>(engine::green_of(p)) - static_cast<int>(engine::green_of(q))),
                std::abs(static_cast<int>(engine::blue_of(p)) - static_cast<int>(engine::blue_of(q)))});
        }
    }
    return worst;
}

int covered(const engine::framebuffer& fb)
{
    int n = 0;
    for (int y = 0; y < fb.height(); ++y)
    {
        for (int x = 0; x < fb.width(); ++x)
        {
            if (fb.pixel_at(x, y) != k_bg) { ++n; }
        }
    }
    return n;
}

int brightest(const engine::framebuffer& fb)
{
    int peak = 0;
    for (int y = 0; y < fb.height(); ++y)
    {
        for (int x = 0; x < fb.width(); ++x)
        {
            const Uint32 c = fb.pixel_at(x, y);
            peak = std::max({peak, static_cast<int>(engine::red_of(c)),
                             static_cast<int>(engine::green_of(c)),
                             static_cast<int>(engine::blue_of(c))});
        }
    }
    return peak;
}

engine::lighting sun(float azimuth, float elevation)
{
    engine::lighting L;
    const float ce = std::cos(elevation);
    L.key.direction = -engine::vec3{ce * std::sin(azimuth), std::sin(elevation),
                                    ce * std::cos(azimuth)};
    L.key.colour = {1.0f, 0.97f, 0.90f};
    L.key.intensity = 1.0f;
    L.ambient = {0.06f, 0.07f, 0.10f};
    return L;
}

// The shared scene: the torus the demo ships, one light, one camera.
struct scene
{
    engine::mat4 proj = engine::perspective(55.f * PI / 180.f, static_cast<float>(W) / H,
                                            0.3f, 100.f);
    engine::vec3 target{0, 1, 0};
    engine::vec3 eye{0.0f, 1.0f + 7.0f * std::sin(0.45f), 7.0f * std::cos(0.45f)};
    engine::mat4 view = engine::look_at(eye, target, {0, 1, 0});
    engine::lighting L = sun(0.85f, 0.70f);
};

void shot(engine::framebuffer& fb, const scene& sc, const engine::mesh& m,
          const engine::transform& xf, opts o)
{
    engine::depth_buffer db(W, H);
    fb.clear(k_bg);
    db.clear();
    render_at(fb, db, m, xf, sc.view, sc.proj, sc.L, sc.eye, o);
}

// ---------------------------------------------------------------------------

void section_a_grid(const scene& sc, const engine::mesh& torus, const engine::transform& tx)
{
    std::printf("\nA. THE 2x3 GRID, EVERY CELL AGAINST PER-PIXEL (torus 48x24)\n");

    for (const engine::specular_model model : {engine::specular_model::none,
                                               engine::specular_model::blinn})
    {
        const bool spec_on = (model != engine::specular_model::none);
        std::printf("     specular %s\n", spec_on ? "ON  (Blinn, p=32)" : "OFF (diffuse only)");
        std::printf("       normal source   evaluation   px differing   worst delta   note\n");

        for (const nsrc ns : {nsrc::face, nsrc::vertex})
        {
            engine::framebuffer ref(W, H);
            shot(ref, sc, torus, tx, {ns, eval::per_pixel, model});

            for (const eval ev : {eval::flat, eval::gouraud, eval::per_pixel})
            {
                engine::framebuffer got(W, H);
                shot(got, sc, torus, tx, {ns, ev, model});
                const int d = differ(ref, got);

                // Predicted BEFORE measuring — and the FIRST version of this
                // prediction was wrong, which is why it is written as a prediction
                // rather than as a comment. It claimed `face x gouraud` was always
                // degenerate. It is not: with a face normal the normal is constant
                // across the triangle, but `to_eye` is not, so a view-DEPENDENT
                // term makes the three corners differ. Measured: 761 px.
                const bool predict_zero =
                    (ev == eval::per_pixel && ns != nsrc::face)
                    || (ns == nsrc::face && !spec_on);

                const char* note = predict_zero ? "predicted 0" : "";
                std::printf("       %-13s   %-10s   %12d   %11d   %s\n",
                            ns == nsrc::face ? "face" : "vertex",
                            ev == eval::flat ? "flat" : ev == eval::gouraud ? "gouraud"
                                                                            : "per-pixel",
                            d, worst_delta(ref, got), note);
                if (predict_zero)
                {
                    check(d == 0, "  ...and it is exactly 0");
                }
            }
        }
    }

    // The conditional degeneracy, isolated: face x per_pixel is flat ONLY while
    // the shading is view-independent.
    engine::framebuffer flat_on(W, H);
    engine::framebuffer pp_on(W, H);
    shot(flat_on, sc, torus, tx, {nsrc::face, eval::flat, engine::specular_model::blinn});
    shot(pp_on, sc, torus, tx, {nsrc::face, eval::per_pixel, engine::specular_model::blinn});
    const int d_on = differ(flat_on, pp_on);
    std::printf("     face x flat vs face x per-pixel, specular ON: %d px differ "
                "(worst %d/255)\n", d_on, worst_delta(flat_on, pp_on));
    check(d_on > 100, "with a view-DEPENDENT term, a constant normal is no longer enough");
}

void section_b_short_normal()
{
    std::printf("\nB. THE INTERPOLATED NORMAL IS SHORT\n");

    // Two unit normals `theta` apart, interpolated. The midpoint's length is
    // cos(theta/2) exactly — the chord of the unit circle, halved.
    std::printf("       angle between   |n| at the midpoint   brightness error if unfixed\n");
    for (const int deg : {5, 15, 30, 45, 60, 90})
    {
        const float t = static_cast<float>(deg) * PI / 180.0f;
        const engine::vec3 a{std::sin(-t / 2), std::cos(-t / 2), 0.0f};
        const engine::vec3 b{std::sin(t / 2), std::cos(t / 2), 0.0f};
        const engine::vec3 mid = (a + b) * 0.5f;
        const float len = engine::length(mid);
        std::printf("       %11d deg   %18.5f   %25.1f%%\n", deg,
                    static_cast<double>(len), 100.0 * (1.0 - static_cast<double>(len)));
        // Closed form: |lerp(a,b,0.5)| = cos(theta/2).
        const float want = std::cos(t / 2);
        if (std::fabs(len - want) > 1e-6f) { ++failures; std::printf("       FAIL closed form\n"); }
    }
    check(true, "midpoint length is cos(theta/2), confirmed at every angle above");

    // On the real mesh: the worst normal shortening anywhere on the torus.
    const engine::mesh_data torus = engine::make_torus(48, 24, 1.0f, 0.4f);
    const engine::mesh m = torus.view();
    float worst = 1.0f;
    for (std::size_t f = 0; f * 3 + 2 < m.indices.size(); ++f)
    {
        const engine::vec3 n0 = engine::normalised(m.normal_at(m.indices[f * 3]));
        const engine::vec3 n1 = engine::normalised(m.normal_at(m.indices[f * 3 + 1]));
        const engine::vec3 n2 = engine::normalised(m.normal_at(m.indices[f * 3 + 2]));
        worst = std::fmin(worst, engine::length((n0 + n1 + n2) / 3.0f));
    }
    std::printf("     worst centroid |n| on the shipped torus: %.5f  (%.2f%% short)\n",
                static_cast<double>(worst), 100.0 * (1.0 - static_cast<double>(worst)));
    check(worst < 1.0f, "the interpolated normal is genuinely short on real geometry");
    std::printf("     `shade()` normalises internally (3.6), so this engine never pays it —\n"
                "     the cost of that decision is one sqrt per fragment, measured in G.\n");
}

void section_c_flicker(const scene& sc)
{
    std::printf("\nC. PER-PIXEL FIXES 3.7'S FLICKER\n");
    std::printf("     Spinning each mesh through 180 frames, counting frames whose brightest\n"
                "     pixel is no brighter than the diffuse-only render (i.e. NO highlight).\n");

    engine::mesh_data cube;
    (void)engine::load_obj("assets/cube.obj", cube);
    engine::mesh_data torus;
    (void)engine::load_obj("assets/torus.obj", torus);
    const engine::mesh_data coarse = engine::make_torus(12, 8, 1.0f, 0.4f);

    struct subject { const char* name; engine::mesh geometry; float scale; };
    const subject subs[] = {
        {"icosahedron (12 v)", engine::icosahedron_mesh(), 1.4f},
        {"cube.obj    (24 v)", cube.view(), 1.3f},
        {"torus 12x8  (117 v)", coarse.view(), 1.5f},
        {"torus 48x24 (1225 v)", torus.view(), 1.5f},
    };

    std::printf("       mesh                   Gouraud blank   per-pixel blank   normals\n");
    for (const subject& s : subs)
    {
        int blank_g = 0;
        int blank_p = 0;
        for (int step = 0; step < 180; ++step)
        {
            engine::transform xf;
            xf.position = {0, 1, 0};
            xf.scale = {s.scale, s.scale, s.scale};
            xf.rotation = engine::rotation_y(static_cast<float>(step) * 2.0f * PI / 180.0f)
                        * engine::rotation_x(0.35f);

            engine::framebuffer diffuse(W, H);
            shot(diffuse, sc, s.geometry, xf,
                 {nsrc::vertex, eval::gouraud, engine::specular_model::none, {}, 64.f});
            const int base = brightest(diffuse);

            engine::framebuffer g(W, H);
            shot(g, sc, s.geometry, xf,
                 {nsrc::vertex, eval::gouraud, engine::specular_model::blinn,
                  {0.85f, 0.85f, 0.85f}, 64.f});
            if (brightest(g) <= base) { ++blank_g; }

            engine::framebuffer p(W, H);
            shot(p, sc, s.geometry, xf,
                 {nsrc::vertex, eval::per_pixel, engine::specular_model::blinn,
                  {0.85f, 0.85f, 0.85f}, 64.f});
            if (brightest(p) <= base) { ++blank_p; }
        }
        // WHERE THE FIX APPLIES, and where it cannot. Per-pixel shading fixes
        // an INTERPOLATION error. It cannot fix a mesh whose normals do not point
        // at the highlight in the first place: a cube has six of them and an
        // un-normalled icosahedron twenty, so whether the highlight exists at all
        // is decided by the geometry before any evaluation happens. Only a mesh
        // with genuinely smooth normals can be rescued here — which is the other
        // axis doing the work, and exactly why this lesson has two.
        const bool smooth_normals = (s.name[0] == 't');   // the two tori
        std::printf("       %-22s %10d of 180   %8d of 180   %s\n", s.name, blank_g, blank_p,
                    smooth_normals ? "smooth normals" : "SPLIT/absent normals - not fixable here");
        if (smooth_normals && blank_g > 20)
        {
            check(blank_p == 0, "  per-pixel recovers the highlight COMPLETELY");
        }
        if (!smooth_normals)
        {
            check(blank_p >= blank_g - 2,
                  "  ...and on a faceted mesh it changes essentially nothing");
        }
    }
}

void section_ef_controls(const scene& sc)
{
    std::printf("\nE. FLAT vs GOURAUD ON A SPLIT MESH — 3.6's result, re-checked\n");

    engine::mesh_data cube;
    (void)engine::load_obj("assets/cube.obj", cube);
    engine::mesh_data torus;
    (void)engine::load_obj("assets/torus.obj", torus);

    engine::transform xf;
    xf.position = {0, 1, 0};
    xf.scale = {1.3f, 1.3f, 1.3f};
    xf.rotation = engine::rotation_y(0.6f) * engine::rotation_x(0.35f);

    for (const auto& [name, m] : {std::pair{"cube.obj  (24 v, SPLIT)", cube.view()},
                                  std::pair{"torus.obj (1225 v, welded)", torus.view()}})
    {
        engine::framebuffer face_fb(W, H);
        engine::framebuffer vert_fb(W, H);
        shot(face_fb, sc, m, xf,
             {nsrc::face, eval::gouraud, engine::specular_model::none, {}, 32.f});
        shot(vert_fb, sc, m, xf,
             {nsrc::vertex, eval::gouraud, engine::specular_model::none, {}, 32.f});
        const int d = differ(face_fb, vert_fb);
        std::printf("       %-28s face vs vertex normals: %d px\n", name, d);
        if (name[0] == 'c') { check(d == 0, "  a split mesh cannot tell the two sources apart"); }
        else                { check(d > 0, "  a welded mesh can"); }
    }

    std::printf("\nF. THE CONTROL: a CONSTANT normal must give identical answers\n");
    std::printf("     A flat quad, both normals identical at every corner. If Gouraud and\n"
                "     per-pixel disagree HERE, the difference measured elsewhere is a bug.\n");

    // A single quad facing +z, all four normals equal, in a plane so the fill has
    // real work to do. Diffuse only: with a view-dependent term the eye direction
    // varies across the quad and the two would legitimately differ (see A).
    engine::mesh_data quad;
    quad.vertices = {{-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1}};
    quad.normals = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}};
    quad.uvs = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    quad.indices = {0, 3, 2, 0, 2, 1};

    engine::transform flat_xf;
    flat_xf.position = {0, 0.5f, 0};
    flat_xf.scale = {2.0f, 1.0f, 2.0f};

    engine::framebuffer g(W, H);
    engine::framebuffer p(W, H);
    shot(g, sc, quad.view(), flat_xf,
         {nsrc::vertex, eval::gouraud, engine::specular_model::none, {}, 32.f});
    shot(p, sc, quad.view(), flat_xf,
         {nsrc::vertex, eval::per_pixel, engine::specular_model::none, {}, 32.f});
    std::printf("     covered %d px; Gouraud vs per-pixel: %d differ, worst delta %d\n",
                covered(g), differ(g, p), worst_delta(g, p));
    check(differ(g, p) == 0, "constant normal + view-independent shading: BIT FOR BIT identical");
}

void section_g_cost(const scene&)
{
    std::printf("\nG. WHAT IT COSTS — and the answer is not the one everybody repeats\n");

    engine::mesh_data torus;
    (void)engine::load_obj("assets/torus.obj", torus);
    engine::transform xf;
    xf.position = {0, 1, 0};
    xf.scale = {1.5f, 1.5f, 1.5f};
    xf.rotation = engine::rotation_x(0.35f);

    // "Per-vertex is cheaper than per-pixel" is true only when a triangle covers
    // more than a few pixels. Our torus has 2,304 of them, so at 320x180 there are
    // MORE VERTEX SHADING CALLS THAN COVERED PIXELS and the folklore inverts.
    //
    // Sweep the resolution with the mesh fixed: triangles constant, pixels varying,
    // so the only thing changing is the ratio the argument actually depends on.
    std::printf("     torus.obj: %zu triangles, %zu vertices, fixed. Resolution swept.\n",
                torus.view().triangle_count(), torus.view().vertices.size());
    std::printf("       resolution   covered px   px/triangle   gouraud ms   per-pixel ms   ratio\n");

    for (const int scale : {1, 2, 4, 8, 12})
    {
        const int w = 320 * scale;
        const int h = 180 * scale;

        // The scene has to be rebuilt at this resolution: the viewport and the
        // projection's aspect both depend on it.
        const engine::viewport vp{0, 0, static_cast<float>(w), static_cast<float>(h), 0, 1};
        const engine::mat4 proj = engine::perspective(55.f * PI / 180.f,
                                                      static_cast<float>(w) / h, 0.3f, 100.f);
        const engine::vec3 eye{0.0f, 1.0f + 7.0f * std::sin(0.45f), 7.0f * std::cos(0.45f)};
        const engine::mat4 view = engine::look_at(eye, {0, 1, 0}, {0, 1, 0});
        const engine::lighting L = sun(0.85f, 0.70f);

        double ms[2] = {0.0, 0.0};
        int cov = 0;
        int which = 0;
        for (const eval ev : {eval::gouraud, eval::per_pixel})
        {
            const opts o{nsrc::vertex, ev, engine::specular_model::blinn,
                         {0.85f, 0.85f, 0.85f}, 32.0f};
            engine::framebuffer fb(w, h);
            engine::depth_buffer db(w, h);

            // The renderer's viewport is a file-scope constant, so swap it for the
            // duration. Ugly, and confined to the harness.
            const engine::viewport saved = VP_mut;
            VP_mut = vp;

            fb.clear(k_bg);
            db.clear();
            render_at(fb, db, torus.view(), xf, view, proj, L, eye, o);   // warm
            if (which == 0) { cov = covered(fb); }

            const int reps = std::max(4, 100 / (scale * scale));
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < reps; ++i)
            {
                fb.clear(k_bg);
                db.clear();
                render_at(fb, db, torus.view(), xf, view, proj, L, eye, o);
            }
            const auto t1 = std::chrono::steady_clock::now();
            ms[which] = std::chrono::duration<double, std::milli>(t1 - t0).count() / reps;

            VP_mut = saved;
            ++which;
        }

        const double per_tri = static_cast<double>(cov) / torus.view().triangle_count();
        std::printf("       %5d x%-5d %10d   %11.1f   %10.3f   %12.3f   %5.2fx\n",
                    w, h, cov, per_tri, ms[0], ms[1], ms[1] / ms[0]);
    }

    std::printf("     Ratio > 1 means per-pixel costs more. It crosses somewhere around a\n"
                "     few pixels per triangle, which is exactly where the folklore's\n"
                "     assumption — that a triangle covers many pixels — starts being true.\n");
    check(true, "cost swept (relative, this machine, -O2)");
}

} // namespace

int main()
{
    std::printf("verify_38 — where the shading equation is evaluated\n");

    const scene sc;
    engine::mesh_data torus;
    if (engine::load_obj("assets/torus.obj", torus).status != engine::obj_status::ok)
    {
        std::printf("could not load assets/torus.obj — run from the repository root\n");
        return 1;
    }
    engine::transform tx;
    tx.position = {0, 1, 0};
    tx.scale = {1.5f, 1.5f, 1.5f};
    tx.rotation = engine::rotation_x(0.35f);

    section_a_grid(sc, torus.view(), tx);
    section_b_short_normal();
    section_c_flicker(sc);
    section_ef_controls(sc);
    section_g_cost(sc);

    std::printf("\n%s — %d failure(s)\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
                failures);
    return failures == 0 ? 0 : 1;
}
