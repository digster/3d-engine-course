// scratch/verify_review.cpp — the defects the December 2026 review found, one
// section each, written to FAIL on the engine as it stood and to pass now.
//
// Build and run, from the repository root, after `cmake --build build`:
//
//   sh scratch/build_verify_review.sh
//
// The review ran the course on Linux for the first time — GCC and Clang, Vulkan
// with validation, the sanitizers, a fuzzer — so every defect here is one that a
// Mac could not show. None of these sections needs a GPU or a display. (The two
// that do, the shaders DXC refused and the GPU programs that hung on exit, are
// checked by CI: it compiles every shader with DXC and runs the programs.)
//
// Lesson 9.2 turns harnesses like this one into a test suite; until then CI runs
// this file as it is.

#include <engine/audio/mixer.hpp>
#include <engine/audio/sound.hpp>
#include <engine/audio/spatial.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/obj.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok) { ++g_failures; }
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
}

void section(const char* title) { std::printf("\n=== %s ===\n", title); }

/// Somewhere to write fixtures: a directory beside the executable, so nothing lands
/// in the source tree.
std::string g_tmp;

void write_file(const std::string& path, const std::string& text)
{
    if (!SDL_SaveFile(path.c_str(), text.data(), text.size()))
    {
        std::printf("  could not write %s: %s\n", path.c_str(), SDL_GetError());
        ++g_failures;
    }
}

// ===========================================================================
//  §A — a device is asked for only the formats the build wrote
// ===========================================================================
//
// `gpu_device::create` used to offer SPIRV | DXIL | MSL whatever had been built.
// On Windows SDL tries D3D12 before Vulkan and D3D12 needs DXIL, which only a
// shadercross with DXC writes — so with Lesson 4.3's glslc fallback it returned a
// device none of the shaders could run on.

void section_a()
{
    section("A. the shader formats we offer are the ones on disk");

    const SDL_GPUShaderFormat spirv = SDL_GPU_SHADERFORMAT_SPIRV;
    const SDL_GPUShaderFormat dxil = SDL_GPU_SHADERFORMAT_DXIL;
    const SDL_GPUShaderFormat msl = SDL_GPU_SHADERFORMAT_MSL;

    const auto dir_with = [](const char* name, std::initializer_list<const char*> files) {
        const std::string dir = g_tmp + "/" + name;
        SDL_CreateDirectory(dir.c_str());
        for (const char* f : files) { write_file(dir + "/" + f, "x"); }
        return dir;
    };

    const std::string all = dir_with("dxc", {"a.vert.spv", "a.vert.dxil", "a.vert.msl", "a.vert.json"});
    const std::string two = dir_with("glslc", {"a.vert.spv", "a.vert.msl", "a.vert.json"});
    const std::string none = dir_with("empty", {"a.vert.json"});

    check(engine::shader_formats_in(all.c_str()) == (spirv | dxil | msl),
          "a DXC build offers all three");
    check(engine::shader_formats_in(two.c_str()) == (spirv | msl),
          "a glslc build does NOT offer DXIL, so SDL cannot choose D3D12 for it");
    check(engine::shader_formats_in(none.c_str()) == SDL_GPU_SHADERFORMAT_INVALID,
          "reflection JSON alone is not a format");
    check(engine::shader_formats_in((g_tmp + "/missing").c_str()) == SDL_GPU_SHADERFORMAT_INVALID,
          "a directory that is not there offers nothing, and does not fail");
}

// ===========================================================================
//  §B — a spatial voice is never heard at the wrong gain, not even once
// ===========================================================================
//
// `mixer::play_spatial` used to insert the voice at gain 1 and write the spatial
// gain under a SECOND lock. A buffer mixed between the two came out centred and
// at full volume, however far away the emitter was. Both accesses were locked, so
// this is a race condition with no data race: ThreadSanitizer has nothing to say.
//
// The audio thread is a spinning `mix_into`, so that the gap between the locks is
// nearly always hit. In a game the callback runs a hundred times a second and the
// same bug is one click in a very long while, which is why it survived.

