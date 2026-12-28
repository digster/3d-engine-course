// tests/gpu/renderer.cpp — Lesson 9.5. The renderer, asked questions it can be wrong about.
//
// Each test puts a few things in a world, draws it into a picture of 64 by 64 pixels, and looks.
// They run on whatever graphics card there is, a software one too, so nothing here compares with
// a picture from another machine: every test compares two pictures drawn just now, or a pixel
// with a number worked out by hand.
//
// Without a card, or without the shaders beside the program, the program says so and exits with
// 77, which ctest reports as SKIPPED and not as passed. CI's graphics job does not accept that.
#include "../unit/check.hpp"

#include <engine/asset/asset_store.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/colour.hpp>
#include <engine/gfx/debug_lines.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/math/quat.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace engine;

namespace {

/// Why these tests cannot run here, or nullptr. Asked before the first of them.
const char* no_card()
{
    const std::string shader = std::string(SDL_GetBasePath()) + "shaders/scene.frag.json";
    if (!SDL_GetPathInfo(shader.c_str(), nullptr)) { return "no compiled shaders beside this program (Lesson 4.3)"; }
    if (!SDL_Init(SDL_INIT_VIDEO)) { return "SDL has no video here"; }
    gpu_device probe;
    return probe.create(nullptr, false).ok() ? nullptr : "no graphics card that SDL can use";
}
[[maybe_unused]] const bool k_asked = (test::why_not = no_card) != nullptr;

constexpr int k_side = 64;
constexpr float k_pi = 3.14159265f;

/// A world, somebody to look at it, and a renderer. The camera is at z = 5 and looks at the
/// origin, and sees 4 units there from top to bottom: 16 pixels are one unit.
class studio
{
public:
    explicit studio(world_renderer_config config = {})
    {
        config.width = k_side;
        config.height = k_side;
        config.shadow_resolution = 512;
        ready = CHECK(view.create(nullptr, config));
        // Nothing but what each test adds: no sun, no tone curve, no bloom.
        settings.sun.key.irradiance = 0.0f;
        settings.sun.ambient = {0.0f, 0.0f, 0.0f};
        settings.tone = {.op = tonemap::clamp};
        settings.bloom.enabled = false;
        eye = place(ecs::look_along({0.0f, 0.0f, 5.0f}, {}, {0.0f, 1.0f, 0.0f}));
        world.add(eye, ecs::camera{.fovy = 2.0f * std::atan(0.4f), .near_plane = 0.1f, .far_plane = 50.0f});
        (void)ecs::set_active_camera(world, eye);
        cube = assets.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        quad = assets.insert_mesh("quad", with_normals(quad_mesh(), normal_style::flat));
    }

    ecs::entity place(const transform& at)
    {
        const ecs::entity e = world.create();
        ecs::add_hierarchy_components(world, e, at);
        return e;
    }

    ecs::entity put(mesh_handle mesh, const material& m, const transform& at, bool closed = true)
    {
        const ecs::entity e = place(at);
        world.add(e, renderable{.mesh = mesh, .mat = m, .closed = closed});
        return e;
    }

    framebuffer shot()
    {
        framebuffer out(k_side, k_side);
        if (!ready) { return out; }
        (void)tree.rebuild_and_resolve(world);
        report = view.draw(world, assets, settings);
        (void)CHECK(view.read_back(out));
        return out;
    }

    asset_store assets;
    ecs::registry world;
    ecs::hierarchy tree;
    world_renderer view;
    frame_settings settings;
    frame_report report;
    ecs::entity eye;
    mesh_handle cube, quad;
    bool ready = false;
};

/// Its own light and nobody else's, so that a pixel of it is a number we chose.
material glowing(linear_rgb light)
{
    material m;
    m.tint = 0xFF000000u;
    m.emissive = light;
    return m;
}

/// A dull white thing, to be lit.
material plaster()
{
    material m;
    m.surface.roughness = 1.0f;
    return m;
}

int level(Uint32 argb) { return std::max({static_cast<int>(red_of(argb)), static_cast<int>(green_of(argb)), static_cast<int>(blue_of(argb))}); }

/// The most any channel of any pixel differs between two pictures.
int furthest(const framebuffer& a, const framebuffer& b)
{
    int worst = 0;
    for (int y = 0; y < k_side; ++y)
    {
        for (int x = 0; x < k_side; ++x)
        {
            const Uint32 p = a.pixel_at(x, y);
            const Uint32 q = b.pixel_at(x, y);
            worst = std::max({worst, std::abs(static_cast<int>(red_of(p)) - static_cast<int>(red_of(q))),
                              std::abs(static_cast<int>(green_of(p)) - static_cast<int>(green_of(q))),
                              std::abs(static_cast<int>(blue_of(p)) - static_cast<int>(blue_of(q)))});
        }
    }
    return worst;
}

/// The other way round, left to right.
framebuffer mirrored(const framebuffer& a)
{
    framebuffer out(k_side, k_side);
    for (int y = 0; y < k_side; ++y)
    {
        for (int x = 0; x < k_side; ++x) { out.row(y)[x] = a.pixel_at(k_side - 1 - x, y); }
    }
    return out;
}

} // namespace

