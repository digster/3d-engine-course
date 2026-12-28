// tests/unit/assets.cpp — Lesson 9.2.
//
// Loaders are where other people's data meets our arithmetic, so this file is mostly
// regressions: every test whose comment gives a date is a bug that shipped.
#include "check.hpp"

#include <engine/asset/asset_store.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/obj.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/quat.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

using namespace engine;
using test::for_random;
using test::rng;

namespace {

/// A directory for one test's files, gone when the test is.
struct scratch_directory
{
    std::filesystem::path path;
    explicit scratch_directory(const char* name)
        : path(std::filesystem::temp_directory_path() / test::only_ours("engine_tests") / name)
    {
        std::filesystem::create_directories(path);
    }
    ~scratch_directory()
    {
        std::error_code ignored;   // a failure to tidy up is not a failure of the test
        std::filesystem::remove_all(path, ignored);
        std::filesystem::remove(path.parent_path(), ignored);   // if it was the last in there
    }
    scratch_directory(const scratch_directory&) = delete;
    scratch_directory& operator=(const scratch_directory&) = delete;
    [[nodiscard]] std::string write(const char* name, const std::string& text) const
    {
        std::ofstream(path / name, std::ios::binary) << text;
        return (path / name).string();
    }
};

std::string base64(const std::string& in)
{
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (std::size_t i = 0; i < in.size(); i += 3)
    {
        const std::size_t n = std::min<std::size_t>(3, in.size() - i);
        std::uint32_t v = 0;
        for (std::size_t j = 0; j < 3; ++j) { v = (v << 8) | (j < n ? static_cast<std::uint8_t>(in[i + j]) : 0u); }
        for (std::size_t j = 0; j < 4; ++j) { out += j <= n ? k[(v >> (18 - 6 * j)) & 63u] : '='; }
    }
    return out;
}

/// One triangle: three uint16 indices, two bytes of padding, three float positions.
std::string triangle_bytes()
{
    std::string b(44, '\0');
    const std::uint16_t index[3] = {0, 1, 2};
    const float position[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    std::memcpy(b.data(), index, sizeof index);
    std::memcpy(b.data() + 8, position, sizeof position);
    return b;
}

const char* const k_positions = R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})";

std::string triangle_file(const std::string& uri, const std::string& extra = "", const std::string& positions = k_positions)
{
    return R"({"asset":{"version":"2.0"},)" + extra + R"("buffers":[{"byteLength":44,"uri":")" + uri + R"("}],"bufferViews":[)"
         + R"({"buffer":0,"byteOffset":0,"byteLength":6},{"buffer":0,"byteOffset":8,"byteLength":36}],"accessors":[)"
         + R"({"bufferView":0,"componentType":5123,"count":3,"type":"SCALAR"},)" + positions + R"(],"meshes":[{"primitives":[)"
         + R"({"attributes":{"POSITION":1},"indices":0}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
}

std::string embedded() { return "data:application/octet-stream;base64," + base64(triangle_bytes()); }

gltf_report parse(const std::string& text, gltf_scene_data& out)
{
    return parse_gltf(std::as_bytes(std::span<const char>(text.data(), text.size())), nullptr, out);
}

/// A flat n x n grid as a glTF file with 32-bit indices, and no normals.
std::string grid_file(int n)
{
    std::string bin;
    const auto put = [&](const void* p, std::size_t size) { bin.append(static_cast<const char*>(p), size); };
    for (int y = 0; y < n; ++y)
    {
        for (int x = 0; x < n; ++x)
        {
            const float p[3] = {static_cast<float>(x), static_cast<float>((x * 7 + y * 13) % 5), static_cast<float>(y)};
            put(p, sizeof p);
        }
    }
    const std::size_t at = bin.size();
    for (int y = 0; y + 1 < n; ++y)
    {
        for (int x = 0; x + 1 < n; ++x)
        {
            const auto a = static_cast<std::uint32_t>(y * n + x);
            const auto u = static_cast<std::uint32_t>(n);
            const std::uint32_t t[6] = {a, a + u, a + u + 1, a, a + u + 1, a + 1};
            put(t, sizeof t);
        }
    }
    const std::string total = std::to_string(bin.size());
    return R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":)" + total + R"(,"uri":"data:application/octet-stream;base64,)" + base64(bin)
         + R"("}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":)" + std::to_string(at) + R"(},{"buffer":0,"byteOffset":)"
         + std::to_string(at) + R"(,"byteLength":)" + std::to_string(bin.size() - at)
         + R"(}],"accessors":[{"bufferView":0,"componentType":5126,"count":)" + std::to_string(n * n)
         + R"(,"type":"VEC3","min":[0,0,0],"max":[9999,9999,9999]},{"bufferView":1,"componentType":5125,"count":)"
         + std::to_string(6 * (n - 1) * (n - 1)) + R"(,"type":"SCALAR"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],)"
         + R"("nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
}