void section_b()
{
    section("B. play_spatial never lets a buffer out at the wrong gain");

    using namespace engine::audio;

    mixer mx;
    mixer_config cfg;
    cfg.freq = 48000;
    cfg.buffer_frames = 64;
    cfg.max_voices = 8;
    if (!mx.open_offline(cfg)) { check(false, "open_offline"); return; }

    // DC at 1.0, so the peak of a buffer IS the gain it was mixed at.
    sound s;
    s.freq = 48000;
    s.channels = 1;
    s.samples.assign(4096, 1.0f);

    const listener l;
    emitter e;
    e.position = {3.0f, 0.0f, -20.0f};   // twenty metres off, a little to the right
    const engine::audio::stereo_gain right_gain = spatialise(l, e).gain;
    const float loudest_allowed = std::max(right_gain.left, right_gain.right) + 1e-5f;

    std::atomic<bool> run{true};
    std::atomic<int> loud{0};
    std::atomic<int> heard{0};
    std::thread audio([&] {
        std::vector<float> out(128);
        while (run.load())
        {
            mx.mix_into(out.data(), 64);
            float peak = 0.0f;
            for (float v : out) { peak = std::max(peak, std::abs(v)); }
            if (peak > 0.0f) { ++heard; }
            if (peak > loudest_allowed) { ++loud; }
        }
    });

    for (int i = 0; i < 4000; ++i)
    {
        const voice_id id = mx.play_spatial(s, l, e);
        std::this_thread::sleep_for(std::chrono::microseconds(20));
        mx.stop(id);
        mx.update();
    }
    run = false;
    audio.join();

    std::printf("  the right gain is %.4f; %d buffers held sound, %d were louder than that\n",
                static_cast<double>(std::max(right_gain.left, right_gain.right)),
                heard.load(), loud.load());
    check(heard.load() > 0, "the mixer thread heard the voices (or this test proves nothing)");
    check(loud.load() == 0, "and never one of them louder than its distance allows");
}

// ===========================================================================
//  §C — the glTF loader: a bare file name, and an extension it does not have
// ===========================================================================

/// One triangle as a .gltf whose buffer is an external `tri.bin`, with whatever
/// JSON the test wants spliced in: `top` at the root, `accessor` in place of the
/// position accessor.
std::string tri_gltf(const char* top = "", const char* accessor = nullptr)
{
    const char* positions = accessor != nullptr ? accessor
        : R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})";
    std::string s = R"({"asset":{"version":"2.0"},)";
    s += top;
    s += R"("scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
         R"("meshes":[{"primitives":[{"attributes":{"POSITION":1},"indices":0}]}],)"
         R"("buffers":[{"uri":"tri.bin","byteLength":68}],)"
         R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":6},)"
         R"({"buffer":0,"byteOffset":8,"byteLength":36},{"buffer":0,"byteOffset":44,"byteLength":24,"byteStride":8}],)"
         R"("accessors":[{"bufferView":0,"componentType":5123,"count":3,"type":"SCALAR"},)";
    s += positions;
    s += "]}";
    return s;
}

/// The buffer behind `tri_gltf`: three uint16 indices, three float positions, and
/// the same three positions again as int16 (KHR_mesh_quantization's layout, padded
/// to a stride of eight).
std::string tri_bin()
{
    std::string b(68, '\0');
    const std::uint16_t idx[3] = {0, 1, 2};
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const std::int16_t q[12] = {0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0};
    std::memcpy(b.data(), idx, sizeof idx);
    std::memcpy(b.data() + 8, pos, sizeof pos);
    std::memcpy(b.data() + 44, q, sizeof q);
    return b;
}

bool is_the_triangle(const engine::gltf_scene_data& s)
{
    if (s.primitives.size() != 1) { return false; }
    const auto& v = s.primitives[0].geometry.vertices;
    return v.size() == 3 && v[1].x == 1.0f && v[2].y == 1.0f;
}

void section_c()
{
    section("C. glTF: a bare file name, and a required extension");

    using engine::gltf_status;

    const std::string dir = g_tmp + "/gltf";
    SDL_CreateDirectory(dir.c_str());
    write_file(dir + "/tri.bin", tri_bin());
    write_file(dir + "/tri.gltf", tri_gltf());

    // The working directory is process state, so put it back afterwards.
    const std::filesystem::path before = std::filesystem::current_path();
    std::filesystem::current_path(dir);
    engine::gltf_scene_data s;
    check(engine::load_gltf("./tri.gltf", s).ok() && is_the_triangle(s),
          "\"./tri.gltf\" finds tri.bin beside it");
    check(engine::load_gltf("tri.gltf", s).ok() && is_the_triangle(s),
          "and so does \"tri.gltf\", with no directory in the name at all");
    std::filesystem::current_path(before);

    // Bytes with no file behind them have nowhere to look, and must say so.
    const std::string text = tri_gltf();
    const auto r = engine::parse_gltf(std::as_bytes(std::span<const char>(text.data(), text.size())),
                                      nullptr, s);
    check(r.status == gltf_status::missing_buffer,
          "bytes parsed with a null base dir still refuse an external buffer");

    // Draco's geometry lives in the extension; the accessors have no buffer view,
    // which core glTF reads as zeros. Loading it anyway is a mesh of nothing.
    write_file(dir + "/draco.gltf",
               tri_gltf(R"("extensionsUsed":["KHR_draco_mesh_compression"],"extensionsRequired":["KHR_draco_mesh_compression"],)",
                        R"({"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})"));
    const auto draco = engine::load_gltf((dir + "/draco.gltf").c_str(), s);
    check(!draco.ok() && s.primitives.empty(),
          "a file that REQUIRES an extension we lack is refused, not loaded as zeros");

    // Used but not required means "looks better with it": load without it.
    write_file(dir + "/used.gltf",
               tri_gltf(R"("extensionsUsed":["KHR_materials_clearcoat"],)"));
    check(engine::load_gltf((dir + "/used.gltf").c_str(), s).ok(),
          "one that merely USES an extension still loads");

    // Quantized positions are core accessors with a smaller component type, which
    // the accessor reader has always understood.
    write_file(dir + "/quantized.gltf",
               tri_gltf(R"("extensionsUsed":["KHR_mesh_quantization"],"extensionsRequired":["KHR_mesh_quantization"],)",
                        R"({"bufferView":2,"componentType":5122,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})"));
    check(engine::load_gltf((dir + "/quantized.gltf").c_str(), s).ok() && is_the_triangle(s),
          "KHR_mesh_quantization is required, supported, and reads the same triangle");

    // A count is a number out of a file, and every array is sized by one. These two
    // ended the program: `std::bad_alloc`, from a few hundred bytes of JSON. The
    // first has no buffer view for cgltf to check it against; the second has one,
    // and 12 * (2^62 + 2) wraps round to 24, which fits.
    write_file(dir + "/zeros.gltf",
               tri_gltf("", R"({"componentType":5126,"count":2000000000000,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})"));
    check(engine::load_gltf((dir + "/zeros.gltf").c_str(), s).status == gltf_status::invalid_content,
          "two trillion implied zeros are refused");
    write_file(dir + "/wraps.gltf",
               tri_gltf("", R"({"bufferView":1,"componentType":5126,"count":4611686018427387906,"type":"VEC3","min":[0,0,0],"max":[1,1,0]})"));
    check(engine::load_gltf((dir + "/wraps.gltf").c_str(), s).status == gltf_status::invalid_content,
          "a count whose byte size wraps to something small is refused");
}