// ---- From an entity to a pixel ----------------------------------------------------------------

TEST(gpu, an_entity_is_drawn_where_it_is)
{
    studio s;
    s.put(s.quad, glowing({1.0f, 0.0f, 0.0f}), {.position = {1.0f, 0.5f, 0.0f}}, false);
    const framebuffer p = s.shot();
    CHECK_EQ(p.pixel_at(48, 24), 0xFFFF0000u);   // one unit right and half a unit up
    CHECK_EQ(p.pixel_at(16, 24), 0xFF000000u);
    CHECK_EQ(p.pixel_at(48, 48), 0xFF000000u);
    CHECK_EQ(s.report.renderables, 1);
    CHECK_EQ(s.report.visible, 1);
    CHECK_EQ(s.report.draw_calls, 1);
    CHECK(s.report.drawn);
}

TEST(gpu, a_world_without_a_camera_is_not_drawn)
{
    studio s;
    s.world.destroy(s.eye);
    if (!s.ready) { return; }
    (void)s.tree.rebuild_and_resolve(s.world);
    CHECK(!s.view.draw(s.world, s.assets, s.settings).drawn);
}

TEST(gpu, a_child_is_drawn_where_its_parent_puts_it)
{
    studio s;
    const ecs::entity parent = s.place({.position = {-1.0f, 0.0f, 0.0f}, .rotation = quat_from_axis_angle({0.0f, 0.0f, 1.0f}, 0.5f * k_pi)});
    const ecs::entity child = s.put(s.quad, glowing({0.0f, 1.0f, 0.0f}), {.position = {1.0f, 0.0f, 0.0f}, .scale = {0.5f, 0.5f, 0.5f}}, false);
    CHECK(ecs::set_parent(s.world, child, parent) == ecs::parent_status::ok);
    const framebuffer p = s.shot();
    CHECK_EQ(p.pixel_at(16, 16), 0xFF00FF00u);   // the parent's right is up
    CHECK_EQ(p.pixel_at(32, 32), 0xFF000000u);
}

TEST(gpu, a_mirrored_cube_is_not_inside_out)
{
    studio s({.samples = 1});   // the places of the samples in a pixel are not symmetric
    s.settings.sun.key.direction = normalised(vec3{-1.0f, -1.0f, -1.0f});
    s.settings.sun.key.irradiance = 3.0f;
    const transform at{.rotation = quat_from_axis_angle({0.0f, 1.0f, 0.0f}, 0.5f), .scale = {1.5f, 1.5f, 1.5f}};
    const ecs::entity cube = s.put(s.cube, plaster(), at);
    const framebuffer plain = s.shot();
    CHECK(level(plain.pixel_at(32, 32)) > 40);

    // Mirror the cube and the light, and the picture is mirrored. Cull the wrong side, and we
    // look into the cube at its far walls.
    s.settings.sun.key.direction.x = -s.settings.sun.key.direction.x;
    transform& t = *s.world.get<transform>(cube);
    t.rotation = quat_from_axis_angle({0.0f, 1.0f, 0.0f}, -0.5f);
    t.scale.x = -t.scale.x;
    CHECK(furthest(mirrored(s.shot()), plain) <= 2);
}

// ---- What is on the card ------------------------------------------------------------------------

TEST(gpu, a_mesh_is_sent_once_and_again_when_it_changes)
{
    studio s;
    s.put(s.quad, glowing({1.0f, 1.0f, 1.0f}), {}, false);
    (void)s.shot();
    CHECK_EQ(s.report.uploads, 1);
    CHECK_EQ(s.shot().pixel_at(32, 32), 0xFFFFFFFFu);
    CHECK_EQ(s.report.uploads, 0);

    for (vec3& v : s.assets.edit_mesh(s.quad)->vertices) { v.x += 5.0f; }   // out of the picture
    CHECK_EQ(s.shot().pixel_at(32, 32), 0xFFFFFFFFu);                         // nobody has told the renderer
    s.view.changed(s.quad);
    CHECK_EQ(s.shot().pixel_at(32, 32), 0xFF000000u);
    CHECK_EQ(s.report.uploads, 1);
}