/// Does every triangle of the grid come back with its own three corners, in order?
bool is_the_grid(const gltf_scene_data& s, int n)
{
    int k = 0;
    const int cells = (n - 1) * (n - 1);
    for (const gltf_primitive& p : s.primitives)
    {
        for (const std::uint16_t i : p.geometry.indices)
        {
            const int cell = k / 6;
            if (cell >= cells) { return false; }
            const int dx[6] = {0, 0, 1, 0, 1, 1};
            const int dy[6] = {0, 1, 1, 0, 1, 0};
            const vec3 v = p.geometry.vertices[i];
            if (v.x != static_cast<float>(cell % (n - 1) + dx[k % 6]) || v.z != static_cast<float>(cell / (n - 1) + dy[k % 6])) { return false; }
            ++k;
        }
    }
    return k == cells * 6;
}

} // namespace

TEST(assets, a_mesh_survives_an_obj_file)
{
    const scratch_directory dir("obj");
    for_random(30, [&](rng& r) {
        mesh_data m;
        const int n = r.whole(3, 40);
        for (int i = 0; i < n; ++i) { m.vertices.push_back(r.vector(100.0f)); }
        for (int i = r.whole(1, 40); i > 0; --i)
        {
            // Three DIFFERENT corners: the loader drops a triangle with no area, on purpose.
            const int a = r.whole(0, n - 1);
            const int b = (a + r.whole(1, n - 1)) % n;
            int c = r.whole(0, n - 1);
            while (c == a || c == b) { c = (c + 1) % n; }
            for (const int k : {a, b, c}) { m.indices.push_back(static_cast<std::uint16_t>(k)); }
        }
        const std::string path = (dir.path / "m.obj").string();
        mesh_data back;
        CHECK(save_obj(path.c_str(), m.view()));
        CHECK(load_obj(path.c_str(), back).ok());
        CHECK_EQ(back.indices.size(), m.indices.size());
        bool same = back.indices.size() == m.indices.size();
        for (std::size_t i = 0; same && i < m.indices.size(); ++i) { same = back.vertices[back.indices[i]] == m.vertices[m.indices[i]]; }
        CHECK(same);   // exactly: nine digits are enough to bring a float back (3.5)
    });
}

TEST(assets, two_vertices_a_whisker_apart_stay_two)
{
    // December 2026: positions were matched by a 96-bit key folded into 64, and these two
    // fold to the same one. The pair was found by solving for it, not by luck.
    const auto bits = [](float f) { std::uint32_t b = 0; std::memcpy(&b, &f, 4); return b; };
    const auto folded = [&](vec3 v) {
        return ((std::uint64_t{bits(v.x)} << 32) | bits(v.y)) ^ (std::uint64_t{bits(v.z)} * 1099511628211ull);
    };
    const vec3 p{1.0f, 2.0f, 3.0f};
    vec3 q{0.0f, 0.0f, std::nextafter(p.z, 4.0f)};
    const std::uint64_t need = folded(p) ^ folded(q);
    const auto hi = static_cast<std::uint32_t>(need >> 32);
    const auto lo = static_cast<std::uint32_t>(need);
    std::memcpy(&q.x, &hi, 4);
    std::memcpy(&q.y, &lo, 4);
    CHECK_EQ(folded(p), folded(q));
    const scratch_directory dir("near");
    mesh_data m;
    m.vertices = {p, q, {0.0f, 0.0f, 5.0f}};
    m.indices = {0, 1, 2};
    mesh_data back;
    const std::string path = (dir.path / "near.obj").string();
    CHECK(save_obj(path.c_str(), m.view()) && load_obj(path.c_str(), back).ok());
    CHECK_EQ(back.vertices.size(), 3u);
}

