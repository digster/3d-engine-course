// tests/unit/gfx.cpp — Lesson 9.2.
//
// What decides what is drawn, and in what order, and what happens to it at the end. None of
// this needs a GPU: it is arithmetic that a GPU is later handed.
#include "check.hpp"

#include <engine/gfx/blend.hpp>
#include <engine/gfx/bloom.hpp>
#include <engine/gfx/cascade.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/draw_order.hpp>
#include <engine/gfx/frame_graph.hpp>
#include <engine/gfx/frustum.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/hdr.hpp>
#include <engine/gfx/instancing.hpp>
#include <engine/gfx/shadow.hpp>
#include <engine/math/transform.hpp>

#include <algorithm>
#include <cmath>

using namespace engine;
using test::for_random;
using test::rng;

TEST(gfx, nothing_you_can_see_is_culled)
{
    // The one thing a cull must never do (6.16). Pick a point, ask the projection itself
    // whether it is on the screen, and if it is, no box holding it may be thrown away. The
    // other mistake, keeping a box that is off the screen, costs time and not correctness.
    int seen = 0;
    int culled = 0;
    for_random(4000, [&](rng& r) {
        const mat4 clip = perspective(1.1f, 1.6f, 0.2f, 40.0f)
                        * look_at(r.vector(5.0f), r.vector(5.0f) + vec3{0.0f, 0.0f, -9.0f}, {0.0f, 1.0f, 0.0f});
        const vec3 p = r.vector(25.0f);
        aabb box;
        box.expand(p - vec3{r.range(0.0f, 6.0f), r.range(0.0f, 6.0f), r.range(0.0f, 6.0f)});
        box.expand(p + vec3{r.range(0.0f, 6.0f), r.range(0.0f, 6.0f), r.range(0.0f, 6.0f)});
        const vec4 c = clip * point(p);
        const bool on_screen = c.w > 0.01f && std::fabs(c.x) < c.w * 0.999f && std::fabs(c.y) < c.w * 0.999f && c.z > 1e-3f && c.z < c.w * 0.999f;
        const bool kept = intersects(frustum_of(clip), box);
        if (on_screen)
        {
            ++seen;
            CHECK(kept);
        }
        culled += kept ? 0 : 1;
    });
    CHECK(seen > 200);
    CHECK(culled > 1000);   // or it "never culls anything visible" by never culling
}

TEST(gfx, a_box_well_inside_is_inside)
{
    const mat4 clip = perspective(1.1f, 1.6f, 0.2f, 40.0f);
    const auto box_at = [](vec3 c) { aabb b; b.expand(c - vec3{0.5f, 0.5f, 0.5f}); b.expand(c + vec3{0.5f, 0.5f, 0.5f}); return b; };
    CHECK(classify(frustum_of(clip), box_at({0.0f, 0.0f, -10.0f})) == visibility::inside);
    CHECK(classify(frustum_of(clip), box_at({0.0f, 0.0f, 10.0f})) == visibility::outside);
    CHECK(classify(frustum_of(clip), box_at({0.0f, 0.0f, -40.0f})) == visibility::intersecting);
    // The near plane is at 0.2 m, where SDL_GPU's depth is 0: a box between it and the eye
    // is not visible. OpenGL's plane, the one in most books, would keep it.
    aabb tiny;
    tiny.expand(vec3{-0.01f, -0.01f, -0.15f});
    tiny.expand(vec3{0.01f, 0.01f, -0.12f});
    CHECK(classify(frustum_of(clip), tiny) == visibility::outside);
}

TEST(gfx, glass_is_drawn_from_the_back)
{
    for_random(200, [](rng& r) {
        std::vector<draw_key> keys;
        for (int i = r.whole(1, 40); i > 0; --i)
        {
            const int kind = r.whole(0, 2);
            keys.push_back({static_cast<int>(keys.size()), r.range(0.5f, 50.0f),
                            kind == 0 ? alpha_mode::opaque : kind == 1 ? alpha_mode::mask
                                                                       : alpha_mode::blend});
        }
        (void)order_draws(keys);
        bool blended = false;
        float last = 1.0e30f;
        for (const draw_key& k : keys)
        {
            if (k.mode != alpha_mode::blend)
            {
                CHECK(!blended);
                continue;
            }   // nothing solid after glass
            CHECK(k.depth <= last);
            blended = true;
            last = k.depth;
        }
    });
}