TEST(gpu, a_slot_with_a_new_tenant_is_not_the_old_mesh)
{
    studio s;
    const mesh_handle first = s.assets.insert_mesh("first", with_normals(quad_mesh(), normal_style::flat));
    const ecs::entity e = s.put(first, glowing({1.0f, 1.0f, 1.0f}), {}, false);
    CHECK_EQ(s.shot().pixel_at(32, 32), 0xFFFFFFFFu);

    CHECK_EQ(s.assets.unload_mesh(first), 1);
    (void)s.shot();
    CHECK_EQ(s.report.missing, 1);   // the component still names it, and there is nothing to draw

    mesh_data elsewhere = with_normals(quad_mesh(), normal_style::flat);
    for (vec3& v : elsewhere.vertices) { v.x += 1.0f; }
    const mesh_handle second = s.assets.insert_mesh("second", elsewhere);
    CHECK_EQ(second.index(), first.index());   // or this test tests nothing
    s.world.get<renderable>(e)->mesh = second;
    const framebuffer p = s.shot();
    CHECK_EQ(p.pixel_at(32 + 16, 32), 0xFFFFFFFFu);
    CHECK_EQ(p.pixel_at(32 - 4, 32), 0xFF000000u);
}

TEST(gpu, three_hundred_new_meshes_in_one_frame)
{
    // The first version kept what it had uploaded in a vector, and while the three hundredth
    // was being added, the first two hundred and ninety-nine moved.
    studio s;
    for (int i = 0; i < 300; ++i)
    {
        const mesh_handle m = s.assets.insert_mesh("small " + std::to_string(i), with_normals(quad_mesh(), normal_style::flat));
        s.put(m, glowing({1.0f, 1.0f, 1.0f}), {.position = {0.2f * static_cast<float>(i % 20) - 1.9f, 0.25f * static_cast<float>(i / 20) - 1.75f, 0.0f}, .scale = {0.25f, 0.3f, 1.0f}}, false);
    }
    const framebuffer p = s.shot();
    CHECK_EQ(s.report.visible, 300);
    CHECK_EQ(s.report.uploads, 300);
    int dark = 0;
    for (int y = 6; y < k_side - 6; ++y)
    {
        for (int x = 4; x < k_side - 4; ++x) { dark += level(p.pixel_at(x, y)) < 200 ? 1 : 0; }
    }
    CHECK_EQ(dark, 0);   // they tile the picture
}

TEST(gpu, a_colour_map_is_decoded_and_a_data_map_is_not)
{
    // Half grey, as a colour, is 0.216 of the light (6.1). It must come back as the same byte.
    studio s;
    material m = glowing({1.0f, 1.0f, 1.0f});
    m.emissive_map = s.assets.insert_texture("grey", texture(4, 4, 0xFF808080u, texel_space::srgb));
    s.put(s.quad, m, {}, false);
    CHECK_NEAR(level(s.shot().pixel_at(32, 32)), 0x80, 1);
}

// ---- The frame -----------------------------------------------------------------------------------

TEST(gpu, glass_is_drawn_from_the_back_whoever_came_first)
{
    const auto look_through = [](bool near_first) {
        studio s;
        material red;
        red.tint = 0xFF000000u;
        red.emissive = {1.0f, 0.0f, 0.0f};
        red.mode = alpha_mode::blend;
        red.alpha = 0.5f;
        material green = red;
        green.emissive = {0.0f, 1.0f, 0.0f};
        for (int i = 0; i < 2; ++i)
        {
            const bool is_near = (i == 0) == near_first;
            s.put(s.quad, is_near ? red : green, {.position = {0.0f, 0.0f, is_near ? 1.0f : -1.0f}, .scale = {2.0f, 2.0f, 1.0f}}, false);
        }
        return s.shot();
    };
    const framebuffer a = look_through(true);
    CHECK_EQ(furthest(a, look_through(false)), 0);
    // The nearer pane covers half of what the further one gives: red wins.
    CHECK(red_of(a.pixel_at(32, 32)) > green_of(a.pixel_at(32, 32)));
    CHECK(green_of(a.pixel_at(32, 32)) > 0);
}