TEST(assets, a_byte_order_mark_is_not_a_vertex)
{
    const std::string text = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    mesh_data m;
    CHECK(parse_obj("\xEF\xBB\xBF" + text, m).ok());
    CHECK_EQ(m.vertices.size(), 3u);
}

TEST(assets, a_bare_file_name_finds_its_neighbours)
{
    // December 2026: "tri.gltf" failed where "./tri.gltf" worked.
    const scratch_directory dir("bare");
    (void)dir.write("tri.bin", triangle_bytes());
    (void)dir.write("tri.gltf", triangle_file("tri.bin"));
    const std::filesystem::path before = std::filesystem::current_path();
    std::filesystem::current_path(dir.path);
    gltf_scene_data s;
    CHECK(load_gltf("./tri.gltf", s).ok());
    CHECK(load_gltf("tri.gltf", s).ok());
    std::filesystem::current_path(before);
    CHECK_EQ(s.primitives.size(), 1u);
}

TEST(assets, a_file_we_cannot_read_is_refused)
{
    // December 2026: a Draco file loaded as "ok", with every vertex at the origin.
    gltf_scene_data s;
    const std::string draco = R"("extensionsUsed":["KHR_draco_mesh_compression"],"extensionsRequired":["KHR_draco_mesh_compression"],)";
    CHECK(parse(triangle_file(embedded(), draco), s).status == gltf_status::unsupported_extension);
    CHECK(s.primitives.empty());
    // Used and not required means "looks better with it": load without.
    CHECK(parse(triangle_file(embedded(), R"("extensionsUsed":["KHR_materials_clearcoat"],)"), s).ok());
}

TEST(assets, a_count_from_a_file_is_not_believed)
{
    // December 2026: a few hundred bytes of JSON could ask for any amount of memory. In the
    // second, 12 x (2^62 + 2) wraps round to 24, which fits the buffer.
    gltf_scene_data s;
    CHECK(!parse(triangle_file(embedded(), "", R"({"componentType":5126,"count":2000000000000,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})"), s).ok());
    CHECK(!parse(triangle_file(embedded(), "", R"({"bufferView":1,"componentType":5126,"count":4611686018427387906,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})"), s).ok());
}

TEST(assets, a_mesh_past_sixteen_bits_keeps_its_triangles)
{
    // 6.19. The second is the silent one: 22,500 vertices are well under the ceiling, and
    // making flat normals for them needs 133,206.
    for (int n : {300, 150, 20})
    {
        gltf_scene_data s;
        CHECK(parse(grid_file(n), s).ok());
        CHECK(is_the_grid(s, n));
        for (const gltf_primitive& p : s.primitives) { CHECK(p.geometry.vertices.size() <= 65536u); }
    }
}

TEST(assets, a_material_reads_every_slot)
{
    gltf_scene_data s;
    const std::string m = R"("extensionsUsed":["KHR_materials_emissive_strength"],"images":[{"uri":"a%20b.png"},{"uri":"orm.png"}],)"
                          R"("textures":[{"source":0},{"source":1}],"materials":[{"pbrMetallicRoughness":{"baseColorFactor":[0.5,0.25,0.125,1],)"
                          R"("baseColorTexture":{"index":0},"metallicFactor":0.25,"roughnessFactor":0.75,"metallicRoughnessTexture":{"index":1}},)"
                          R"("occlusionTexture":{"index":1,"strength":0.5},"emissiveFactor":[1,0.5,0],"doubleSided":true,)"
                          R"("extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":3}}}],)";
    CHECK(parse(triangle_file(embedded(), m), s).ok());
    CHECK_EQ(s.materials.size(), 1u);
    if (s.materials.size() != 1u) { return; }
    const gltf_material_desc& d = s.materials[0];
    CHECK(s.images[0].uri == "a b.png");
    CHECK_EQ(d.base_colour_map.image, 0);
    CHECK_EQ(d.metallic_roughness.image, 1);
    CHECK_EQ(d.occlusion.image, 1);
    CHECK_NEAR(d.base_colour.g, 0.25f, 0.0f);
    CHECK_NEAR(d.surface.metallic, 0.25f, 0.0f);
    CHECK_NEAR(d.surface.roughness, 0.75f, 0.0f);
    CHECK_NEAR(d.occlusion_strength, 0.5f, 0.0f);
    CHECK_NEAR(d.emissive_factor.r, 3.0f, 0.0f);
    CHECK_NEAR(d.emissive_factor.g, 1.5f, 0.0f);
}