TEST(gfx, every_tone_curve_climbs_and_stops)
{
    for (const tonemap op : {tonemap::clamp, tonemap::reinhard, tonemap::reinhard_white, tonemap::aces})
    {
        float last = apply_tonemap(0.0f, op);
        CHECK_NEAR(last, 0.0f, 1e-6f);
        for (float x = 0.01f; x < 100.0f; x *= 1.05f)
        {
            const float y = apply_tonemap(x, op);
            CHECK(y >= last - 1e-6f && y <= (op == tonemap::reinhard_white ? 1.0e9f : 1.0f));
            last = y;
        }
    }
    CHECK_NEAR(apply_tonemap(4.0f, tonemap::reinhard_white, 4.0f), 1.0f, 1e-6f);
}

TEST(gfx, half_floats_there_and_back)
{
    // All 65,536 of them: a domain that small is not sampled, it is finished.
    for (std::uint32_t i = 0; i < 65536u; ++i)
    {
        const auto h = static_cast<Uint16>(i);
        if ((h & 0x7C00u) == 0x7C00u) { continue; }   // infinities and NaNs
        CHECK_EQ(float_to_half(half_to_float(h)), h);
    }
}

TEST(gfx, the_bright_pass_has_no_step_in_it)
{
    // 6.13: a pixel drifting across the threshold must not flicker.
    float last = 0.0f;
    for (float x = 0.0f; x < 4.0f; x += 0.001f)
    {
        const float y = bright_pass_weight(x, 1.0f, 0.25f);
        CHECK(y >= last - 1e-6f && y - last < 0.0015f);
        last = y;
    }
    CHECK_NEAR(bright_pass_weight(3.0f, 1.0f, 0.25f), 2.0f, 1e-5f);
}

TEST(gfx, a_frame_graph_keeps_what_is_read_and_drops_what_is_not)
{
    // Compiling declares and never touches the device, so an empty one will do.
    const gpu_device none;
    frame_graph g;
    fg_texture_desc d;
    d.width = d.height = 64;
    d.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    // The graph never looks inside a texture that is somebody else's, so any two addresses do.
    int stand_in[2] = {};
    const fg_texture middle = g.import("middle", reinterpret_cast<SDL_GPUTexture*>(&stand_in[0]), d);
    const fg_texture screen = g.import("screen", reinterpret_cast<SDL_GPUTexture*>(&stand_in[1]), d);
    const int waste = g.add_pass("for nobody", nullptr, nullptr);
    (void)g.discard_write(waste, g.create("unread", d));
    const int first = g.add_pass("first", nullptr, nullptr);
    const fg_texture drawn = g.discard_write(first, middle);
    const int second = g.add_pass("second", nullptr, nullptr);
    g.sample(second, drawn);
    (void)g.clear(second, screen, {0.0f, 0.0f, 0.0f, 1.0f});
    CHECK(g.compile(none));
    CHECK_EQ(g.live_pass_count(), 2);
    CHECK(!g.pass_alive(waste));
    CHECK_EQ(g.scheduled(0), first);
    CHECK_EQ(g.scheduled(1), second);
    CHECK(g.access_at(first, 0).load_op == SDL_GPU_LOADOP_DONT_CARE);
    CHECK(g.access_at(first, 0).store_op == SDL_GPU_STOREOP_STORE);
    for (int i = 0; i < g.access_count(second); ++i)
    {
        const frame_graph::access_report a = g.access_at(second, i);
        if (a.use == fg_use::colour) { CHECK(a.load_op == SDL_GPU_LOADOP_CLEAR); }
    }
}