TEST(gpu, culling_and_instancing_change_the_work_and_not_the_picture)
{
    studio s;
    s.settings.sun.key.direction = normalised(vec3{-0.4f, -1.0f, -0.5f});
    s.settings.sun.key.irradiance = 3.0f;
    for (int i = 0; i < 40; ++i)
    {
        const float x = static_cast<float>(i % 10) - 4.5f;   // most of them to the left or right of the picture
        s.put(s.cube, plaster(), {.position = {1.3f * x, 1.1f * static_cast<float>(i / 10) - 1.6f, 0.0f}, .rotation = quat_from_axis_angle({0.0f, 1.0f, 0.0f}, 0.3f * x), .scale = {0.6f, 0.6f, 0.6f}});
    }
    const framebuffer both = s.shot();
    CHECK_EQ(s.report.draw_calls, 1);
    const int seen = s.report.visible;
    CHECK(seen >= 8 && seen < 40);

    s.settings.instancing = false;
    CHECK_EQ(furthest(both, s.shot()), 0);
    CHECK_EQ(s.report.draw_calls, seen);

    s.settings.instancing = true;
    s.settings.culling = false;
    CHECK_EQ(furthest(both, s.shot()), 0);
    CHECK_EQ(s.report.visible, 40);
}

TEST(gpu, a_world_may_grow)
{
    // The placements of what is drawn together live in one buffer, made for the first frame.
    studio s;
    const auto add = [&](int from, int to) {
        for (int i = from; i < to; ++i)
        {
            s.put(s.cube, glowing({1.0f, 1.0f, 1.0f}), {.position = {0.3f * static_cast<float>(i % 12) - 1.65f, 0.3f * static_cast<float>(i / 12) - 1.5f, 0.0f}, .scale = {0.2f, 0.2f, 0.2f}});
        }
    };
    add(0, 2);
    CHECK_EQ(s.shot().pixel_at(6, 56), 0xFFFFFFFFu);
    add(2, 120);
    const framebuffer grown = s.shot();
    CHECK_EQ(s.report.draw_calls, 1);
    CHECK_EQ(grown.pixel_at(6, 56), 0xFFFFFFFFu);
    CHECK_EQ(grown.pixel_at(58, 13), 0xFFFFFFFFu);
}

TEST(gpu, the_sun_has_a_shadow)
{
    studio s;
    s.settings.sun.key.direction = {0.0f, 0.0f, -1.0f};   // from behind the camera, onto a wall
    s.settings.sun.key.irradiance = 3.0f;
    s.put(s.cube, plaster(), {.position = {0.0f, 0.0f, -2.0f}, .scale = {8.0f, 8.0f, 0.5f}});
    const framebuffer bare = s.shot();
    CHECK(level(bare.pixel_at(32, 32)) > 150);

    // Something behind the camera, where the camera does not see it and the sun does (6.9).
    s.put(s.cube, plaster(), {.position = {0.0f, 0.0f, 9.0f}});
    const framebuffer p = s.shot();
    CHECK_EQ(s.report.visible, 1);
    CHECK(level(p.pixel_at(32, 32)) < 5);
    CHECK_NEAR(level(p.pixel_at(4, 32)), level(bare.pixel_at(4, 32)), 1);

    s.settings.shadows.strength = 0.0f;
    CHECK(furthest(s.shot(), bare) <= 1);
}

TEST(gpu, casters_of_two_kinds_keep_their_shapes)
{
    // Shadows are drawn by the mesh and not by the thing (9.6). A tall one and a flat one, both
    // behind the camera, with the sun behind them.
    studio s;
    s.settings.sun.key.direction = {0.0f, 0.0f, -1.0f};
    s.settings.sun.key.irradiance = 3.0f;
    const auto stretched = [](float x, float y) {
        mesh_data m = with_normals(cube_mesh(), normal_style::flat);
        for (vec3& v : m.vertices) { v = {v.x * x, v.y * y, v.z}; }
        return m;
    };
    s.put(s.cube, plaster(), {.position = {0.0f, 0.0f, -2.0f}, .scale = {8.0f, 8.0f, 0.5f}});
    s.put(s.assets.insert_mesh("tall", stretched(0.4f, 2.4f)), plaster(), {.position = {-1.0f, 0.0f, 9.0f}});
    s.put(s.assets.insert_mesh("flat", stretched(1.2f, 0.4f)), plaster(), {.position = {1.0f, 0.0f, 9.0f}});
    const framebuffer p = s.shot();
    // The wall is 7 away instead of 5: 11.4 pixels to a unit.
    CHECK(level(p.pixel_at(32 - 11, 32)) < 5 && level(p.pixel_at(32 + 11, 32)) < 5);
    CHECK(level(p.pixel_at(32 - 11, 32 - 10)) < 5);     // the tall one's shadow is tall
    CHECK(level(p.pixel_at(32 + 11, 32 - 10)) > 150);   // and the flat one's is not
    CHECK(level(p.pixel_at(32 + 16, 32)) < 5);          // but wide
    CHECK(level(p.pixel_at(32 - 16, 32)) > 150);
}