TEST(assets, the_models_we_ship_load_whole)
{
    // The numbers are the files' own, read out of their JSON by another program. Pasting what
    // the loader printed would test that it still does whatever it did.
    struct expected
    {
        const char* name;
        int triangles;
    };
    asset_store store{search_path{}};
    store.paths().add_root("assets");
    for (const expected& e : {expected{"lantern.glb", 3848}, expected{"shapes.glb", 36}, expected{"cube.gltf", 12}})
    {
        const model_load m = store.load_model(e.name);
        CHECK(m.ok());
        CHECK_EQ(m.report.triangles, e.triangles);
        CHECK_EQ(m.textures_missing, 0);
        for (const auto& g : m.meshes) { CHECK(store.mesh_at(g) != nullptr); }
        // Every primitive has a material, including the one whose file gives it none.
        for (const auto& h : m.mesh_material) { CHECK(store.material_at(h) != nullptr); }
    }
}

TEST(assets, asking_for_a_model_again_gives_all_of_it_again)
{
    // Lesson 9.8, December 2026: the second time there were meshes, and neither places for them
    // nor materials. `spawn_model` then read past the end of both lists.
    asset_store store{search_path{}};
    store.paths().add_root("assets");
    const model_load first = store.load_model("lantern.glb");
    const model_load second = store.load_model("lantern.glb");
    CHECK(!first.cached && second.cached);
    CHECK(second.meshes == first.meshes);
    CHECK(second.materials == first.materials);
    CHECK(second.mesh_material == first.mesh_material);
    CHECK_EQ(second.placements.size(), first.meshes.size());
    CHECK_EQ(second.report.triangles, first.report.triangles);
    CHECK_EQ(store.counters().files_read, 1);

    // A model that has lost a piece is not that model any more.
    const model_load shapes = store.load_model("shapes.glb");
    (void)store.unload_mesh(shapes.meshes.back());
    const model_load third = store.load_model("shapes.glb");
    CHECK(third.ok() && !third.cached);
    CHECK_EQ(third.meshes.size(), shapes.meshes.size());
    for (const mesh_handle h : third.meshes) { CHECK(store.mesh_at(h) != nullptr); }
}

TEST(assets, only_the_shader_formats_on_disk_are_offered)
{
    // December 2026: SDL picks the GPU backend from the formats it is offered. Offer DXIL that
    // was never built and Windows chooses D3D12, which then has no shaders.
    const scratch_directory dir("shaders");
    const std::string where = dir.path.string();
    CHECK(shader_formats_in(where.c_str()) == SDL_GPU_SHADERFORMAT_INVALID);
    (void)dir.write("a.vert.json", "{}");
    CHECK(shader_formats_in(where.c_str()) == SDL_GPU_SHADERFORMAT_INVALID);
    (void)dir.write("a.vert.spv", "x");
    (void)dir.write("a.vert.msl", "x");
    CHECK(shader_formats_in(where.c_str()) == (SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL));
    (void)dir.write("a.vert.dxil", "x");
    CHECK((shader_formats_in(where.c_str()) & SDL_GPU_SHADERFORMAT_DXIL) != 0u);
    CHECK(shader_formats_in((where + "/not_here").c_str()) == SDL_GPU_SHADERFORMAT_INVALID);
}

