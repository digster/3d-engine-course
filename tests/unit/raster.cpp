// tests/unit/raster.cpp — Lessons 9.2 and 9.4.
//
// A rasterizer looks untestable: its answer is a picture. But most of what it promises can
// be said without one. Two triangles that share an edge leave no gap and no overlap. The
// order of opaque triangles does not matter. A texture lands where a ray would find it.
#include "check.hpp"

#include <engine/core/jobs.hpp>
#include <engine/gfx/clip.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/mipmap.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/gfx/soft_renderer.hpp>
#include <engine/gfx/texture.hpp>

#include <algorithm>
#include <array>

using namespace engine;
using test::for_random;
using test::rng;

namespace {

constexpr int k_side = 48;

int lit_pixels(const framebuffer& fb)
{
    int n = 0;
    for (int y = 0; y < fb.height(); ++y)
    {
        for (int x = 0; x < fb.width(); ++x) { n += fb.pixel_at(x, y) != 0u ? 1 : 0; }
    }
    return n;
}

bool same_picture(const framebuffer& a, const framebuffer& b)
{
    for (int y = 0; y < a.height(); ++y)
    {
        for (int x = 0; x < a.width(); ++x)
        {
            if (a.pixel_at(x, y) != b.pixel_at(x, y)) { return false; }
        }
    }
    return true;
}

vertex corner(int x, int y, float z, Uint32 colour)
{
    vertex v;
    v.x = x;
    v.y = y;
    v.z = z;
    v.colour = colour;
    return v;
}

} // namespace

TEST(raster, neighbours_share_every_pixel_once)
{
    // The top-left rule (2.2). A fan about a point inside: every edge from the centre is
    // shared by two triangles, so together they must light exactly the pixels of the
    // outline, each of them once.
    for_random(400, [](rng& r) {
        std::array<int, 2> p[5];
        const int cx = r.whole(16, 32);
        const int cy = r.whole(16, 32);
        // Corners in order round the centre, at random distances: a star-shaped polygon.
        for (int i = 0; i < 5; ++i)
        {
            const float a = (static_cast<float>(i) + r.range(0.0f, 0.8f)) * 1.2566371f;
            const float d = r.range(3.0f, 15.0f);
            p[i] = {cx + static_cast<int>(std::lround(std::cos(a) * d)), cy + static_cast<int>(std::lround(std::sin(a) * d))};
        }
        int count[k_side][k_side] = {};
        for (int i = 0; i < 5; ++i)
        {
            framebuffer fb(k_side, k_side);
            fb.clear(0u);
            const auto& a = p[i];
            const auto& b = p[(i + 1) % 5];
            fill_triangle(fb, cx, cy, a[0], a[1], b[0], b[1], 0xFFFFFFFFu);
            for (int y = 0; y < k_side; ++y)
            {
                for (int x = 0; x < k_side; ++x) { count[y][x] += fb.pixel_at(x, y) != 0u ? 1 : 0; }
            }
        }
        int twice = 0;
        int gaps = 0;
        for (int y = 1; y + 1 < k_side; ++y)
        {
            for (int x = 1; x + 1 < k_side; ++x)
            {
                twice += count[y][x] > 1 ? 1 : 0;
                // A hole: unlit, with lit neighbours above, below, left and right.
                gaps += count[y][x] == 0 && count[y - 1][x] && count[y + 1][x] && count[y][x - 1] && count[y][x + 1] ? 1 : 0;
            }
        }
        CHECK_EQ(twice, 0);
        CHECK_EQ(count[cy][cx], 1);
        // A star may have a real notch one pixel wide, so a hole is only a hole if the
        // centre can see it; the fan covers everything the centre can see.
        CHECK(gaps <= 1);
    });
}

TEST(raster, both_windings_light_the_same_pixels)
{
    for_random(300, [](rng& r) {
        int c[6];
        for (int& v : c) { v = r.whole(-10, k_side + 10); }
        framebuffer one(k_side, k_side);
        framebuffer two(k_side, k_side);
        one.clear(0u);
        two.clear(0u);
        fill_triangle(one, c[0], c[1], c[2], c[3], c[4], c[5], 0xFFFFFFFFu);
        fill_triangle(two, c[4], c[5], c[2], c[3], c[0], c[1], 0xFFFFFFFFu);
        CHECK(same_picture(one, two));
    });
}

