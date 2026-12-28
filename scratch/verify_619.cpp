// scratch/verify_619.cpp — every number Lesson 6.19 prints, measured rather than
// asserted.
//
// Build and run from the repository root:  sh scratch/build_verify_619.sh
//
//   A  a picture inside a file                 §3
//   B  what the bytes mean                     §4
//   C  a surface that varies                   §5
//   D  what cannot see the sky                 §6
//   E  what gives off light                    §7
//   F  factors                                 §8
//   G  more vertices than an index can name    §9
//   H  the sampler                             §10
//   I  the same surface on the GPU             §11
//
// Every section carries a CONTROL: the version it argues against, run on the same input.
//
// THE MODEL IS NOT OURS. assets/lantern.glb was unwrapped and baked by Blender and
// packed by its exporter (scratch/make_lantern.py); nothing in this file was told how.
// Section G also takes a file of your own: `--big model.glb`, any mesh over 65,536
// vertices, and checks that no triangle of it was lost.

#include <engine/asset/asset_store.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_mesh.hpp>
#include <engine/gfx/gpu_scene.hpp>
#include <engine/gfx/gpu_shader.hpp>
#include <engine/gfx/gpu_texture.hpp>
#include <engine/gfx/gpu_uniform.hpp>
#include <engine/gfx/hdr.hpp>
#include <engine/gfx/image.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/material.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/gfx/texture.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/vec3.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <vector>

using engine::linear_rgb;
using engine::texel_space;
using engine::texture;
using engine::vec2;
using engine::vec3;
using engine::vec4;

namespace
{

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    ++g_checks;
    if (!ok) { ++g_failures; }
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
}

void rule(const char* title)
{
    std::printf("\n%s\n", title);
    for (int i = 0; i < 78; ++i) { std::putchar('-'); }
    std::putchar('\n');
}

class rng
{
public:
    explicit rng(std::uint32_t seed) : state_(seed | 1u) {}
    std::uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }

private:
    std::uint32_t state_;
};

std::string base64(const std::vector<std::byte>& in)
{
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (std::size_t i = 0; i < in.size(); i += 3)
    {
        const std::size_t n = std::min<std::size_t>(3, in.size() - i);
        std::uint32_t v = 0;
        for (std::size_t j = 0; j < 3; ++j) { v = (v << 8) | (j < n ? std::to_integer<std::uint32_t>(in[i + j]) : 0u); }
        for (std::size_t j = 0; j < 4; ++j) { out += j <= n ? k[(v >> (18 - 6 * j)) & 63u] : '='; }
    }
    return out;
}

engine::gltf_report parse(const std::string& json, engine::gltf_scene_data& out)
{
    return engine::parse_gltf({reinterpret_cast<const std::byte*>(json.data()), json.size()}, nullptr, out);
}

// ---------------------------------------------------------------------------
// A small glTF writer, for the cases whose answer is known by hand
// ---------------------------------------------------------------------------

struct writer
{
    std::vector<std::byte> bin;
    std::string views;
    std::string accessors;
    int count = 0;

    template <class T>
    int add(const std::vector<T>& v, const char* type, int component, std::size_t per)
    {
        while (bin.size() % 4 != 0) { bin.push_back(std::byte{0}); }
        const std::size_t at = bin.size();
        const auto* p = reinterpret_cast<const std::byte*>(v.data());
        bin.insert(bin.end(), p, p + v.size() * sizeof(T));
        if (count > 0) { views += ","; accessors += ","; }
        views += "{\"buffer\":0,\"byteOffset\":" + std::to_string(at) + ",\"byteLength\":" + std::to_string(v.size() * sizeof(T)) + "}";
        accessors += "{\"bufferView\":" + std::to_string(count) + ",\"componentType\":" + std::to_string(component) + ",\"count\":" +
                     std::to_string(v.size() / per) + ",\"type\":\"" + type + "\"";
        if (std::string(type) == "VEC3" && count == 0) { accessors += ",\"min\":[-1e9,-1e9,-1e9],\"max\":[1e9,1e9,1e9]"; }
        accessors += "}";
        return count++;
    }
    [[nodiscard]] std::string document(const std::string& rest) const
    {
        return "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) +
               ",\"uri\":\"data:application/octet-stream;base64," + base64(bin) + "\"}],\"bufferViews\":[" + views +
               "],\"accessors\":[" + accessors + "]," + rest + "}";
    }
};

/// An n × n grid of vertices, as a file. `normals` writes them or leaves them out;
/// `skinned` gives every vertex four influences that name it.
std::string grid_file(int n, bool normals, bool skinned = false)
{
    writer w;
    std::vector<float> pos;
    std::vector<float> nrm;
    std::vector<float> uv;
    std::vector<std::uint16_t> joints;
    std::vector<float> weights;
    for (int y = 0; y < n; ++y)
    {
        for (int x = 0; x < n; ++x)
        {
            pos.insert(pos.end(), {float(x), float((x * 7 + y * 13) % 5) * 0.1f, float(y)});
            nrm.insert(nrm.end(), {0.0f, 1.0f, 0.0f});
            uv.insert(uv.end(), {float(x) / float(n), float(y) / float(n)});
            const int id = y * n + x;
            for (int k = 0; k < 4; ++k) { joints.push_back(std::uint16_t(k == 0 ? id % 65521 : 0)); }
            weights.insert(weights.end(), {float(id % 97) / 97.0f, 1.0f - float(id % 97) / 97.0f, 0.0f, 0.0f});
        }
    }
    std::vector<std::uint32_t> idx;
    for (int y = 0; y + 1 < n; ++y)
    {
        for (int x = 0; x + 1 < n; ++x)
        {
            const std::uint32_t a = std::uint32_t(y * n + x);
            const std::uint32_t un = std::uint32_t(n);
            idx.insert(idx.end(), {a, a + un, a + un + 1u, a, a + un + 1u, a + 1u});
        }
    }
    std::string attrs = "\"POSITION\":" + std::to_string(w.add(pos, "VEC3", 5126, 3));
    if (normals) { attrs += ",\"NORMAL\":" + std::to_string(w.add(nrm, "VEC3", 5126, 3)); }
    attrs += ",\"TEXCOORD_0\":" + std::to_string(w.add(uv, "VEC2", 5126, 2));
    if (skinned)
    {
        attrs += ",\"JOINTS_0\":" + std::to_string(w.add(joints, "VEC4", 5123, 4));
        attrs += ",\"WEIGHTS_0\":" + std::to_string(w.add(weights, "VEC4", 5126, 4));
    }
    const int ii = w.add(idx, "SCALAR", 5125, 1);
    return w.document("\"meshes\":[{\"primitives\":[{\"attributes\":{" + attrs + "},\"indices\":" + std::to_string(ii) +
                      "}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0");
}