TEST(assets, a_model_put_into_a_world_goes_where_it_is_put)
{
    asset_store store{search_path{}};
    store.paths().add_root("assets");
    const model_load model = store.load_model("shapes.glb");
    CHECK(model.ok() && model.meshes.size() > 1);
    ecs::registry world;
    const transform at{.position = {3.0f, 0.0f, -2.0f}, .rotation = quat_from_axis_angle({0.0f, 1.0f, 0.0f}, 0.7f), .scale = {2.0f, 2.0f, 2.0f}};
    const ecs::entity whole = spawn_model(world, store, model, at);
    const ecs::entity again = spawn_model(world, store, model);
    ecs::hierarchy tree;
    (void)tree.rebuild_and_resolve(world);

    std::size_t parts = 0;
    world.view<ecs::world_transform, renderable, ecs::parent>().each([&](const ecs::world_transform& w, const renderable& r, const ecs::parent& p) {
        if (p.value != whole) { return; }
        ++parts;
        const auto it = std::find(model.meshes.begin(), model.meshes.end(), r.mesh);
        CHECK(it != model.meshes.end());
        const mat4 want = parent_from_local(at) * model.placements[static_cast<std::size_t>(it - model.meshes.begin())];
        for (const vec3 corner : {vec3{0.0f, 0.0f, 0.0f}, vec3{1.0f, 0.0f, 0.0f}, vec3{0.0f, 1.0f, 0.0f}, vec3{0.0f, 0.0f, 1.0f}})
        {
            CHECK_NEAR(xyz(w.matrix * point(corner)), xyz(want * point(corner)), 1e-4);
        }
    });
    CHECK_EQ(parts, model.meshes.size());

    // Remove one, and the other is still whole, with the same meshes.
    CHECK_EQ(ecs::destroy_subtree(world, whole), parts + 1);
    CHECK(world.alive(again));
    std::size_t left = 0;
    world.view<renderable>().each([&](const renderable&) { ++left; });
    CHECK_EQ(left, parts);
}

// ---- Reading again (Lesson 9.9) -------------------------------------------------------------------