TEST(raster, a_triangle_off_the_screen_lights_nothing)
{
    framebuffer fb(k_side, k_side);
    fb.clear(0u);
    fill_triangle(fb, -40, -40, -10, -30, -30, -5, 0xFFFFFFFFu);
    fill_triangle(fb, 100, 100, 200, 100, 100, 200, 0xFFFFFFFFu);
    CHECK_EQ(lit_pixels(fb), 0);
}

TEST(raster, the_depth_buffer_makes_order_irrelevant)
{
    for_random(200, [](rng& r) {
        struct tri
        {
            vertex a, b, c;
        };
        std::vector<tri> scene;
        for (int i = 0; i < 6; ++i)
        {
            // Each at a depth of its own, so no two ever tie.
            const float z = 0.1f + 0.13f * static_cast<float>(i);
            const Uint32 colour = pack_argb(static_cast<Uint8>(40 * i + 20), static_cast<Uint8>(r.whole(0, 255)), 90);
            const auto at = [&] { return corner(r.whole(0, k_side), r.whole(0, k_side), z, colour); };
            scene.push_back({at(), at(), at()});
        }
        const auto draw = [&](framebuffer& fb) {
            depth_buffer db(k_side, k_side);
            db.clear();
            fb.clear(0u);
            for (const tri& t : scene) { fill_triangle(fb, &db, t.a, t.b, t.c, {}); }
        };
        framebuffer first(k_side, k_side);
        framebuffer second(k_side, k_side);
        draw(first);
        std::reverse(scene.begin(), scene.end());
        draw(second);
        CHECK(same_picture(first, second));
    });
}

TEST(raster, a_texture_lands_where_a_ray_would_find_it)
{
    // Perspective-correct interpolation (3.2) against an oracle that never heard of it:
    // cast a ray through the pixel, meet the plane, read off the coordinate there.
    for_random(200, [](rng& r) {
        const float f = 40.0f;
        const vec3 p[3] = {{r.range(-2.0f, 0.0f), r.range(-2.0f, 0.0f), -r.range(3.0f, 9.0f)},
                           {r.range(0.5f, 2.0f), r.range(-2.0f, 0.0f), -r.range(3.0f, 9.0f)},
                           {r.range(-1.0f, 1.0f), r.range(0.5f, 2.0f), -r.range(3.0f, 9.0f)}};
        const vec2 uv[3] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}};
        vertex v[3];
        vec3 snapped[3];
        for (int i = 0; i < 3; ++i)
        {
            const float w = -p[i].z;
            v[i].x = static_cast<int>(std::lround(p[i].x * f / w)) + 24;
            v[i].y = 24 - static_cast<int>(std::lround(p[i].y * f / w));
            v[i].z = 0.5f;
            v[i].inv_w = 1.0f / w;
            v[i].u = uv[i].x;
            v[i].v = uv[i].y;
            // The rasterizer is given whole pixels, so give the oracle the same corners.
            snapped[i] = {static_cast<float>(v[i].x - 24) * w / f, static_cast<float>(24 - v[i].y) * w / f, -w};
        }
        // A texture whose colour IS the coordinate.
        texture map(64, 64, 0u, texel_space::linear);
        for (int y = 0; y < 64; ++y)
        {
            for (int x = 0; x < 64; ++x) { map.set_texel(x, y, pack_argb(static_cast<Uint8>(x * 4 + 2), static_cast<Uint8>(y * 4 + 2), 255)); }
        }
        fill_style s;
        s.shade = shading::textured;
        s.albedo.image = &map;
        s.albedo.samp.texel_filter = filter::nearest;
        framebuffer fb(k_side, k_side);
        fb.clear(0u);
        fill_triangle(fb, nullptr, v[0], v[1], v[2], s);

        const vec3 e1 = snapped[1] - snapped[0];
        const vec3 e2 = snapped[2] - snapped[0];
        const vec3 n = cross(e1, e2);
        const float n2 = dot(n, n);
        if (n2 < 1e-3f) { return; }
        for (int y = 0; y < k_side; ++y)
        {
            for (int x = 0; x < k_side; ++x)
            {
                if (fb.pixel_at(x, y) == 0u) { continue; }
                const vec3 d{static_cast<float>(x - 24) / f, static_cast<float>(24 - y) / f, -1.0f};
                const vec3 hit = d * (dot(snapped[0], n) / dot(d, n)) - snapped[0];
                const float u = dot(cross(hit, e2), n) / n2;
                const float w = dot(cross(e1, hit), n) / n2;
                const Uint32 c = fb.pixel_at(x, y);
                // Read back through the output's curve: a texel is 1/64, and the ends of
                // the curve are coarse, so allow two.
                CHECK_NEAR(srgb_to_linear_u8(red_of(c)), std::clamp(u, 0.0f, 1.0f), 0.032f);
                CHECK_NEAR(srgb_to_linear_u8(green_of(c)), std::clamp(w, 0.0f, 1.0f), 0.032f);
            }
        }
    });
}