TEST(gfx, half_white_glass_over_black_is_half_the_light)
{
    // 188, and not 128: blended in light and then encoded (6.11).
    CHECK_EQ(red_of(blend_over(0xFF000000u, 0xFFFFFFFFu, 0.5f)), Uint8{188});
    CHECK_EQ(blend_over(0xFF204060u, 0xFFFFFFFFu, 0.0f), 0xFF204060u);
    CHECK_EQ(blend_over(0xFF204060u, 0xFF806040u, 1.0f), 0xFF806040u);
    for_random(300, [](rng& r) {
        // Two panes laid one at a time, or stuck together first: the same picture. Only
        // premultiplied colour has this property, and it is the reason to use it.
        const auto pane = [&] { return linear_rgb{r.unit(), r.unit(), r.unit()}; };
        const linear_rgb wall = pane();
        const linear_rgb c1 = pane();
        const linear_rgb c2 = pane();
        const float a1 = r.unit();
        const float a2 = r.unit();
        const linear_rgb p1{c1.r * a1, c1.g * a1, c1.b * a1};
        const linear_rgb p2{c2.r * a2, c2.g * a2, c2.b * a2};
        const linear_rgb one_at_a_time = over_premultiplied(p2, a2, over_premultiplied(p1, a1, wall));
        const linear_rgb stuck = over_premultiplied(over_premultiplied(p2, a2, p1), a2 + a1 * (1.0f - a2), wall);
        CHECK_NEAR(one_at_a_time.r, stuck.r, 1e-6f);
        CHECK_NEAR(one_at_a_time.b, stuck.b, 1e-6f);
        CHECK_NEAR(over(c1, a1, wall).g, over_premultiplied(p1, a1, wall).g, 1e-6f);
    });
}

TEST(gfx, every_direction_has_one_place_on_a_cube)
{
    for_random(2000, [](rng& r) {
        const vec3 d = r.direction();
        const cube_texel t = direction_to_cube(d);
        CHECK(t.u >= 0.0f && t.u <= 1.0f && t.v >= 0.0f && t.v <= 1.0f);
        CHECK_NEAR(normalised(cube_to_direction(t.face, t.u, t.v)), d, 1e-5f);
    });
    // The six faces make a whole sphere, 4 pi steradians, however they are cut up.
    double sum = 0.0;
    for (int j = 0; j < 16; ++j)
    {
        for (int i = 0; i < 16; ++i) { sum += 6.0 * static_cast<double>(cube_texel_solid_angle(16, i, j)); }
    }
    CHECK_NEAR(sum, 12.566370614, 1e-4);
}

TEST(gfx, batching_draws_everything_once)
{
    // 6.16: grouping may change the order and must not change the set. On its eighty-sixth try
    // this test asked for one object with none visible, and got the object: an empty list used
    // to mean "all of them".
    for_random(100, [](rng& r) {
        gpu_mesh meshes[3];
        std::vector<gpu_draw_item> items;
        std::vector<int> visible;
        for (int i = r.whole(1, 50); i > 0; --i)
        {
            gpu_draw_item it;
            it.mesh = &meshes[r.whole(0, 2)];
            it.material = uniforms_of(material{});
            it.material.roughness = r.chance(0.5f) ? 0.25f : 0.75f;
            it.blend = r.chance(0.2f) ? blend_style::premultiplied : blend_style::opaque;
            it.world_from_model = translation({static_cast<float>(items.size()), 0.0f, 0.0f});
            if (r.chance(0.8f)) { visible.push_back(static_cast<int>(items.size())); }
            items.push_back(it);
        }
        std::vector<gpu_instance> instances;
        std::vector<instance_batch> batches;
        batch_report report;
        batch_instances(items, visible, instances, batches, &report);
        int drawn = 0;
        for (const instance_batch& b : batches)
        {
            CHECK_EQ(b.first, drawn);
            drawn += b.count;
            if (b.key.blend != blend_style::opaque) { CHECK_EQ(b.count, 1); }
        }
        CHECK_EQ(drawn, static_cast<int>(visible.size()));
        CHECK_EQ(instances.size(), visible.size());
        CHECK_EQ(report.items, static_cast<int>(visible.size()));

        batch_instances(items, instances, batches);
        CHECK_EQ(instances.size(), items.size());   // asking for all of them is another question
    });
}