// ===========================================================================
//  §D — OBJ: every triangle comes back, and a byte-order mark is not a vertex
// ===========================================================================

void section_d()
{
    section("D. OBJ: save_obj keeps every triangle; a BOM is not data");

    using engine::vec3;

    // `save_obj` writes each distinct position once, and used to decide "distinct"
    // with 96 bits folded into 64: (a << 32 | b) ^ c * (2^40 + 0x1B3). One step in
    // c moves a by 2^8 steps and b by 0x1B3, so vertices a whisker apart collide —
    // and a pair that collides is written as ONE vertex, which flattens every
    // triangle that uses both. Found by solving for a pair, not by luck.
    const auto folded = [](vec3 v) {
        std::uint32_t a = 0, b = 0, c = 0;
        std::memcpy(&a, &v.x, 4);
        std::memcpy(&b, &v.y, 4);
        std::memcpy(&c, &v.z, 4);
        return ((static_cast<std::uint64_t>(a) << 32) | b)
             ^ (static_cast<std::uint64_t>(c) * 1099511628211ull);
    };

    // Take z one step along and ask what x and y must be for the fold to agree.
    const vec3 p{1.0f, 2.0f, 3.0f};
    vec3 q{0.0f, 0.0f, std::nextafter(p.z, 4.0f)};
    const std::uint64_t need = folded(p) ^ folded(q);
    const std::uint32_t qx = static_cast<std::uint32_t>(need >> 32);
    const std::uint32_t qy = static_cast<std::uint32_t>(need);
    std::memcpy(&q.x, &qx, 4);
    std::memcpy(&q.y, &qy, 4);
    std::printf("  (%.9g, %.9g, %.9g) and (%.9g, %.9g, %.9g) fold to one key\n",
                static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z),
                static_cast<double>(q.x), static_cast<double>(q.y), static_cast<double>(q.z));

    engine::mesh_data m;
    m.vertices = {p, q, {0.0f, 0.0f, 5.0f}};
    m.indices = {0, 1, 2};
    const std::string path = g_tmp + "/near.obj";
    engine::mesh_data back;
    check(folded(p) == folded(q) && engine::save_obj(path.c_str(), m.view())
              && engine::load_obj(path.c_str(), back).ok()
              && back.vertices.size() == 3 && back.triangle_count() == 1,
          "two vertices whose old keys collided are still two vertices");

    const std::string plain = "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 9 9 9\nf 1 2 3\n";
    engine::mesh_data with_bom;
    engine::mesh_data without;
    check(engine::parse_obj(plain, without).ok()
              && engine::parse_obj("\xEF\xBB\xBF" + plain, with_bom).ok()
              && with_bom.vertices.size() == 3
              && with_bom.vertices[0].x == without.vertices[0].x
              && with_bom.vertices[2].x == without.vertices[2].x,
          "a UTF-8 byte-order mark does not cost the file its first vertex");
}

}   // namespace

int main()
{
    // The sections provoke errors on purpose; their log lines would bury the report.
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);

    const std::string base = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "verify_review_tmp";
    g_tmp = base;
    SDL_CreateDirectory(g_tmp.c_str());

    section_a();
    section_b();
    section_c();
    section_d();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