TEST(gpu, a_lamp_goes_where_its_entity_goes)
{
    const auto lit = [](const transform& at, const local_light& l) {
        studio s;
        s.put(s.cube, plaster(), {.position = {0.0f, 0.0f, -1.0f}, .scale = {8.0f, 8.0f, 0.5f}});
        s.world.add(s.place(at), l);
        const framebuffer p = s.shot();
        CHECK_EQ(s.report.lamps, 1);
        return p;
    };
    const local_light spot{.kind = local_light_kind::spot, .direction = {0.0f, 0.0f, -1.0f}, .intensity = 30.0f, .inner_angle = 0.15f, .outer_angle = 0.3f};
    // A lamp two units up and turned downwards, said in two ways.
    const float down = std::atan2(1.0f, 2.0f);
    const framebuffer by_entity = lit({.position = {0.0f, 1.0f, 2.0f}, .rotation = quat_from_axis_angle({1.0f, 0.0f, 0.0f}, -down)}, spot);
    local_light by_hand = spot;
    by_hand.position = {0.0f, 1.0f, 2.0f};
    by_hand.direction = {0.0f, -std::sin(down), -std::cos(down)};
    CHECK(furthest(by_entity, lit({}, by_hand)) <= 1);
    CHECK(level(by_entity.pixel_at(32, 36)) > 100);
    CHECK_EQ(level(by_entity.pixel_at(32, 4)), 0);
}

TEST(gpu, a_lamp_shines_through_its_own_glass)
{
    const auto wall = [](float clear) {
        studio s;
        s.put(s.cube, plaster(), {.position = {0.0f, 0.0f, -1.5f}, .scale = {8.0f, 8.0f, 0.5f}});
        s.put(s.cube, plaster(), {.scale = {0.5f, 0.5f, 0.5f}});   // and the lamp is in it
        s.world.add(s.place({}), local_light{.intensity = 10.0f, .casts_shadow = true, .clear = clear});
        return level(s.shot().pixel_at(50, 32));
    };
    CHECK(wall(0.0f) < 5);
    CHECK(wall(0.3f) > 100);
}

TEST(gpu, a_sky_is_the_right_way_round_on_all_six_sides)
{
    // Every texel's colour says in which direction it is. Uploading a cube map got this wrong for
    // twenty lessons: all six sides were the last one (9.5 §7), and nobody had turned round.
    studio s;
    cube_map compass(64, 1);
    for (int f = 0; f < k_cube_faces; ++f)
    {
        for (int y = 0; y < 64; ++y)
        {
            for (int x = 0; x < 64; ++x)
            {
                const vec3 d = cube_to_direction(static_cast<cube_face>(f), (static_cast<float>(x) + 0.5f) / 64.0f, (static_cast<float>(y) + 0.5f) / 64.0f);
                compass.face(static_cast<cube_face>(f)).row(y)[x] = {0.5f + 0.4f * d.x, 0.5f + 0.4f * d.y, 0.5f + 0.4f * d.z};
            }
        }
    }
    CHECK(s.view.set_sky(compass, compass));
    for (const vec3 forward : {vec3{1.0f, 0.0f, 0.0f}, vec3{-1.0f, 0.0f, 0.0f}, vec3{0.0f, 1.0f, 0.0f}, vec3{0.0f, -1.0f, 0.0f}, vec3{0.0f, 0.0f, 1.0f}, vec3{0.0f, 0.0f, -1.0f}})
    {
        const vec3 up = forward.y == 0.0f ? vec3{0.0f, 1.0f, 0.0f} : vec3{0.0f, 0.0f, 1.0f};
        const vec3 right = cross(forward, up);
        *s.world.get<transform>(s.eye) = ecs::look_along({}, forward, up);
        const framebuffer p = s.shot();
        for (const vec2 at : {vec2{32.0f, 32.0f}, vec2{8.0f, 20.0f}, vec2{50.0f, 4.0f}})
        {
            // The same ray, by hand: the picture is 0.8 high at a distance of 1.
            const vec3 d = normalised(forward + right * (0.4f * ((at.x + 0.5f) / 32.0f - 1.0f)) + up * (0.4f * (1.0f - (at.y + 0.5f) / 32.0f)));
            const Uint32 want = to_encoded(linear_rgb{0.5f + 0.4f * d.x, 0.5f + 0.4f * d.y, 0.5f + 0.4f * d.z});
            const Uint32 got = p.pixel_at(static_cast<int>(at.x), static_cast<int>(at.y));
            CHECK_NEAR(static_cast<int>(red_of(got)), static_cast<int>(red_of(want)), 1);
            CHECK_NEAR(static_cast<int>(green_of(got)), static_cast<int>(green_of(want)), 1);
            CHECK_NEAR(static_cast<int>(blue_of(got)), static_cast<int>(blue_of(want)), 1);
        }
    }
}