TEST(gfx, every_instance_is_in_the_batch_of_its_own_kind)
{
    // 9.6 groups by a hash and does not sort. So: many kinds, more than its table starts with,
    // each thing where its material is, no kind in two places, and the same order every time.
    for_random(20, [](rng& r) {
        gpu_mesh meshes[4];
        std::vector<gpu_draw_item> items;
        const int kinds = r.whole(1, 300);
        for (int i = 0; i < 2000; ++i)
        {
            const int kind = r.whole(0, kinds - 1);
            gpu_draw_item it;
            it.mesh = &meshes[kind % 4];
            it.material = uniforms_of(material{});
            it.material.roughness = static_cast<float>(kind) / 300.0f;
            it.world_from_model = translation({static_cast<float>(kind), static_cast<float>(i), 0.0f});
            items.push_back(it);
        }
        std::vector<gpu_instance> instances;
        std::vector<instance_batch> batches;
        batch_instances(items, instances, batches);
        std::vector<int> seen(static_cast<std::size_t>(kinds), 0);
        for (const instance_batch& b : batches)
        {
            const int kind = static_cast<int>(std::lround(b.key.material.roughness * 300.0f));
            ++seen[static_cast<std::size_t>(kind)];
            float last = -1.0f;
            for (int k = b.first; k < b.first + b.count; ++k)
            {
                const vec4 at = instances[static_cast<std::size_t>(k)].world_from_model.c3;
                CHECK_EQ(static_cast<int>(at.x), kind);
                CHECK(at.y > last);   // in the order they came in
                last = at.y;
            }
        }
        CHECK(std::all_of(seen.begin(), seen.end(), [](int n) { return n <= 1; }));
    });
}

// ---- Shadows, before anything is drawn (Lesson 9.5) ---------------------------------------------

TEST(gfx, the_cascades_cover_what_the_camera_sees)
{
    for_random(200, [](rng& r) {
        const cascade_settings set{.count = 1 + static_cast<int>(r.bits() % 4u), .lambda = r.range(0.0f, 1.0f), .near_d = 0.1f, .far_d = 30.0f};
        const camera_frustum cam{.world_from_view = parent_from_local({.position = r.vector(20.0f), .rotation = r.rotation()}), .fovy_radians = r.range(0.4f, 1.6f), .aspect = 1.7f};
        directional_light sun;
        sun.direction = r.direction();
        const aabb casters{.min = {-30.0f, -5.0f, -30.0f}, .max = {30.0f, 8.0f, 30.0f}};
        const cascade_fit fit = fit_cascades(set, sun, cam, casters, 1024);
        CHECK_EQ(fit.count, set.count);
        CHECK_NEAR(fit.splits[fit.count - 1], 30.0f, 1e-3);   // they end where the camera's interest does

        // A point the camera sees, and the cascade that is chosen for it by its distance.
        const float depth = r.range(0.2f, 29.9f);
        const float high = depth * std::tan(0.5f * cam.fovy_radians);
        const vec3 seen{r.range(-1.0f, 1.0f) * high * cam.aspect, r.range(-1.0f, 1.0f) * high, -depth};
        const vec3 at = xyz(cam.world_from_view * point(seen));
        int i = 0;
        while (depth > fit.splits[i]) { ++i; }
        const vec4 clip = fit.cams[i].clip_from_world * point(at);
        CHECK(std::fabs(clip.x) <= 1.001f && std::fabs(clip.y) <= 1.001f);
    });
}

TEST(gfx, nothing_within_a_lamps_clear_radius_is_in_its_shadow_map)
{
    local_light lamp{.position = {1.0f, 2.0f, 3.0f}, .range = 10.0f, .casts_shadow = true, .clear = 0.5f};
    const light_camera cam = fit_cube_face(lamp, cube_face::neg_z, 512);
    CHECK_EQ(cam.near_plane, 0.5f);
    CHECK((cam.clip_from_world * point({1.0f, 2.0f, 2.6f})).z < 0.0f);   // 0.4 away: clipped
    CHECK((cam.clip_from_world * point({1.0f, 2.0f, 2.4f})).z > 0.0f);
    lamp.kind = local_light_kind::spot;
    CHECK_EQ(fit_spot(lamp, 512).near_plane, 0.5f);
}