// ---------------------------------------------------------------------------
// A — a picture inside a file
// ---------------------------------------------------------------------------

void section_a()
{
    rule("§3  A PICTURE INSIDE A FILE");
    engine::gltf_scene_data lantern;
    const engine::gltf_report r = engine::load_gltf("assets/lantern.glb", lantern);
    check(r.ok(), "A1: the lantern parses");
    if (!r.ok()) { return; }

    int by_uri = 0;
    std::size_t encoded = 0;
    std::printf("  assets/lantern.glb: %d image(s), written by \"%s\"\n", r.file_images, r.generator.c_str());
    for (const engine::gltf_image_desc& i : lantern.images)
    {
        by_uri += i.uri.empty() ? 0 : 1;
        encoded += i.bytes.size();
        engine::image_data px;
        const engine::image_report d = engine::load_image(i.bytes, i.name.c_str(), px);
        std::printf("    %-16s %-10s %7zu bytes inside the file -> %d x %d\n", i.name.c_str(), i.mime.c_str(), i.bytes.size(),
                    d.width, d.height);
        check(d.ok() && px.valid(), "A1: ...and an image in it decodes from memory");
    }
    std::printf("  found by its path, which is all that was read before this lesson: %d of %d\n", by_uri, r.file_images);
    check(by_uri == 0 && r.embedded_images == r.file_images, "A1: every picture was inside; not one has a path");

    // One picture, three ways of carrying it, the same pixels.
    const std::vector<std::byte>& png = lantern.images.front().bytes;
    engine::image_data direct;
    (void)engine::load_image(png, "direct", direct);
    std::ofstream("scratch/_619 texture.png", std::ios::binary).write(reinterpret_cast<const char*>(png.data()), std::streamsize(png.size()));
    const std::string doc = "{\"asset\":{\"version\":\"2.0\"},\"images\":[{\"uri\":\"data:image/png;base64," + base64(png) +
                            "\"},{\"uri\":\"_619%20texture.png\"}]}";
    engine::gltf_scene_data three;
    (void)parse(doc, three);
    engine::image_data by_data;
    const bool data_ok = three.images.size() == 2 && engine::load_image(three.images[0].bytes, "data uri", by_data).ok();
    engine::image_data by_file;
    const bool file_ok = three.images.size() == 2 && engine::load_image(("scratch/" + three.images[1].uri).c_str(), by_file).ok();
    std::printf("  the same picture as a bufferView, as a data: URI and as \"%s\": %s\n",
                three.images.size() == 2 ? three.images[1].uri.c_str() : "?",
                data_ok && file_ok && by_data.pixels == direct.pixels && by_file.pixels == direct.pixels ? "equal, byte for byte" : "DIFFERENT");
    check(data_ok && by_data.pixels == direct.pixels, "A2: a data: URI is the same picture");
    check(file_ok && by_file.pixels == direct.pixels, "A2: and so is a path with %20 in it");
    std::remove("scratch/_619 texture.png");

    // The store: one decode each, and one image read two ways.
    engine::asset_store store{engine::search_path{}};   // no roots but the one we add
    store.paths().add_root("assets");
    const engine::model_load m = store.load_model("lantern.glb");
    const engine::material* mat = m.ok() ? store.material_at(m.mesh_material[0]) : nullptr;
    std::printf("  in the asset store: %zu images decoded, %zu textures made for 5 slots; occlusion and metallic-roughness %s\n",
                store.images().size(), store.textures().size(),
                mat != nullptr && mat->occlusion_map == mat->metallic_roughness_map ? "are one texture" : "are two");
    check(m.ok() && store.images().size() == 4 && store.textures().size() == 4, "A3: four pictures, four textures, five slots");
    check(mat != nullptr && mat->occlusion_map == mat->metallic_roughness_map, "A3: a shared picture is shared");
    check(m.textures_missing == 0, "A3: nothing is missing");
    (void)encoded;
}

// ---------------------------------------------------------------------------
// B — what the bytes mean
// ---------------------------------------------------------------------------

void section_b()
{
    rule("§4  WHAT THE BYTES MEAN");
    engine::gltf_scene_data lantern;
    if (!engine::load_gltf("assets/lantern.glb", lantern).ok()) { check(false, "B: the lantern loads"); return; }
    const engine::gltf_material_desc& m = lantern.materials[0];
    engine::image_data px;
    (void)engine::load_image(lantern.images[std::size_t(m.metallic_roughness.image)].bytes, "orm", px);
    const texture data = engine::to_texture(px, texel_space::linear);
    const texture wrong = engine::to_texture(px, texel_space::srgb);
    engine::sampler nearest;
    nearest.texel_filter = engine::filter::nearest;
    double mean[2][3] = {};
    double worst = 0.0;
    const int n = data.width() * data.height();
    for (int y = 0; y < data.height(); ++y)
    {
        for (int x = 0; x < data.width(); ++x)
        {
            const float u = (float(x) + 0.5f) / float(data.width());
            const float v = (float(y) + 0.5f) / float(data.height());
            const linear_rgb a = engine::sample(data, nearest, u, v);
            const linear_rgb b = engine::sample(wrong, nearest, u, v);
            mean[0][0] += a.r; mean[0][1] += a.g; mean[0][2] += a.b;
            mean[1][0] += b.r; mean[1][1] += b.g; mean[1][2] += b.b;
            worst = std::max(worst, double(a.g - b.g));
        }
    }
    std::printf("  the lantern's packed map, averaged over all %d texels\n", n);
    std::printf("                                  R occlusion   G roughness   B metallic\n");
    std::printf("    read as data                    %.4f        %.4f        %.4f\n", mean[0][0] / n, mean[0][1] / n, mean[0][2] / n);
    std::printf("    read through the sRGB curve     %.4f        %.4f        %.4f\n", mean[1][0] / n, mean[1][1] / n, mean[1][2] / n);
    const float half = engine::srgb_to_linear(0.5f);
    std::printf("  a stored 0.5 comes back as %.4f; the most any roughness here is off by is %.3f\n", double(half), worst);
    check(std::fabs(half - 0.2140f) < 1e-4f, "B1: half, through the curve, is 0.2140");
    check(mean[1][1] < 0.75 * mean[0][1], "B1: read as a colour, the whole lantern is polished");

    // What that does to a highlight: the peak of the GGX lobe goes as 1/alpha², alpha = r².
    const float a_right = engine::alpha_from_roughness(0.5f);
    const float a_wrong = engine::alpha_from_roughness(half);
    const double peak = double(engine::ndf(engine::ndf_model::ggx, 1.0f, a_wrong)) / double(engine::ndf(engine::ndf_model::ggx, 1.0f, a_right));
    std::printf("  a highlight at roughness 0.5 read as %.4f: %.0f times as bright at its centre\n", double(half), peak);
    check(peak > 25.0, "B2: and its highlights are needles");
}