TEST(gpu, light_from_the_sky_comes_from_where_it_is_bright)
{
    studio s;
    s.put(s.cube, plaster(), {.scale = {1.5f, 1.5f, 1.5f}});
    sky_settings dark;
    dark.zenith = dark.horizon = dark.ground = dark.ground_horizon = {0.0f, 0.0f, 0.0f};
    dark.sun_radiance = {40.0f, 40.0f, 40.0f};
    dark.sun_angular_radius_deg = 5.0f;
    const auto front = [&](vec3 sun) {
        dark.sun_direction = sun;
        const cube_map sky = make_sky_environment(64, dark);
        CHECK(s.view.set_sky(sky, sky));
        return level(s.shot().pixel_at(32, 32));
    };
    CHECK(front({0.0f, 0.1f, 1.0f}) > 120);
    CHECK(front({0.0f, 0.1f, -1.0f}) < 40);
}

TEST(gpu, the_sky_is_behind_everything_and_its_sun_shines_once)
{
    studio s;
    sky_settings plain;
    plain.zenith = plain.horizon = {0.2f, 0.4f, 0.6f};
    plain.ground = plain.ground_horizon = {0.2f, 0.4f, 0.6f};
    plain.sun_direction = {0.0f, 0.4f, 1.0f};   // behind us: it would light what we see, and is not in the picture
    plain.sun_radiance = {0.0f, 0.0f, 0.0f};
    s.put(s.cube, plaster(), {.scale = {1.5f, 1.5f, 1.5f}});
    CHECK(s.view.set_sky(plain));
    const framebuffer p = s.shot();
    const Uint32 corner = p.pixel_at(3, 3);
    CHECK_NEAR(static_cast<int>(red_of(corner)), static_cast<int>(red_of(to_encoded(plain.zenith))), 1);
    CHECK_NEAR(static_cast<int>(blue_of(corner)), static_cast<int>(blue_of(to_encoded(plain.zenith))), 1);
    // White, in a world that is the same colour all round, is that colour (6.15's furnace).
    CHECK_NEAR(static_cast<int>(green_of(p.pixel_at(32, 32))), static_cast<int>(green_of(corner)), 12);

    // The sun is a light with a direction. In the sky it is only something to look at.
    plain.sun_radiance = {6000.0f, 6000.0f, 6000.0f};
    plain.sun_angular_radius_deg = 5.0f;   // a smaller one can hide between the texels of a baked map
    CHECK(s.view.set_sky(plain));
    CHECK_EQ(furthest(s.shot(), p), 0);
}

TEST(gpu, the_biggest_frame_it_may_ask_for)
{
    // Every cascade, every lamp with a shadow, every level of bloom and as many steps of sparks
    // as a frame may have. The frame graph has a fixed number of places for each of those.
    studio s({.samples = 4, .spot_shadows = 4, .point_shadows = 2, .sparks = 1024});
    if (!s.ready) { return; }
    s.settings.sun.key.irradiance = 1.0f;
    s.settings.cascades.count = 4;
    s.settings.bloom.enabled = true;
    s.settings.bloom.levels = 8;
    s.put(s.cube, plaster(), {.position = {0.0f, 0.0f, -2.0f}, .scale = {8.0f, 8.0f, 0.5f}});
    for (int i = 0; i < 6; ++i)
    {
        s.world.add(s.place({.position = {static_cast<float>(i) - 2.5f, 0.0f, 0.0f}}),
                    local_light{.kind = i < 4 ? local_light_kind::spot : local_light_kind::point, .direction = {0.0f, 0.0f, -1.0f}, .casts_shadow = true});
    }
    for (int i = 0; i < 8; ++i) { s.view.step_sparks({}, 1.0f / 60.0f); }
    const framebuffer p = s.shot();
    CHECK(s.report.drawn);
    CHECK_EQ(s.report.passes, 4 + 4 + 2 * 6 + (8 + 2) + 1 + (8 + 7) + 1);
    CHECK(level(p.pixel_at(32, 32)) > 100);

    // And one that is too big is refused when it is made, not in the middle of a game.
    world_renderer greedy;
    CHECK(!greedy.create(nullptr, {.point_shadows = 5, .width = 64, .height = 64}));
}