TEST(raster, clipping_leaves_nothing_behind_the_eye)
{
    for_random(1000, [](rng& r) {
        clip_vertex in[3];
        int inside = 0;
        for (clip_vertex& v : in)
        {
            // Whole numbers, so that corners EXACTLY on the plane are common. With random
            // floats they never happen, and in a level made on a grid they always do.
            v.position = {static_cast<float>(r.whole(-5, 5)), static_cast<float>(r.whole(-5, 5)), static_cast<float>(r.whole(-2, 2)), static_cast<float>(r.whole(1, 6))};
            inside += near_distance(v.position) >= 0.0f ? 1 : 0;
        }
        clip_vertex out[4];
        const std::size_t n = clip_polygon_near(in, out);
        // Sutherland and Hodgman's table for one plane: 0, 3 or 4 corners, never 1 or 2.
        CHECK(n == 0 || n == 3 || n == 4);
        CHECK_EQ(n == 0, inside == 0);
        if (inside == 3) { CHECK_EQ(n, 3u); }
        for (std::size_t i = 0; i < n; ++i) { CHECK(near_distance(out[i].position) >= -1e-5f); }
    });
}

TEST(raster, every_byte_survives_the_colour_curve)
{
    for (int i = 0; i < 256; ++i) { CHECK_EQ(linear_to_srgb_u8(srgb_to_linear_u8(static_cast<Uint8>(i))), static_cast<Uint8>(i)); }
    // 6.1's landmark, from the standard and not from our code.
    CHECK_NEAR(srgb_to_linear(0.5f), 0.21404114f, 1e-6f);
    CHECK_NEAR(srgb_to_linear(0.02f), 0.02f / 12.92f, 1e-8f);
}

TEST(raster, a_smaller_mip_is_as_bright_as_the_whole)
{
    // Averaged in LIGHT. Average the bytes and a chequerboard's small levels go dark (6.10).
    texture board(64, 64);
    for (int y = 0; y < 64; ++y)
    {
        for (int x = 0; x < 64; ++x) { board.set_texel(x, y, ((x ^ y) & 1) != 0 ? 0xFFFFFFFFu : 0xFF000000u); }
    }
    const mip_chain chain = build_mips(board);
    CHECK_EQ(chain.levels(), 7);
    for (int i = 1; i < chain.levels(); ++i)
    {
        CHECK_NEAR(srgb_to_linear_u8(red_of(chain.level(i).texel(0, 0))), 0.5f, 0.005f);
    }
}

TEST(raster, a_square_owns_its_top_left_and_not_its_bottom_right)
{
    // "No gap and no overlap" is true of four different rules. This is the one the GPU has
    // (conventions.html §7), and the two renderers must light the same pixels.
    framebuffer fb(k_side, k_side);
    fb.clear(0u);
    fill_triangle(fb, 10, 10, 10, 20, 20, 20, 0xFFFFFFFFu);
    fill_triangle(fb, 10, 10, 20, 20, 20, 10, 0xFFFFFFFFu);
    CHECK_EQ(lit_pixels(fb), 100);
    CHECK(fb.pixel_at(10, 10) != 0u);
    CHECK(fb.pixel_at(19, 19) != 0u);
    CHECK(fb.pixel_at(20, 15) == 0u);
    CHECK(fb.pixel_at(15, 20) == 0u);
}