// ---------------------------------------------------------------------------
// A square of surface, drawn by the software rasterizer into floats
// ---------------------------------------------------------------------------

constexpr int k_side = 64;
const vec3 k_eye{0.4f, 0.3f, 3.0f};

engine::lighting sun_and_sky()
{
    engine::lighting l;
    l.key.direction = engine::normalised(vec3{-0.5f, -0.6f, -1.0f});
    l.key.colour = {1.0f, 0.95f, 0.85f};
    l.ambient = {0.20f, 0.24f, 0.30f};
    return l;
}

/// Pixel (x, y) is the point of a 2 m square facing +z whose uv is that pixel's CENTRE,
/// so that a 64-texel map with nearest filtering is read one texel to a pixel.
engine::vertex corner(int x, int y)
{
    engine::vertex v;
    v.x = x;
    v.y = y;
    v.z = 0.5f;
    v.u = (float(x) + 0.5f) / float(k_side);
    v.v = (float(y) + 0.5f) / float(k_side);
    v.world = {v.u * 2.0f - 1.0f, 1.0f - v.v * 2.0f, 0.0f};
    v.normal = {0.0f, 0.0f, 1.0f};
    v.tangent = {1.0f, 0.0f, 0.0f, 1.0f};
    return v;
}

std::vector<linear_rgb> draw(engine::fill_style s, const engine::lighting& lights)
{
    engine::framebuffer fb(k_side, k_side);
    engine::hdr_buffer hdr(k_side, k_side);
    s.shade = engine::shading::lit;
    s.lights = &lights;
    s.eye = k_eye;
    s.hdr = &hdr;
    const engine::vertex a = corner(0, 0), b = corner(k_side, 0), c = corner(k_side, k_side), d = corner(0, k_side);
    engine::fill_triangle(fb, nullptr, a, d, c, s);
    engine::fill_triangle(fb, nullptr, a, c, b, s);
    return {hdr.pixels().begin(), hdr.pixels().end()};
}

engine::texture_binding bind(const texture& t)
{
    engine::texture_binding b;
    b.image = &t;
    b.samp.texel_filter = engine::filter::nearest;
    return b;
}

double apart(linear_rgb a, linear_rgb b)
{
    return std::max({std::fabs(double(a.r) - b.r), std::fabs(double(a.g) - b.g), std::fabs(double(a.b) - b.b)});
}

/// The worst pixel, as a fraction of that pixel's own brightness.
double most_apart(const std::vector<linear_rgb>& a, const std::vector<linear_rgb>& b)
{
    double w = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) { w = std::max(w, apart(a[i], b[i]) / std::max({b[i].r, b[i].g, b[i].b, 1e-6f})); }
    return w;
}