namespace {

/// Three by five, all of it #336699.
constexpr unsigned char k_small_png[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x03,
    0x00, 0x00, 0x00, 0x05, 0x08, 0x02, 0x00, 0x00, 0x00, 0x0f, 0x13, 0xc1, 0xf5, 0x00, 0x00, 0x00, 0x10, 0x49, 0x44, 0x41,
    0x54, 0x78, 0xda, 0x63, 0x30, 0x4e, 0x9b, 0x09, 0x41, 0x0c, 0x44, 0xb2, 0x00, 0xba, 0x85, 0x11, 0xef, 0xa6, 0xbc, 0x5b,
    0x31, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};

/// Put one file over another in one step, as a good editor does.
void replace(const std::filesystem::path& by, const std::filesystem::path& at)
{
    const std::filesystem::path beside = at.string() + ".tmp";
    std::filesystem::copy_file(by, beside, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::rename(beside, at);
}

} // namespace

TEST(assets, a_file_read_again_is_behind_the_old_handle)
{
    const scratch_directory dir("again");
    asset_store store{search_path{}};
    store.paths().add_root(dir.path.string());
    replace("assets/cube.obj", dir.path / "thing.obj");
    replace("assets/uv_grid.png", dir.path / "picture.png");
    const mesh_handle mesh = store.load_mesh("thing.obj").handle;
    const mesh_handle bare = store.load_mesh("thing.obj", {.flip_uv_v = false}).handle;
    const mesh_handle made = store.derive_mesh(mesh, with_normals(cube_mesh(), normal_style::flat));
    const texture_handle colours = store.load_texture("picture.png").handle;
    const texture_handle numbers = store.load_texture("picture.png", texel_space::linear).handle;
    CHECK_EQ(store.files().size(), std::size_t{2});
    const std::size_t cube = store.mesh_at(mesh)->triangle_count();
    const int width = store.texture_at(colours)->width();

    replace("assets/torus.obj", dir.path / "thing.obj");
    const asset_reload r = store.reload("thing.obj");
    CHECK(r.ok && !r.model);
    CHECK_EQ(r.meshes.size(), std::size_t{2});   // both ways of reading it
    CHECK(store.mesh_at(mesh)->triangle_count() > 10 * cube);
    CHECK_EQ(store.mesh_at(bare)->triangle_count(), store.mesh_at(mesh)->triangle_count());
    CHECK_NEAR(store.mesh_at(mesh)->uvs[1].y, 1.0f - store.mesh_at(bare)->uvs[1].y, 1.0e-6f);
    CHECK(store.mesh_at(made) == nullptr);       // it was made from what is no more
    CHECK_EQ(store.find_mesh("thing.obj"), mesh);

    // A picture of another size, in both of its readings.
    (void)dir.write("picture.png", std::string(reinterpret_cast<const char*>(k_small_png), sizeof k_small_png));
    const asset_reload p = store.reload("picture.png");
    CHECK(p.ok);
    CHECK_EQ(p.textures.size(), std::size_t{2});
    CHECK(width != 3 && store.texture_at(colours)->width() == 3 && store.texture_at(numbers)->height() == 5);
    CHECK(store.texture_at(colours)->space() == texel_space::srgb && store.texture_at(numbers)->space() == texel_space::linear);

    // What cannot be read changes nothing.
    (void)dir.write("thing.obj", "v 1 2\nthis is no mesh\n");
    (void)dir.write("picture.png", "nor this a picture");
    CHECK(!store.reload("thing.obj").ok);
    CHECK(!store.reload("picture.png").ok);
    CHECK(store.mesh_at(mesh)->triangle_count() > 10 * cube);
    CHECK_EQ(store.texture_at(colours)->width(), 3);

    // And nobody has it any more: that is no failure.
    (void)store.unload_mesh(mesh);
    (void)store.unload_mesh(bare);
    CHECK(store.reload("thing.obj").ok);
}

TEST(assets, a_model_read_again_takes_its_instances_along)
{
    const scratch_directory dir("models");
    asset_store store{search_path{}};
    store.paths().add_root(dir.path.string());
    replace("assets/shapes.glb", dir.path / "thing.glb");
    // Something that shifts the numbers, or the handles of the store that `reload` reads into would
    // be right here too, by accident.
    (void)store.insert_texture("first come", texture(1, 1));
    ecs::registry world;
    const model_load before = store.load_model("thing.glb");
    CHECK(before.meshes.size() > 1);
    const ecs::entity one = spawn_model(world, store, before, {.position = {1.0f, 2.0f, 3.0f}});
    (void)spawn_model(world, store, before);
    const std::size_t entities = world.size();

    // The lantern has one mesh, and pictures; the shapes had several, and none.
    replace("assets/lantern.glb", dir.path / "thing.glb");
    const asset_reload r = store.reload("thing.glb");
    CHECK(r.ok && r.model);
    CHECK(!r.textures.empty());
    CHECK_EQ(refresh_model(world, store, "thing.glb"), 2);
    CHECK_EQ(refresh_model(world, store, "other.glb"), 0);
    const model_load after = store.load_model("thing.glb");
    CHECK(after.cached);
    CHECK(after.meshes[0] == before.meshes[0]);             // the same handle
    CHECK(store.mesh_at(before.meshes.back()) == nullptr);   // and what is too many is gone
    CHECK_EQ(world.size(), entities - 2 * (before.meshes.size() - after.meshes.size()));
    CHECK_EQ(world.get<transform>(one)->position.y, 2.0f);
    std::size_t parts = 0;
    world.view<renderable, generated>().each([&](const renderable& p, const generated&) {
        ++parts;
        CHECK(store.mesh_at(p.mesh) != nullptr);
        CHECK_EQ(p.mat.albedo_map, store.find_texture("thing.glb:image3"));      // of this store, not of the one it was read into
        CHECK_EQ(p.mat.normal_map, store.find_texture("thing.glb:image1", texel_space::linear));
    });
    CHECK_EQ(parts, 2 * after.meshes.size());

    // And back.
    replace("assets/shapes.glb", dir.path / "thing.glb");
    CHECK(store.reload("thing.glb").ok);
    (void)refresh_model(world, store, "thing.glb");
    CHECK_EQ(world.size(), entities);
}