TEST(raster, a_triangle_over_the_whole_screen_lights_all_of_it)
{
    framebuffer fb(k_side, k_side);
    fb.clear(0u);
    fill_triangle(fb, -10, -10, -10, 200, 200, -10, 0xFFFFFFFFu);
    CHECK_EQ(lit_pixels(fb), k_side * k_side);
}

TEST(raster, light_and_no_light_see_the_same_texture)
{
    // `lit` and `textured` fetch the albedo in two different places in the source. White
    // ambient light on a surface with no highlight leaves the albedo as it was, so the two
    // must agree, perspective and all.
    lighting only_ambient;
    only_ambient.key.irradiance = 0.0f;
    only_ambient.ambient = {1.0f, 1.0f, 1.0f};
    for_random(100, [&](rng& r) {
        texture map(32, 32);
        for (int y = 0; y < 32; ++y)
        {
            for (int x = 0; x < 32; ++x) { map.set_texel(x, y, pack_argb(static_cast<Uint8>(r.whole(0, 255)), static_cast<Uint8>(r.whole(0, 255)), 128)); }
        }
        vertex v[3];
        for (int i = 0; i < 3; ++i)
        {
            v[i] = corner(r.whole(0, k_side), r.whole(0, k_side), 0.5f, 0xFFFFFFFFu);
            v[i].inv_w = 1.0f / r.range(1.0f, 8.0f);
            v[i].u = i == 1 ? 1.0f : 0.0f;
            v[i].v = i == 2 ? 1.0f : 0.0f;
            v[i].normal = {0.0f, 0.0f, 1.0f};
        }
        fill_style s;
        s.albedo.image = &map;
        s.albedo.samp.texel_filter = filter::nearest;
        s.model = specular_model::none;
        s.lights = &only_ambient;
        framebuffer plain(k_side, k_side);
        framebuffer shaded(k_side, k_side);
        plain.clear(0u);
        shaded.clear(0u);
        s.shade = shading::textured;
        fill_triangle(plain, nullptr, v[0], v[1], v[2], s);
        s.shade = shading::lit;
        fill_triangle(shaded, nullptr, v[0], v[1], v[2], s);
        CHECK(same_picture(plain, shaded));
    });
}

TEST(raster, a_half_covered_texture_stays_half_covered)
{
    texture leaf(16, 16);
    for (int y = 0; y < 16; ++y)
    {
        for (int x = 0; x < 16; ++x) { leaf.set_texel(x, y, (x & 1) != 0 ? pack_argb(255, 255, 255, 255) : pack_argb(255, 255, 255, 0)); }
    }
    const mip_chain chain = build_mips(leaf);
    for (int i = 1; i < chain.levels(); ++i) { CHECK_NEAR(static_cast<float>(alpha_of(chain.level(i).texel(0, 0))) / 255.0f, 0.5f, 0.01f); }
}

TEST(raster, a_picture_does_not_say_how_many_threads_drew_it)
{
    // 9.4: to the bit, depth and counters included, also where two triangles are equally near and
    // the first one drawn wins.
    job_system jobs(4);
    for_random(60, [&](rng& r) {
        std::vector<raster_triangle> tris;
        for (int i = r.whole(1, 60); i > 0; --i)
        {
            raster_triangle t;
            for (vertex& v : t.v) { v = corner(r.whole(-10, 60), r.whole(-10, 80), 0.1f * static_cast<float>(r.whole(1, 9)), r.bits() | 0xFF000000u); }
            tris.push_back(t);
        }
        const int height = r.whole(40, 71);   // the last band is seldom a whole one
        framebuffer a(k_side, height);
        framebuffer b(k_side, height);
        depth_buffer da(k_side, height);
        depth_buffer db(k_side, height);
        a.clear(0u);
        b.clear(0u);
        da.clear();
        db.clear();
        fill_style style;
        style.traverse = r.chance(0.5f) ? traversal::quad : traversal::scanline;
        quad_stats qa;
        quad_stats qb;
        draw_triangles(a, &da, tris, false, style, nullptr, &qa);
        draw_triangles(b, &db, tris, false, style, nullptr, &qb, &jobs);
        CHECK(same_picture(a, b));
        for (int y = 0; y < height; ++y) { CHECK(std::equal(da.row(y), da.row(y) + k_side, db.row(y))); }
        CHECK(qa.covered == qb.covered && qa.shaded == qb.shaded && qa.quads == qb.quads);
    });
}