Uint32 texel(float r, float g, float b)
{
    const auto q = [](float v) { return Uint8(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return engine::pack_argb(q(r), q(g), q(b));
}

// ---------------------------------------------------------------------------
// C — a surface that varies
// ---------------------------------------------------------------------------

void section_c()
{
    rule("§5  A SURFACE THAT VARIES");
    const engine::lighting lights = sun_and_sky();
    const texture paint(1, 1, engine::pack_argb(150, 96, 60));

    // Left half polished paint, right half rough bare metal — in one draw, and as two.
    texture mr(k_side, k_side, 0xFFFFFFFFu, texel_space::linear);
    for (int y = 0; y < k_side; ++y)
    {
        for (int x = 0; x < k_side; ++x) { mr.set_texel(x, y, x < k_side / 2 ? texel(1.0f, 0.2f, 0.0f) : texel(1.0f, 0.8f, 1.0f)); }
    }
    engine::fill_style s;
    s.albedo = bind(paint);
    s.surface = {.roughness = 1.0f, .metallic = 1.0f};
    const std::vector<linear_rgb> flat = draw(s, lights);
    s.metallic_roughness = bind(mr);
    const std::vector<linear_rgb> mapped = draw(s, lights);
    s.metallic_roughness = {};
    s.surface = {.roughness = 0.2f, .metallic = 0.0f};
    const std::vector<linear_rgb> left = draw(s, lights);
    s.surface = {.roughness = 0.8f, .metallic = 1.0f};
    const std::vector<linear_rgb> right = draw(s, lights);
    double worst = 0.0;
    for (std::size_t i = 0; i < mapped.size(); ++i)
    {
        worst = std::max(worst, apart(mapped[i], int(i) % k_side < k_side / 2 ? left[i] : right[i]));
    }
    std::printf("  one draw with a map against two draws without: worst channel %.2e apart\n", worst);
    check(worst < 1e-6, "C1: a mapped surface is the unmapped one, decided per pixel");

    // What an importer that ignores the map shows: the factors, which default to one.
    const std::size_t mid = std::size_t(k_side / 2 * k_side + k_side / 4);
    std::printf("  the painted half: (%.3f %.3f %.3f) with its map; (%.3f %.3f %.3f) from the factors alone, which are\n"
                "    1 and 1 in a file that has a map: rough bare metal, everywhere\n",
                double(mapped[mid].r), double(mapped[mid].g), double(mapped[mid].b), double(flat[mid].r), double(flat[mid].g),
                double(flat[mid].b));
    check(mapped[mid].r > 1.5f * flat[mid].r, "C2: ignored, the map leaves the wrong material and not a plain one");

    // Untouched when unbound.
    engine::fill_style plain;
    plain.albedo = bind(paint);
    plain.surface = {.roughness = 0.4f, .metallic = 0.3f};
    const std::vector<linear_rgb> before = draw(plain, lights);
    const texture white(1, 1, 0xFFFFFFFFu, texel_space::linear);
    plain.metallic_roughness = bind(white);
    plain.occlusion = bind(white);
    plain.emissive_map = bind(white);
    const std::vector<linear_rgb> after = draw(plain, lights);
    check(std::memcmp(before.data(), after.data(), before.size() * sizeof(linear_rgb)) == 0,
          "C3: white maps change no bit of the picture");

    // The bill.
    const auto time = [&](const engine::fill_style& st) {
        double best = 1e300;
        for (int i = 0; i < 40; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            (void)draw(st, lights);
            best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count());
        }
        return best / double(k_side * k_side);
    };
    engine::fill_style none;
    none.albedo = bind(paint);
    const double ns0 = time(none);
    const double ns3 = time(plain);
    std::printf("  software rasterizer: %.0f ns a pixel without maps, %.0f with all three\n", ns0, ns3);
}

// ---------------------------------------------------------------------------
// D — what cannot see the sky
// ---------------------------------------------------------------------------

void section_d()
{
    rule("§6  WHAT CANNOT SEE THE SKY");
    const engine::lighting lights = sun_and_sky();
    engine::lighting sun_only = lights;
    sun_only.ambient = {0.0f, 0.0f, 0.0f};
    engine::lighting sky_only = lights;
    sky_only.key.irradiance = 0.0f;

    const texture paint(1, 1, engine::pack_argb(150, 96, 60));
    const texture groove(1, 1, texel(0.35f, 1.0f, 1.0f), texel_space::linear);
    engine::fill_style s;
    s.albedo = bind(paint);
    s.surface = {.roughness = 0.6f, .metallic = 0.0f};
    const linear_rgb open_sun = draw(s, lights)[2000];
    const linear_rgb open_sky = draw(s, sky_only)[2000];
    s.occlusion = bind(groove);
    const linear_rgb in_sun = draw(s, lights)[2000];
    const linear_rgb in_sky = draw(s, sky_only)[2000];
    const linear_rgb sun_part = draw(s, sun_only)[2000];
    s.occlusion_strength = 0.0f;
    const linear_rgb ignored = draw(s, lights)[2000];

    const float a = 89.0f / 255.0f;   // what 0.35 is in a byte
    std::printf("  a groove that sees %.3f of the sky, on painted wood; red channel\n", double(a));
    std::printf("                         open      in the groove    if it dimmed everything\n");
    std::printf("    in sun and sky      %.4f      %.4f  (%.0f %%)     %.4f  (%.0f %%)\n", double(open_sun.r), double(in_sun.r),
                100.0 * in_sun.r / open_sun.r, double(open_sun.r * a), 100.0 * a);
    std::printf("    in shade            %.4f      %.4f  (%.0f %%)     %.4f  (%.0f %%)\n", double(open_sky.r), double(in_sky.r),
                100.0 * in_sky.r / open_sky.r, double(open_sky.r * a), 100.0 * a);
    check(std::fabs(in_sky.r - open_sky.r * a) < 1e-6f, "D1: in the shade, the groove gets its share of the sky");
    check(std::fabs((in_sun.r - in_sky.r) - (open_sun.r - open_sky.r)) < 1e-6f, "D1: in the sun, the sun arrives undiminished");
    check(std::fabs(sun_part.r - (open_sun.r - open_sky.r)) < 1e-6f, "D1: ...because the map never touched it");
    check(ignored.r == open_sun.r, "D2: at strength 0 the map is not believed");
    check(in_sun.r > 1.5f * open_sun.r * a, "D3: dimming everything is a different picture");

    // Lit by an environment (6.15), both halves of it are the sky, and both are dimmed.
    const engine::environment env = engine::bake_environment(engine::make_sky_environment(32, engine::sky_settings{}), 16, 4, 32);
    engine::fill_style e;
    e.albedo = bind(paint);
    e.surface = {.roughness = 0.3f, .metallic = 0.5f};
    e.env = &env;
    const linear_rgb open_env = draw(e, sky_only)[2000];
    e.occlusion = bind(groove);
    const linear_rgb in_env = draw(e, sky_only)[2000];
    std::printf("    lit by a sky map    %.4f      %.4f  (%.0f %%)\n", double(open_env.r), double(in_env.r), 100.0 * in_env.r / open_env.r);
    check(std::fabs(in_env.r - open_env.r * a) < 1e-5f, "D4: a sky map is dimmed the same, reflection included");
}

// ---------------------------------------------------------------------------
// E — what gives off light
// ---------------------------------------------------------------------------

void section_e()
{
    rule("§7  WHAT GIVES OFF LIGHT");
    engine::lighting dark = sun_and_sky();
    dark.key.irradiance = 0.0f;
    dark.ambient = {0.0f, 0.0f, 0.0f};
    const texture glass(1, 1, engine::pack_argb(255, 188, 0));
    const texture closed(1, 1, texel(0.0f, 1.0f, 1.0f), texel_space::linear);
    engine::fill_style s;
    s.albedo = bind(glass);
    s.emissive = {6.0f, 6.0f, 6.0f};
    s.emissive_map = bind(glass);
    const linear_rgb lamp = draw(s, dark)[2000];
    s.occlusion = bind(closed);
    const linear_rgb covered = draw(s, dark)[2000];
    std::printf("  no light in the world: the glass shows (%.4f %.4f %.4f), six times its picture's (1 %.4f 0)\n", double(lamp.r),
                double(lamp.g), double(lamp.b), double(engine::srgb_to_linear_u8(188)));
    check(std::fabs(lamp.r - 6.0f) < 1e-5f && std::fabs(lamp.g - 6.0f * engine::srgb_to_linear_u8(188)) < 1e-5f, "E1: emission needs no light");
    check(covered.r == lamp.r && covered.g == lamp.g, "E1: ...and no view of the sky");

    // The default factor is black.
    engine::gltf_scene_data two;
    (void)parse("{\"asset\":{\"version\":\"2.0\"},\"images\":[{\"uri\":\"a.png\"}],\"textures\":[{\"source\":0}],\"materials\":["
                "{\"emissiveTexture\":{\"index\":0}},"
                "{\"emissiveTexture\":{\"index\":0},\"emissiveFactor\":[1,0.5,0],\"extensions\":{\"KHR_materials_emissive_strength\":{\"emissiveStrength\":4}}}],"
                "\"extensionsUsed\":[\"KHR_materials_emissive_strength\"],\"extensionsRequired\":[\"KHR_materials_emissive_strength\"]}", two);
    check(two.materials.size() == 2 && two.materials[0].emissive.present() && two.materials[0].emissive_factor.r == 0.0f,
          "E2: a map with no factor gives off nothing: the factor defaults to black");
    check(two.materials.size() == 2 && two.materials[1].emissive_factor.r == 4.0f && two.materials[1].emissive_factor.g == 2.0f,
          "E2: and the strength extension multiplies it, past one");

    engine::gltf_scene_data lantern;
    if (engine::load_gltf("assets/lantern.glb", lantern).ok())
    {
        const linear_rgb f = lantern.materials[0].emissive_factor;
        std::printf("  the lantern's emissive factor, strength included: (%g %g %g). An 8-bit target clips it at 1.\n", double(f.r), double(f.g), double(f.b));
        check(f.r == 6.0f, "E3: the lantern's strength came through");
    }
}

// ---------------------------------------------------------------------------
// F — factors
// ---------------------------------------------------------------------------

void section_f()
{
    rule("§8  FACTORS");
    engine::lighting white;
    white.key.irradiance = 0.0f;
    white.ambient = {1.0f, 1.0f, 1.0f};
    const texture grey(1, 1, engine::pack_argb(188, 188, 188));
    engine::fill_style s;
    s.albedo = bind(grey);
    const float g = engine::srgb_to_linear_u8(188);
    const linear_rgb alone = draw(s, white)[100];
    s.albedo_factor = {0.8f, 0.1f, 0.05f};
    const linear_rgb both = draw(s, white)[100];
    std::printf("  a grey picture (%.4f) with a red factor (0.8 0.1 0.05): (%.4f %.4f %.4f). Until this lesson: (%.4f %.4f %.4f)\n",
                double(g), double(both.r), double(both.g), double(both.b), double(alone.r), double(alone.g), double(alone.b));
    check(std::fabs(both.r - g * 0.8f) < 1e-6f && std::fabs(both.b - g * 0.05f) < 1e-6f, "F1: the factor multiplies the picture");

    // The normal map's scale: x and y are multiplied and z is not, so the tilt's TANGENT is.
    std::printf("  a normal tilted 20 degrees, drawn at scale:");
    bool right = true;
    for (float scale : {0.0f, 0.5f, 1.0f, 2.0f, 4.0f})
    {
        const float tilt = 20.0f * 0.0174532925f;
        const vec3 n = engine::normalised(vec3{std::sin(tilt) * scale, 0.0f, std::cos(tilt)});
        const float got = std::atan2(n.x, n.z) * 57.29578f;
        const float want = std::atan(scale * std::tan(tilt)) * 57.29578f;
        right = right && std::fabs(got - want) < 1e-3f;
        std::printf("  x%g %.1f", double(scale), double(got));
    }
    std::printf(" degrees\n");
    check(right, "F2: the scale multiplies the tangent of the tilt");

    // ...and the rasterizer does that. Lambert under one light says what tilt it used.
    texture bump(1, 1, 0xFFFFFFFFu, texel_space::linear);
    bump.set_texel(0, 0, texel(std::sin(0.3490658f) * 0.5f + 0.5f, 0.5f, std::cos(0.3490658f) * 0.5f + 0.5f));
    engine::lighting beam;
    beam.key.direction = {0.0f, 0.0f, -1.0f};
    beam.ambient = {0.0f, 0.0f, 0.0f};
    engine::fill_style b;
    b.albedo = bind(grey);
    b.model = engine::specular_model::none;
    b.normal_map = bind(bump);
    const float at1 = draw(b, beam)[100].r;
    b.normal_scale = 2.0f;
    const float at2 = draw(b, beam)[100].r;
    const float ratio = std::cos(std::atan(2.0f * std::tan(0.3490658f))) / std::cos(0.3490658f);
    std::printf("  drawn square-on to the light: scale 2 against scale 1 is %.4f as bright; the cosines say %.4f\n", double(at2 / at1), double(ratio));
    check(std::fabs(at2 / at1 - ratio) < 0.01f, "F3: and the rasterizer applies it");
}

// ---------------------------------------------------------------------------
// G — more vertices than an index can name
// ---------------------------------------------------------------------------

/// Every triangle's three corners, in order, whatever pieces they are in.
std::vector<vec3> corners_of(const engine::gltf_scene_data& s)
{
    std::vector<vec3> out;
    for (const engine::gltf_primitive& p : s.primitives)
    {
        for (const std::uint16_t i : p.geometry.indices) { out.push_back(p.geometry.vertices[i]); }
    }
    return out;
}

void section_g(const char* big)
{
    rule("§9  MORE VERTICES THAN AN INDEX CAN NAME");
    std::printf("      grid    vertices   triangles   pieces   repeated            index bytes: ours   32-bit\n");
    for (int n : {255, 256, 257, 300, 700})
    {
        engine::gltf_scene_data s;
        const engine::gltf_report r = parse(grid_file(n, true), s);
        std::size_t biggest = 0;
        std::size_t indices = 0;
        for (const engine::gltf_primitive& p : s.primitives)
        {
            biggest = std::max(biggest, p.geometry.vertices.size());
            indices += p.geometry.indices.size();
        }
        const int tris = 2 * (n - 1) * (n - 1);
        std::printf("    %3d^2 %11d %11d %8zu %10d (%.2f %%) %17zu %9zu\n", n, n * n, tris, s.primitives.size(), r.repeated_vertices,
                    100.0 * r.repeated_vertices / (n * n), indices * 2, indices * 4);

        // The triangles, corner by corner, are the file's.
        const std::vector<vec3> got = corners_of(s);
        bool same = got.size() == std::size_t(tris) * 3u;
        std::size_t k = 0;
        for (int y = 0; same && y + 1 < n; ++y)
        {
            for (int x = 0; same && x + 1 < n; ++x)
            {
                const std::array<std::array<int, 2>, 6> want{{{x, y}, {x, y + 1}, {x + 1, y + 1}, {x, y}, {x + 1, y + 1}, {x + 1, y}}};
                for (const auto& c : want) { same = same && got[k].x == float(c[0]) && got[k].z == float(c[1]); ++k; }
            }
        }
        check(r.ok() && same && biggest <= 65536 && r.triangles == tris, "G1: every triangle, in the file's order, in pieces that fit");
        check((n <= 256) == (s.primitives.size() == 1) && (n > 256 || r.split_primitives == 0), "G1: and cut only when it has to be");
    }

    // The silent one: under the ceiling, with no normals.
    {
        const int n = 150;
        engine::gltf_scene_data s;
        const engine::gltf_report r = parse(grid_file(n, false), s);
        const int tris = 2 * (n - 1) * (n - 1);

        engine::mesh_data shared;
        engine::gltf_scene_data with;
        (void)parse(grid_file(n, true), with);
        shared.vertices = with.primitives[0].geometry.vertices;
        shared.indices = with.primitives[0].geometry.indices;
        const engine::mesh_data old = engine::with_normals(shared.view(), engine::normal_style::flat);
        int wrong = 0;
        for (std::size_t i = 0; i < old.indices.size(); i += 3)
        {
            bool bad = false;
            for (std::size_t c = 0; c < 3; ++c) { bad = bad || !(old.vertices[old.indices[i + c]] == shared.vertices[shared.indices[i + c]]); }
            wrong += bad ? 1 : 0;
        }
        std::printf("\n  a %d x %d grid with NO normals: %d vertices, well under the ceiling, and %d triangles that each need\n"
                    "    three of their own: %d. Made in one go, %d triangles have the wrong corners. Cut first: %zu pieces, ",
                    n, n, n * n, tris, tris * 3, wrong, s.primitives.size());
        const bool same = corners_of(s) == corners_of(with);
        std::printf("%s\n", same ? "none" : "SOME WRONG");
        check(wrong > 1000, "G2: un-sharing vertices can overflow what sharing did not");
        check(same && r.triangles == tris && r.split_primitives == 1, "G2: so the ceiling is on what comes out");
    }

    // Influences follow their vertices through a cut (7.7b's reader, if it is here).
    {
        engine::gltf_scene_data s;
        (void)parse(grid_file(300, true, true), s);
        long long looked = 0;
        long long wrong = 0;
#if defined(VERIFY_619_SKINS)
        for (const engine::gltf_primitive& p : s.primitives)
        {
            for (std::size_t v = 0; v < p.geometry.vertices.size(); ++v)
            {
                const int id = int(p.geometry.vertices[v].z) * 300 + int(p.geometry.vertices[v].x);
                ++looked;
                wrong += p.joints[v * 4] != std::uint16_t(id % 65521) || p.weights[v * 4] != float(id % 97) / 97.0f ? 1 : 0;
            }
        }
        std::printf("  the 300 x 300 grid, skinned: %lld vertices checked, %lld with somebody else's joints\n", looked, wrong);
        check(looked > 90000 && wrong == 0, "G3: a vertex keeps its joints and weights");
#else
        (void)looked;
        (void)wrong;
#endif
    }

    // What the other answer would have cost everybody.
    {
        std::size_t index_bytes = 0;
        std::size_t vertex_bytes = 0;
        for (const char* f : {"assets/lantern.glb", "assets/shapes.glb"})
        {
            engine::gltf_scene_data s;
            (void)engine::load_gltf(f, s);
            for (const engine::gltf_primitive& p : s.primitives)
            {
                index_bytes += p.geometry.indices.size() * 2;
                vertex_bytes += p.geometry.vertices.size() * 48;
            }
        }
        std::printf("  the glTF models this course ships: %zu bytes of vertices, %zu of 16-bit indices. Widened: +%.0f %%\n", vertex_bytes,
                    index_bytes, 100.0 * double(index_bytes) / double(index_bytes + vertex_bytes));
    }

    if (big != nullptr)
    {
        engine::gltf_scene_data s;
        const engine::gltf_report r = engine::load_gltf(big, s);
        std::printf("\n  %s: largest primitive %d vertices, %d triangles; %d cut, %d pieces, %d repeated (%.2f %%)\n", big,
                    r.max_primitive_vertices, r.triangles, r.split_primitives, r.primitives, r.repeated_vertices,
                    100.0 * r.repeated_vertices / std::max(1, r.max_primitive_vertices));
        check(r.ok() && r.split_primitives > 0, "G4: a real one loads");
    }
}

// ---------------------------------------------------------------------------
// H — the sampler
// ---------------------------------------------------------------------------

void section_h()
{
    rule("§10  THE SAMPLER");
    struct row { int code; const char* name; engine::filter within; engine::filter between; bool mips; };
    using f = engine::filter;
    const row rows[] = {{0, "(unsaid)", f::linear, f::linear, true}, {9728, "NEAREST", f::linear, f::linear, false},
                        {9729, "LINEAR", f::linear, f::linear, false}, {9984, "NEAREST_MIPMAP_NEAREST", f::linear, f::nearest, true},
                        {9985, "LINEAR_MIPMAP_NEAREST", f::linear, f::nearest, true}, {9986, "NEAREST_MIPMAP_LINEAR", f::linear, f::linear, true},
                        {9987, "LINEAR_MIPMAP_LINEAR", f::linear, f::linear, true}};
    std::printf("    minFilter                       between levels   mipmaps\n");
    bool all = true;
    for (const row& r : rows)
    {
        engine::gltf_scene_data s;
        (void)parse("{\"asset\":{\"version\":\"2.0\"},\"images\":[{\"uri\":\"a.png\"}],\"samplers\":[{" +
                    std::string(r.code != 0 ? "\"minFilter\":" + std::to_string(r.code) : "") +
                    "}],\"textures\":[{\"source\":0,\"sampler\":0}],\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}]}", s);
        const engine::gltf_texture_ref& t = s.materials.at(0).base_colour_map;
        std::printf("    %5d %-24s  %-15s  %s\n", r.code, r.name, t.samp.mip_filter == f::nearest ? "nearest" : "linear", t.wants_mips ? "yes" : "no");
        all = all && t.samp.mip_filter == r.between && t.wants_mips == r.mips;
    }
    check(all, "H1: all seven minFilters say what they mean");

    engine::gltf_scene_data s;
    const engine::gltf_report r = parse(
        "{\"asset\":{\"version\":\"2.0\"},\"extensionsUsed\":[\"KHR_texture_transform\"],\"images\":[{\"uri\":\"a.png\"}],\"textures\":[{\"source\":0}],"
        "\"materials\":[{\"occlusionTexture\":{\"index\":0,\"texCoord\":1}},"
        "{\"emissiveTexture\":{\"index\":0,\"extensions\":{\"KHR_texture_transform\":{\"scale\":[2,2]}}}},"
        "{\"emissiveTexture\":{\"index\":0,\"extensions\":{\"KHR_texture_transform\":{}}}}]}", s);
    std::printf("  three slots, one on TEXCOORD_1, one scaled by 2, one transformed by nothing: %d reported\n", r.unsupported_texture_views);
    check(r.unsupported_texture_views == 2, "H2: what we cannot do is counted, and what is harmless is not");
}

// ---------------------------------------------------------------------------
// I — the same surface on the GPU
// ---------------------------------------------------------------------------

/// The same square, drawn by `gpu_scene_renderer` into a float target and read back.
struct gpu_rig
{
    engine::gpu_device gpu;
    engine::gpu_mesh square;
    engine::gpu_scene_renderer scene;
    engine::gpu_sampler nearest;
    SDL_GPUTexture* target = nullptr;
    SDL_GPUTransferBuffer* readback = nullptr;

    ~gpu_rig()
    {
        if (readback != nullptr) { SDL_ReleaseGPUTransferBuffer(gpu.handle(), readback); }
        if (target != nullptr) { SDL_ReleaseGPUTexture(gpu.handle(), target); }
    }

    bool create()
    {
        if (!gpu.create(nullptr, true).ok()) { return false; }
        engine::gpu_shader vs;
        engine::gpu_shader fs;
        if (!vs.load(gpu, "scene.vert", engine::shader_stage::vertex) || !fs.load(gpu, "scene.frag", engine::shader_stage::fragment))
        {
            std::printf("  (shaders did not load)\n");
            return false;
        }
        constexpr SDL_GPUTextureFormat k_float = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
        if (!SDL_GPUTextureSupportsFormat(gpu.handle(), k_float, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)) { return false; }
        const SDL_GPUTextureFormat depth =
            SDL_GPUTextureSupportsFormat(gpu.handle(), SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTURETYPE_2D,
                                         SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER)
                ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT : SDL_GPU_TEXTUREFORMAT_D16_UNORM;
        if (!scene.create(gpu, vs.handle(), fs.handle(), depth, k_float)) { return false; }
        if (!nearest.create(gpu, engine::filter::nearest)) { return false; }

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = k_float;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        ti.width = ti.height = Uint32(k_side);
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        target = SDL_CreateGPUTexture(gpu.handle(), &ti);
        SDL_GPUTransferBufferCreateInfo tb{};
        tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        tb.size = Uint32(k_side * k_side * 16);
        readback = SDL_CreateGPUTransferBuffer(gpu.handle(), &tb);
        if (target == nullptr || readback == nullptr) { return false; }

        engine::mesh_data m;
        m.vertices = {{-1, 1, 0}, {-1, -1, 0}, {1, -1, 0}, {1, 1, 0}};
        m.uvs = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
        m.normals.assign(4, vec3{0, 0, 1});
        m.tangents.assign(4, vec4{1, 0, 0, 1});
        m.indices = {0, 1, 2, 0, 2, 3};
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
        const bool ok = square.create(gpu, cb, m.view(), engine::index_mode::indexed, "square");
        return SDL_SubmitGPUCommandBuffer(cb) && ok;
    }

    std::vector<linear_rgb> draw(const engine::material_uniforms& material, SDL_GPUTexture* albedo, SDL_GPUTexture* normal,
                                 const engine::gpu_surface_maps& maps, const engine::lighting& lights, engine::draw_stats* stats = nullptr,
                                 int copies = 1)
    {
        std::vector<engine::gpu_draw_item> items(static_cast<std::size_t>(copies));
        for (engine::gpu_draw_item& i : items)
        {
            i.mesh = &square;
            i.material = material;
            i.texture = albedo;
            i.normal_map = normal;
            i.maps = maps;
            i.style = engine::surface_style::two_sided;
        }
        engine::scene_light_uniforms light{};
        light.to_light = lights.key.to_light();
        light.key = vec3{lights.key.colour.r, lights.key.colour.g, lights.key.colour.b} * lights.key.irradiance;
        light.ambient = {lights.ambient.r, lights.ambient.g, lights.ambient.b};
        light.eye_world = k_eye;
        light.spec_model = 3.0f;
        const engine::camera_uniforms camera{engine::orthographic(-1, 1, -1, 1, 0.1f, 10.0f) *
                                             engine::look_at(vec3{0, 0, 5}, vec3{0, 0, 0}, vec3{0, 1, 0})};

        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu.handle());
        (void)scene.ensure_depth(gpu, Uint32(k_side), Uint32(k_side));
        SDL_GPUColorTargetInfo ct{};
        ct.texture = target;
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        const SDL_GPUDepthStencilTargetInfo ds = scene.depth_target_info();
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cb, &ct, 1, &ds);
        const engine::draw_stats st = scene.render(cb, pass, items.data(), copies, camera, light, nearest.handle());
        SDL_EndGPURenderPass(pass);
        if (stats != nullptr) { *stats = st; }

        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cb);
        SDL_GPUTextureRegion from{};
        from.texture = target;
        from.w = from.h = Uint32(k_side);
        from.d = 1;
        SDL_GPUTextureTransferInfo to{};
        to.transfer_buffer = readback;
        SDL_DownloadFromGPUTexture(copy, &from, &to);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
        SDL_WaitForGPUFences(gpu.handle(), true, &fence, 1);
        SDL_ReleaseGPUFence(gpu.handle(), fence);

        std::vector<linear_rgb> out(std::size_t(k_side * k_side));
        const auto* p = static_cast<const float*>(SDL_MapGPUTransferBuffer(gpu.handle(), readback, false));
        for (std::size_t i = 0; i < out.size(); ++i) { out[i] = {p[4 * i], p[4 * i + 1], p[4 * i + 2]}; }
        SDL_UnmapGPUTransferBuffer(gpu.handle(), readback);
        return out;
    }
};