TEST(gpu, one_pass_at_a_time_is_the_same_picture)
{
    studio s;
    s.settings.sun.key.direction = normalised(vec3{-0.4f, -1.0f, -0.5f});
    s.settings.sun.key.irradiance = 3.0f;
    s.settings.bloom.enabled = true;
    for (int i = 0; i < 9; ++i) { s.put(s.cube, plaster(), {.position = {static_cast<float>(i % 3) - 1.0f, static_cast<float>(i / 3) - 1.0f, 0.0f}, .scale = {0.5f, 0.5f, 0.5f}}); }
    const framebuffer usual = s.shot();
    if (!s.ready) { return; }
    s.view.time_next_frame();
    CHECK_EQ(furthest(usual, s.shot()), 0);
    // What came before, a command buffer with nothing in it, and then every pass.
    CHECK_EQ(static_cast<int>(s.view.pass_costs().size()), s.report.passes + 2);
    for (const auto& p : s.view.pass_costs()) { CHECK(p.ms > 0.0f && p.name != nullptr); }
    // Nine cubes and three cascades: one draw for each map.
    CHECK_EQ(s.report.shadow_calls, 3);
}

TEST(gpu, sparks_fly)
{
    studio s({.samples = 1, .sparks = 1024});
    emitter_settings fire;
    fire.origin = {0.0f, -1.0f, 0.0f};
    fire.rate = 6000.0f;
    CHECK_EQ(level(s.shot().pixel_at(32, 40)), 0);
    for (int frame = 0; frame < 4; ++frame)
    {
        if (!s.ready) { return; }
        for (int i = 0; i < 4; ++i) { s.view.step_sparks(fire, 1.0f / 60.0f); }
        (void)s.shot();
    }
    CHECK(level(s.shot().pixel_at(32, 40)) > 100);
}

// ---- While it runs (Lesson 9.9) -------------------------------------------------------------------

TEST(gpu, new_shaders_and_nobody_notices)
{
    studio s({.samples = 1, .sparks = 1024});
    s.settings.sun.key.direction = normalised(vec3{-0.4f, -1.0f, -0.5f});
    s.settings.sun.key.irradiance = 3.0f;
    s.settings.bloom.enabled = true;
    (void)s.put(s.cube, plaster(), {.scale = {0.7f, 0.7f, 0.7f}});
    const framebuffer before = s.shot();
    if (!s.ready) { return; }
    // Right after a frame, while the card may still be at work with the old ones. Many times,
    // so that whoever lets go of something too early is found out (CI has the validation layers).
    for (int i = 0; i < 8; ++i)
    {
        CHECK(s.view.reload_shaders());
        CHECK_EQ(furthest(before, s.shot()), 0);
    }
    // And the fire can be lit again.
    emitter_settings fire;
    fire.origin = {0.0f, -1.0f, 1.0f};
    fire.rate = 6000.0f;
    for (int i = 0; i < 16; ++i)
    {
        s.view.step_sparks(fire, 1.0f / 60.0f);
        (void)s.shot();
    }
    CHECK(furthest(before, s.shot()) > 100);
}

TEST(gpu, a_shader_that_does_not_work_changes_nothing)
{
    studio s;
    (void)s.put(s.cube, glowing({0.5f, 0.2f, 0.1f}), {});
    const framebuffer before = s.shot();
    if (!s.ready) { return; }
    const std::string file = std::string(SDL_GetBasePath()) + "shaders/skybox.frag.json";
    const std::string away = file + ".away";
    CHECK(SDL_RenamePath(file.c_str(), away.c_str()));
    CHECK(!s.view.reload_shaders());
    CHECK_EQ(furthest(before, s.shot()), 0);
    CHECK(SDL_RenamePath(away.c_str(), file.c_str()));
    CHECK(s.view.reload_shaders());
    CHECK_EQ(furthest(before, s.shot()), 0);
}