/// A CPU texture's texels as the RGBA bytes an upload wants.
engine::image_data pixels_of(const texture& t)
{
    engine::image_data d;
    d.width = t.width();
    d.height = t.height();
    d.source_channels = 4;
    for (const Uint32 c : t.texels())
    {
        d.pixels.insert(d.pixels.end(), {engine::red_of(c), engine::green_of(c), engine::blue_of(c), engine::alpha_of(c)});
    }
    return d;
}

void section_i()
{
    rule("§11  THE SAME SURFACE ON THE GPU");
    gpu_rig rig;
    if (!rig.create())
    {
        std::printf("  no GPU device, or no compiled shaders: this section did not run\n");
        return;
    }
    std::printf("  device: %s\n", SDL_GetGPUDeviceDriver(rig.gpu.handle()));

    // Noise in every map: 4,096 pixels, 4,096 different materials.
    //
    // The colour maps are made TWICE from the same bytes, once as colours and once as
    // plain numbers. A driver is allowed to approximate the sRGB curve, and this machine's
    // does; the plain ones take the curve out, and what is left is the shading.
    rng g(619);
    const auto blank = [](texel_space sp) { return texture(k_side, k_side, 0xFFFFFFFFu, sp); };
    texture paint = blank(texel_space::srgb), paint_n = blank(texel_space::linear), glow = blank(texel_space::srgb), glow_n = blank(texel_space::linear);
    texture bump = blank(texel_space::linear), orm = blank(texel_space::linear);
    for (int y = 0; y < k_side; ++y)
    {
        for (int x = 0; x < k_side; ++x)
        {
            const Uint32 p = texel(g.unit(), g.unit(), g.unit());
            const Uint32 e = g.unit() < 0.2f ? texel(g.unit(), g.unit(), 0.0f) : 0xFF000000u;
            paint.set_texel(x, y, p);
            paint_n.set_texel(x, y, p);
            glow.set_texel(x, y, e);
            glow_n.set_texel(x, y, e);
            const vec3 n = engine::normalised(vec3{g.range(-0.4f, 0.4f), g.range(-0.4f, 0.4f), 1.0f});
            bump.set_texel(x, y, texel(n.x * 0.5f + 0.5f, n.y * 0.5f + 0.5f, n.z * 0.5f + 0.5f));
            orm.set_texel(x, y, texel(g.unit(), g.range(0.2f, 1.0f), g.unit() < 0.5f ? 0.0f : 1.0f));
        }
    }
    const texture white(1, 1, 0xFFFFFFFFu, texel_space::linear);
    engine::gpu_texture t_paint, t_paint_n, t_glow, t_glow_n, t_bump, t_orm, t_orm_srgb, t_white;
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(rig.gpu.handle());
    bool up = true;
    const auto upload = [&](engine::gpu_texture& to, const texture& from, bool srgb) {
        up = to.create_sampled(rig.gpu, cb, pixels_of(from), srgb) && up;
    };
    upload(t_paint, paint, true);
    upload(t_paint_n, paint, false);
    upload(t_glow, glow, true);
    upload(t_glow_n, glow, false);
    upload(t_bump, bump, false);
    upload(t_orm, orm, false);
    upload(t_orm_srgb, orm, true);
    upload(t_white, white, false);
    SDL_SubmitGPUCommandBuffer(cb);
    check(up, "I0: the maps upload");

    engine::material m;
    m.albedo_factor = {0.9f, 0.8f, 0.7f};
    m.surface = {.roughness = 0.9f, .metallic = 0.8f};
    m.occlusion_strength = 0.75f;
    m.emissive = {3.0f, 2.0f, 1.0f};
    m.normal_scale = 1.5f;
    engine::material_uniforms u = engine::uniforms_of(m);
    u.textured = 1.0f;
    u.normal_mapped = 1.0f;

    engine::fill_style s;
    s.albedo = bind(paint_n);
    s.normal_map = bind(bump);
    s.metallic_roughness = bind(orm);
    s.occlusion = bind(orm);
    s.emissive_map = bind(glow_n);
    s.surface = m.surface;
    s.occlusion_strength = m.occlusion_strength;
    s.emissive = m.emissive;
    s.albedo_factor = m.albedo_factor;
    s.normal_scale = m.normal_scale;

    const engine::lighting lights = sun_and_sky();
    const engine::gpu_surface_maps maps{t_orm.handle(), t_orm.handle(), t_glow_n.handle()};
    const double worst = most_apart(rig.draw(u, t_paint_n.handle(), t_bump.handle(), maps, lights), draw(s, lights));
    std::printf("  4,096 different materials, every map and factor at once. The worst pixel is out by %.1e of itself\n", worst);
    check(worst < 1e-3, "I1: the shader and the rasterizer are one equation");

    // One term at a time, so that a pair of errors cannot cancel.
    const auto one = [&](const char* name, auto&& strip_gpu, auto&& strip_cpu) {
        engine::material_uniforms gu = u;
        engine::gpu_surface_maps gm = maps;
        engine::fill_style cs = s;
        strip_gpu(gu, gm);
        strip_cpu(cs);
        const double w = most_apart(rig.draw(gu, t_paint_n.handle(), t_bump.handle(), gm, lights), draw(cs, lights));
        std::printf("    without %-20s %.1e\n", name, w);
        check(w < 1e-3, "I2: ...and with one term removed from both");
    };
    one("metallic-roughness", [](auto&, auto& x) { x.metallic_roughness = nullptr; }, [](auto& c) { c.metallic_roughness = {}; });
    one("occlusion", [](auto&, auto& x) { x.occlusion = nullptr; }, [](auto& c) { c.occlusion = {}; });
    one("emission", [](auto& x, auto&) { x.emissive = {}; }, [](auto& c) { c.emissive = {}; });
    one("the base factor", [](auto& x, auto&) { x.albedo_factor = {1, 1, 1}; }, [](auto& c) { c.albedo_factor = {1, 1, 1}; });
    one("the normal scale", [](auto& x, auto&) { x.normal_scale = 1.0f; }, [](auto& c) { c.normal_scale = 1.0f; });

    // The colours read as colours, as every real material's are.
    s.albedo = bind(paint);
    s.emissive_map = bind(glow);
    const std::vector<linear_rgb> on_cpu = draw(s, lights);
    const double curve = most_apart(rig.draw(u, t_paint.handle(), t_bump.handle(), {t_orm.handle(), t_orm.handle(), t_glow.handle()}, lights), on_cpu);
    std::printf("  with the colour maps read through the driver's own sRGB curve: %.1e\n", curve);
    check(curve < 0.05, "I3: and the driver's curve is close to the real one");

    // The control for all of it: the packed map uploaded as a colour.
    const double off = most_apart(rig.draw(u, t_paint.handle(), t_bump.handle(), {t_orm_srgb.handle(), t_orm_srgb.handle(), t_glow.handle()}, lights), on_cpu);
    std::printf("  the packed map uploaded as an _SRGB texture: a pixel %.0f times too bright\n", off + 1.0);
    check(off > 10.0, "I3: the format is part of the material");

    // Absent maps are white ones.
    const engine::gpu_surface_maps whites{t_white.handle(), t_white.handle(), t_white.handle()};
    const std::vector<linear_rgb> a = rig.draw(u, t_paint.handle(), t_bump.handle(), {}, lights);
    const std::vector<linear_rgb> b = rig.draw(u, t_paint.handle(), t_bump.handle(), whites, lights);
    check(std::memcmp(a.data(), b.data(), a.size() * sizeof(linear_rgb)) == 0, "I4: no map and a white map are the same picture");

    engine::draw_stats st;
    (void)rig.draw(u, t_paint.handle(), t_bump.handle(), maps, lights, &st, 8);
    std::printf("  eight draws of one material: %d texture bind(s), %u bytes of uniforms\n", st.texture_binds, st.uniform_bytes);
    check(st.texture_binds == 1, "I5: eleven textures are still one bind, and it is still skipped");
}

} // namespace

int main(int argc, char** argv)
{
    const char* big = nullptr;
    for (int i = 1; i < argc; ++i) { if (std::strcmp(argv[i], "--big") == 0 && i + 1 < argc) { big = argv[++i]; } }
    std::printf("verify_619 — the rest of a glTF material\n");
    section_a();
    section_b();
    section_c();
    section_d();
    section_e();
    section_f();
    section_g(big);
    section_h();
    if (SDL_Init(SDL_INIT_VIDEO))
    {
        section_i();
        SDL_Quit();   // after the rig is gone: it outliving the video driver is a crash on Vulkan
    }
    else { std::printf("\n  no video driver (%s): the GPU section did not run\n", SDL_GetError()); }
    std::printf("\n%s: %d checks, %d failures\n", g_failures == 0 ? "PASS" : "FAIL", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