TEST(gpu, a_shader_that_wants_something_else_is_refused)
{
    // It compiles, and the card would take it. But C++ binds one texture for the sky, and this one
    // reads a dozen: what they are then is anybody's guess.
    studio s;
    (void)s.put(s.cube, glowing({0.5f, 0.2f, 0.1f}), {});
    const framebuffer before = s.shot();
    if (!s.ready) { return; }
    const std::string dir = std::string(SDL_GetBasePath()) + "shaders/";
    const char* const kinds[] = {".json", ".spv", ".msl", ".dxil"};
    for (const char* k : kinds)
    {
        (void)SDL_RenamePath((dir + "skybox.frag" + k).c_str(), (dir + "skybox.frag" + k + ".away").c_str());
        (void)SDL_CopyFile((dir + "scene.frag" + k).c_str(), (dir + "skybox.frag" + k).c_str());
    }
    CHECK(!s.view.reload_shaders());
    for (const char* k : kinds) { (void)SDL_RenamePath((dir + "skybox.frag" + k + ".away").c_str(), (dir + "skybox.frag" + k).c_str()); }
    CHECK_EQ(furthest(before, s.shot()), 0);
    CHECK(s.view.reload_shaders());
}

TEST(gpu, new_data_behind_an_old_handle_is_drawn)
{
    studio s;
    const texture_handle paint = s.assets.insert_texture("paint", texture(4, 4, 0xFFFF0000u));
    material m = plaster();
    m.albedo_map = paint;
    (void)s.put(s.quad, m, {.scale = {4.0f, 4.0f, 1.0f}}, false);
    s.settings.sun.key.direction = {0.0f, 0.0f, -1.0f};
    s.settings.sun.key.irradiance = 3.0f;
    const Uint32 red = s.shot().pixel_at(32, 32);
    if (!s.ready) { return; }
    CHECK(red_of(red) > 50 + blue_of(red));

    // Another colour and another size, as `asset_store::reload` would do it.
    *s.assets.edit_texture(paint) = texture(16, 16, 0xFF0000FFu);
    CHECK_EQ(s.shot().pixel_at(32, 32), red);   // the card has a copy, and nobody has told it
    s.view.changed(paint);
    const Uint32 blue = s.shot().pixel_at(32, 32);
    CHECK(blue_of(blue) > 50 + red_of(blue));
}

// ---- Lines (Lesson 9.11) --------------------------------------------------------------------------

TEST(gpu, a_line_is_as_wide_as_it_should_be)
{
    // The eye is at z = 5 and sees 4 metres from top to bottom at the middle: 16 pixels a metre.
    studio s;
    debug_lines lines;
    const auto shot = [&] {
        framebuffer out(k_side, k_side);
        (void)s.tree.rebuild_and_resolve(s.world);
        (void)s.view.draw(s.world, s.assets, s.settings, nullptr, {}, &lines);
        (void)CHECK(s.view.read_back(out));
        return out;
    };
    if (!s.ready) { return; }
    const auto tall = [](const framebuffer& f, int x) {
        int n = 0;
        for (int y = 0; y < k_side; ++y) { n += level(f.pixel_at(x, y)) > 128 ? 1 : 0; }
        return n;
    };
    for (const float pixels : {2.0f, 6.0f})
    {
        lines.clear();
        lines.pen(pixels);
        lines.line({-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 0xFFFF8000u);
        const framebuffer f = shot();
        CHECK_NEAR(tall(f, 32), pixels, 1.0);
        CHECK_EQ(tall(f, 8), 0);                                    // it ends where it ends
        const Uint32 c = f.pixel_at(32, 32);
        CHECK(red_of(c) == 255 && std::abs(static_cast<int>(green_of(c)) - 128) <= 1 && blue_of(c) == 0);   // and is not lit
    }
    // The same width far away, and nothing hides it.
    (void)s.put(s.cube, glowing({0.0f, 0.0f, 0.0f}), {.scale = {9.0f, 9.0f, 0.5f}});
    lines.clear();
    lines.pen(6.0f);
    lines.line({-20.0f, 0.0f, -40.0f}, {20.0f, 0.0f, -40.0f}, 0xFFFFFFFFu);
    CHECK_NEAR(tall(shot(), 32), 6.0, 1.0);
    // One end behind the eye: cut off, and not turned round.
    lines.clear();
    lines.line({0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 60.0f}, 0xFFFFFFFFu);
    const framebuffer half = shot();
    CHECK(level(half.pixel_at(50, 32)) > 200);
    CHECK_EQ(level(half.pixel_at(14, 32)), 0);
    // And both.
    lines.clear();
    lines.line({-1.0f, 0.0f, 9.0f}, {1.0f, 0.0f, 9.0f}, 0xFFFFFFFFu);
    CHECK_EQ(level(shot().pixel_at(32, 32)), 0);
}
