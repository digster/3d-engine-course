// engine/src/gfx/gltf.cpp — the only translation unit that has ever seen cgltf.
//
// Lesson 6.6. Read `engine/include/engine/gfx/gltf.hpp` first; the design lives
// there. This file is the mechanics, and it has three jobs:
//
//   1. hand the bytes to cgltf and turn its failure enum into ours;
//   2. WALK THE NODE TREE, because a glTF file is a scene and OBJ was a shape;
//   3. copy accessor data into `mesh_data`, which is the one place a
//      combinatorial format meets a single concrete layout;
//   4. (Lesson 7.7b) describe the rest of the file — every node, every skin,
//      each skinned primitive's influences, every animation — in the file's
//      own indices, for `anim/import.cpp` to turn into a skeleton and clips.
//
// Everything cgltf-shaped stops at this file's last line. That is enforced by
// engine/CMakeLists.txt (the include directory is PRIVATE), not by discipline.

// CGLTF_IMPLEMENTATION must be defined in EXACTLY ONE translation unit, exactly
// like stb_image in image.cpp. Defining it in a header would compile a second
// copy of the parser into every file that included it and then fail to link on
// the duplicate symbols — which is the good outcome; the bad one is a build
// system that quietly picks one.
#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <engine/core/log.hpp>
#include <engine/gfx/gltf.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace engine {
namespace {

// ---------------------------------------------------------------------------
//  cgltf's vocabulary, translated into ours
// ---------------------------------------------------------------------------

/// cgltf reports twelve failure kinds; we report nine, and the mapping is where
/// the difference is decided rather than in nine call sites.
///
/// Note what is deliberately COLLAPSED: `unknown_format`, `invalid_json` and
/// `invalid_gltf` all become `invalid_format`, because the caller's response to
/// all three is identical ("this is not a file I can read") and a distinction
/// nobody branches on is a distinction that costs vocabulary for nothing. What
/// is NOT collapsed is `missing_buffer` — a file whose JSON is perfect and whose
/// `.bin` is absent is a completely different bug report, usually a copy that
/// moved one file and not the other.
[[nodiscard]] gltf_status status_of(cgltf_result r)
{
    switch (r)
    {
    case cgltf_result_success:          return gltf_status::ok;
    case cgltf_result_file_not_found:   return gltf_status::cannot_open;
    case cgltf_result_io_error:         return gltf_status::cannot_open;
    case cgltf_result_unknown_format:   return gltf_status::invalid_format;
    case cgltf_result_invalid_json:     return gltf_status::invalid_format;
    case cgltf_result_invalid_gltf:     return gltf_status::invalid_content;
    case cgltf_result_data_too_short:   return gltf_status::missing_buffer;
    case cgltf_result_legacy_gltf:      return gltf_status::invalid_content;
    default:                            return gltf_status::invalid_format;
    }
}

/// Whether we can honour an extension the file says it cannot be read without.
///
/// glTF has two lists. `extensionsUsed` is an invitation: a loader that ignores
/// one draws something plainer. `extensionsRequired` is a condition: the file is
/// NOT readable without it, and the spec has a client that lacks one refuse the
/// asset. The case that matters is geometry compression, where the real vertices
/// are inside the extension and the core accessors have no buffer view — which
/// core glTF defines as all zeros. A loader that skips this test does not crash;
/// it returns a mesh whose every vertex is at the origin, and calls it `ok`.
///
/// The list is short because it holds only what a test exercises.
/// `KHR_mesh_quantization` merely allows positions and normals in smaller integer
/// types, which `cgltf_accessor_read_float` has been reading all along.
/// `KHR_materials_emissive_strength` is one multiplication (Lesson 6.19).
[[nodiscard]] bool implements_extension(std::string_view name)
{
    return name == "KHR_mesh_quantization" || name == "KHR_materials_emissive_strength";
}

/// Whether an accessor's `count` could possibly be true.
///
/// Every array this file builds is sized by a number read out of the asset, so a
/// corrupt one is an allocation of whatever size the corruption spells — and the
/// engine core has no exceptions, so a failed allocation ends the program. A
/// 600-byte file could do it.
///
/// `cgltf_validate` checks counts against buffer sizes and leaves two gaps. An
/// accessor with NO buffer view is legal (it means zeros) and is not checked at
/// all; and the check multiplies stride by count without looking for overflow, so
/// a count near 2^62 wraps round to a small number and passes. No element is
/// smaller than a byte, so "at most one per byte" is a bound a real file cannot
/// break; for the zeros, a million of them is already no use to anybody.
[[nodiscard]] bool plausible_count(const cgltf_accessor& a)
{
    constexpr cgltf_size k_max_implied_zeros = cgltf_size{1} << 20;
    return a.count <= (a.buffer_view != nullptr ? a.buffer_view->size : k_max_implied_zeros);
}

/// glTF's filter enumerants are **OpenGL's GLenum values** — 9728 is
/// `GL_NEAREST` — which is a piece of the format's history showing through.
/// Ours are SDL_GPU's (3.9). Hence a switch and not a cast.
///
/// The mip variants say two things at once, and this function answers the first:
/// how to read WITHIN a level. `mip_filter_of` below answers the second. (Until
/// Lesson 6.19 the second half was dropped here, with a comment saying the engine had
/// no mipmaps; it had had them since 6.10.)
[[nodiscard]] filter filter_of(cgltf_filter_type f)
{
    switch (f)
    {
    case cgltf_filter_type_nearest:
    case cgltf_filter_type_nearest_mipmap_nearest:
    case cgltf_filter_type_nearest_mipmap_linear:
        return filter::nearest;
    default:
        // Includes `undefined`, which the spec leaves to the client. Linear is
        // the engine's default (3.9) and the one an artist expects.
        return filter::linear;
    }
}

/// How to read BETWEEN levels: the last word of the enumerant. Lesson 6.19.
///
/// An unsaid filter means trilinear. The spec leaves the choice to the client, and
/// that is the engine's own default (6.10).
[[nodiscard]] filter mip_filter_of(cgltf_filter_type f)
{
    switch (f)
    {
    case cgltf_filter_type_nearest_mipmap_nearest:
    case cgltf_filter_type_linear_mipmap_nearest:
        return filter::nearest;
    default:
        return filter::linear;
    }
}

/// The same for wrapping. All three glTF modes have an exact counterpart,
/// because both enums are ultimately describing the same three answers to "what
/// is outside [0, 1]?" — which is 3.9's point that these are three right answers
/// rather than a default plus two curiosities.
[[nodiscard]] address_mode address_of(cgltf_wrap_mode w)
{
    switch (w)
    {
    case cgltf_wrap_mode_clamp_to_edge:    return address_mode::clamp_to_edge;
    case cgltf_wrap_mode_mirrored_repeat:  return address_mode::mirrored_repeat;
    default:                               return address_mode::repeat;
    }
}

// ---------------------------------------------------------------------------
//  Reading an accessor
// ---------------------------------------------------------------------------

/// Read `count` elements of `components` floats each out of an accessor.
///
/// **This one function is why we did not write the parser.** The accessor it
/// reads may be `float`, `uint8`, `uint16`, `int8` or `int16`; normalized or
/// not; tightly packed or interleaved with three other attributes at some
/// stride; and sparse, meaning a base array plus a patch list applied on top.
/// `cgltf_accessor_read_float` collapses every one of those cases to "give me
/// element i as floats", and writing it ourselves would have taught byte
/// offsets rather than rendering.
///
/// Returns false if any element could not be read, which is cgltf's way of
/// saying the accessor points outside its buffer view.
[[nodiscard]] bool read_floats(const cgltf_accessor* accessor,
                               std::size_t components,
                               std::vector<float>& out)
{
    if (accessor == nullptr) { return false; }

    out.resize(accessor->count * components);
    for (std::size_t i = 0; i < accessor->count; ++i)
    {
        if (!cgltf_accessor_read_float(accessor, i, &out[i * components], components))
        {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
//  Materials
// ---------------------------------------------------------------------------

/// The three things a glTF sampler says, in the engine's types.
[[nodiscard]] sampler sampler_of(const cgltf_sampler* s)
{
    sampler out;
    if (s == nullptr) { return out; }   // the spec's default is ours: linear, repeat
    out.texel_filter = filter_of(s->mag_filter);
    out.mip_filter = mip_filter_of(s->min_filter);
    out.address_u = address_of(s->wrap_s);
    out.address_v = address_of(s->wrap_t);
    return out;
}

/// One texture slot of a material. Lesson 6.19.
///
/// A slot names a TEXTURE, a texture names an IMAGE and a SAMPLER, and only the image
/// is worth keeping an index to: two textures over one image are one picture read two
/// ways, which is what `asset_store` already does with a name and a colour space.
[[nodiscard]] gltf_texture_ref texture_ref_of(const cgltf_data* data, const cgltf_texture_view& view)
{
    gltf_texture_ref ref;
    if (view.texture == nullptr || view.texture->image == nullptr) { return ref; }
    ref.image = static_cast<int>(cgltf_image_index(data, view.texture->image));
    ref.samp = sampler_of(view.texture->sampler);
    if (view.texture->sampler != nullptr)
    {
        const cgltf_filter_type f = view.texture->sampler->min_filter;
        ref.wants_mips = f != cgltf_filter_type_nearest && f != cgltf_filter_type_linear;
    }
    ref.tex_coord = view.texcoord;
    return ref;
}

/// Whether we will read this slot where the artist put it: from the first set of
/// coordinates, with nothing done to them first.
[[nodiscard]] bool reads_as_written(const cgltf_texture_view& view)
{
    if (view.texture == nullptr) { return true; }
    if (view.texcoord != 0) { return false; }
    if (!view.has_transform) { return true; }
    const cgltf_texture_transform& t = view.transform;
    return t.offset[0] == 0.0f && t.offset[1] == 0.0f && t.rotation == 0.0f
        && t.scale[0] == 1.0f && t.scale[1] == 1.0f && (!t.has_texcoord || t.texcoord == 0);
}

/// Every image, as a path or as bytes. Lesson 6.19; see `gltf_image_desc`.
void describe_images(const cgltf_options& options, const cgltf_data* data,
                     gltf_scene_data& out, gltf_report& report)
{
    out.images.resize(data->images_count);
    for (std::size_t i = 0; i < data->images_count; ++i)
    {
        const cgltf_image& img = data->images[i];
        gltf_image_desc& d = out.images[i];
        d.name = (img.name != nullptr && img.name[0] != '\0') ? img.name
                                                              : ("image_" + std::to_string(i));
        if (img.mime_type != nullptr) { d.mime = img.mime_type; }

        if (img.buffer_view != nullptr)
        {
            // The .glb case. `cgltf_validate` has already checked that the view lies
            // inside its buffer, and the buffers were loaded before that.
            const std::uint8_t* at = cgltf_buffer_view_data(img.buffer_view);
            if (at != nullptr)
            {
                const auto* first = reinterpret_cast<const std::byte*>(at);
                d.bytes.assign(first, first + img.buffer_view->size);
            }
        }
        else if (img.uri != nullptr && std::string_view(img.uri).substr(0, 5) == "data:")
        {
            // `data:image/png;base64,iVBORw0...` — four characters for every three
            // bytes, with up to two `=` saying how many of the last three are not there.
            const std::string_view uri(img.uri);
            const std::size_t comma = uri.find(',');
            if (comma != std::string_view::npos
                && uri.substr(0, comma).find(";base64") != std::string_view::npos)
            {
                std::string_view text = uri.substr(comma + 1);
                while (!text.empty() && text.back() == '=') { text.remove_suffix(1); }
                const std::size_t size = text.size() * 3 / 4;
                void* decoded = nullptr;
                if (size > 0
                    && cgltf_load_buffer_base64(&options, size, img.uri + comma + 1, &decoded)
                           == cgltf_result_success)
                {
                    const auto* first = static_cast<const std::byte*>(decoded);
                    d.bytes.assign(first, first + size);
                    std::free(decoded);
                }
                if (d.mime.empty()) { d.mime = std::string(uri.substr(5, uri.find(';') - 5)); }
            }
        }
        else if (img.uri != nullptr)
        {
            // "a%20texture.png" is a file called "a texture.png". cgltf decodes in
            // place, and shortens, so it gets a copy.
            d.uri = img.uri;
            d.uri.resize(cgltf_decode_uri(d.uri.data()));
        }
        if (d.embedded()) { ++report.embedded_images; }
    }
}

/// Turn one cgltf material into a description.
///
/// Short, and it is worth noticing how short: `metallicFactor` and
/// `roughnessFactor` go straight into `microsurface` with no conversion at all.
/// That is Lessons 6.3 and 6.4 having derived the parameters rather than picking
/// them — an engine using a hand-tuned "gloss" would need a fitted curve here,
/// and the fit would be a guess that made every imported asset subtly wrong.
[[nodiscard]] gltf_material_desc describe_material(const cgltf_data* data, const cgltf_material& m,
                                                   std::size_t index)
{
    gltf_material_desc desc;

    desc.name = (m.name != nullptr && m.name[0] != '\0')
        ? m.name
        : ("material_" + std::to_string(index));

    desc.double_sided = m.double_sided != 0;
    desc.wants_normal_texture = m.normal_texture.texture != nullptr;

    // ---- LESSON 6.11: the gap 6.6 §10 named -------------------------------
    //
    // Two lines, and they close the one silent hole in this importer. Between
    // 6.6 and 6.11 `alphaMode` was not read at all, so every cutout leaf and
    // every window imported as opaque cardboard — with no status, because a
    // status says "the file wants what the engine cannot do" and the engine had
    // no blend state to compare against. It has one now.
    //
    // SPELT OUT AS A SWITCH RATHER THAN CAST, which is Lesson 6.4's rule about
    // enums crossing a boundary: `cgltf_alpha_mode` and `engine::alpha_mode`
    // happen to agree in order today, and a `static_cast` would turn the day
    // either of them gains a value into a silent remapping of every material in
    // every asset. The switch stops compiling instead.
    switch (m.alpha_mode)
    {
    case cgltf_alpha_mode_opaque: desc.mode = alpha_mode::opaque; break;
    case cgltf_alpha_mode_mask:   desc.mode = alpha_mode::mask;   break;
    case cgltf_alpha_mode_blend:  desc.mode = alpha_mode::blend;  break;
    default:                      desc.mode = alpha_mode::opaque; break;
    }

    // cgltf applies the spec's default of 0.5 during parsing, so this is never
    // an uninitialised read — and it carries a cutoff even for BLEND and OPAQUE
    // materials, which is harmless: the renderer is what declines to consult it.
    desc.alpha_cutoff = m.alpha_cutoff;

    // LESSON 6.7. `cgltf_texture_view::scale` is documented in the header as
    // "equivalent to strength for occlusion_texture" — one field serving two
    // slots, which is a small piece of cgltf economy worth knowing about,
    // because reading it off the wrong slot gives you an occlusion strength.
    if (m.normal_texture.texture != nullptr)
    {
        desc.normal_scale = m.normal_texture.scale;
        desc.normal_map = texture_ref_of(data, m.normal_texture);   // 6.19
    }

    // ---- LESSON 6.19: occlusion and emission --------------------------------
    //
    // Outside the `pbrMetallicRoughness` block, because the format put them there:
    // they are not part of the metallic-roughness model and any other model would
    // use them too. The strength of an occlusion texture is cgltf's `scale`, the
    // same field that is a normal texture's scale two lines up.
    if (m.occlusion_texture.texture != nullptr)
    {
        desc.occlusion = texture_ref_of(data, m.occlusion_texture);
        desc.occlusion_strength = m.occlusion_texture.scale;
    }
    desc.emissive = texture_ref_of(data, m.emissive_texture);
    const float strength = m.has_emissive_strength ? m.emissive_strength.emissive_strength : 1.0f;
    desc.emissive_factor = {m.emissive_factor[0] * strength, m.emissive_factor[1] * strength,
                            m.emissive_factor[2] * strength};

    // A material may legally have no `pbrMetallicRoughness` block — it might be
    // using an extension we do not implement. Its defaults then apply, which is
    // what `desc` already holds.
    if (m.has_pbr_metallic_roughness)
    {
        const cgltf_pbr_metallic_roughness& pbr = m.pbr_metallic_roughness;

        // LINEAR ALREADY. See gltf.hpp: the factor is linear, the texture is
        // sRGB-encoded, and calling to_linear here is the classic importer bug.
        desc.base_colour = {pbr.base_color_factor[0],
                            pbr.base_color_factor[1],
                            pbr.base_color_factor[2]};
        desc.alpha = pbr.base_color_factor[3];

        desc.surface.metallic  = pbr.metallic_factor;
        desc.surface.roughness = pbr.roughness_factor;
        // f0 stays at k_dielectric_f0 = 0.04, which is exactly what glTF fixes
        // it to: the spec sets the dielectric IOR at 1.5, and
        // ((1-1.5)/(1+1.5))^2 = 0.04. Two independent derivations agreeing is
        // the reason no conversion is needed here either.

        desc.wants_metallic_roughness_texture =
            pbr.metallic_roughness_texture.texture != nullptr;

        // LESSON 6.19: by reference, so that an image inside the file is as good as
        // one beside it. Until then `base_colour_uri` was all there was, an embedded
        // image has none, and most downloaded .glb files arrived untextured.
        desc.base_colour_map = texture_ref_of(data, pbr.base_color_texture);
        desc.metallic_roughness = texture_ref_of(data, pbr.metallic_roughness_texture);
        if (desc.base_colour_map.present()) { desc.samp = desc.base_colour_map.samp; }
    }

    return desc;
}

// ---------------------------------------------------------------------------
//  Node walking
// ---------------------------------------------------------------------------

/// cgltf writes a node's world matrix as sixteen floats, **column-major**, which
/// is exactly `mat4`'s own storage (2.5) — so this is a copy and not a
/// transpose.
///
/// It is worth pausing on how much of a coincidence that is not. glTF stores
/// matrices column-major because that is what its `matrix` property specifies;
/// `mat4` is column-major because its columns are where the basis vectors land;
/// and HLSL constant buffers want the same thing, which is why Module 4 uploads
/// a `mat4` with a plain memcpy. Three independent decisions, one layout, and
/// the transpose that catches out every second importer never arises.
[[nodiscard]] mat4 to_mat4_column_major(const float m[16])
{
    return mat4{{m[0],  m[1],  m[2],  m[3]},
                {m[4],  m[5],  m[6],  m[7]},
                {m[8],  m[9],  m[10], m[11]},
                {m[12], m[13], m[14], m[15]}};
}

/// Read a primitive's JOINTS_n / WEIGHTS_n sets into `built` — Lesson 7.7b.
///
/// Sets are paired by their index `n`, and **only a contiguous run from 0 whose
/// JOINTS and WEIGHTS both exist and both match the vertex count is used.** The
/// spec requires the two to come in equal numbers; a file that breaks that has
/// weights that belong to no joints or joints with no weights, and guessing a
/// pairing would be animating the mesh by the guess. So the geometry is kept, the
/// influences are dropped, and `skipped_bad_influences` says so.
///
/// Joint indices are read with `cgltf_accessor_read_uint`, never through floats:
/// an unsigned byte or short read as a float is exact, but routing an INDEX
/// through a float is how a 24-bit-mantissa bug gets written the day somebody
/// widens the type.
void read_influences(const cgltf_primitive& prim, std::size_t vertex_count,
                     gltf_primitive& built, gltf_report& report)
{
    constexpr int k_max_sets = 8;   // 32 influences; the spec sets no limit, we set one
    const cgltf_accessor* joints[k_max_sets]{};
    const cgltf_accessor* weights[k_max_sets]{};
    bool any = false;

    for (std::size_t a = 0; a < prim.attributes_count; ++a)
    {
        const cgltf_attribute& attr = prim.attributes[a];
        if (attr.index < 0 || attr.index >= k_max_sets) { continue; }
        if (attr.type == cgltf_attribute_type_joints)
        {
            joints[attr.index] = attr.data;
            any = true;
        }
        else if (attr.type == cgltf_attribute_type_weights)
        {
            weights[attr.index] = attr.data;
            any = true;
        }
    }
    if (!any) { return; }

    int sets = 0;
    while (sets < k_max_sets && joints[sets] != nullptr && weights[sets] != nullptr) { ++sets; }

    bool usable = sets > 0;
    for (int s = sets; s < k_max_sets; ++s)
    {
        // A JOINTS_n or WEIGHTS_n past the paired run, alone: the sets do not
        // pair up, and the spec says they MUST.
        if (joints[s] != nullptr || weights[s] != nullptr) { usable = false; }
    }
    for (int s = 0; s < sets && usable; ++s)
    {
        usable = joints[s]->count == vertex_count && weights[s]->count == vertex_count;
    }
    if (!usable)
    {
        ++report.skipped_bad_influences;
        return;
    }

    const std::size_t per_vertex = static_cast<std::size_t>(sets) * 4u;
    built.joints.assign(vertex_count * per_vertex, 0u);
    built.weights.assign(vertex_count * per_vertex, 0.0f);

    for (int s = 0; s < sets; ++s)
    {
        for (std::size_t v = 0; v < vertex_count; ++v)
        {
            cgltf_uint j[4]{};
            cgltf_float w[4]{};
            if (!cgltf_accessor_read_uint(joints[s], v, j, 4)
                || !cgltf_accessor_read_float(weights[s], v, w, 4))
            {
                ++report.skipped_bad_influences;
                built.joints.clear();
                built.weights.clear();
                return;
            }
            for (int k = 0; k < 4; ++k)
            {
                const std::size_t at = v * per_vertex + static_cast<std::size_t>(s) * 4u
                                      + static_cast<std::size_t>(k);
                // An index past 65,535 cannot exist: JOINTS_n is an unsigned
                // byte or short by the spec, so this narrowing is lossless for
                // every conforming file, and `anim::import_rig` range-checks the
                // result against the skin anyway.
                built.joints[at] = static_cast<std::uint16_t>(j[k] > 0xFFFFu ? 0xFFFFu : j[k]);
                built.weights[at] = w[k];
            }
        }
    }

    built.influence_sets = sets;
    report.max_influence_sets = std::max(report.max_influence_sets, sets);
}

/// Carry per-vertex influence data through `with_normals`' flat split — 7.7b.
///
/// Flat normal generation writes one new vertex per triangle CORNER, in index
/// order, so new vertex `k` is old vertex `indices[k]` (skipping any triangle with
/// an out-of-range index, exactly as `with_normals` skips it). Every other
/// parallel array was rebuilt by `with_normals` itself; these two are ours, so we
/// must follow it. Forget, and the character's influences land on the wrong
/// vertices — a mesh that deforms like shredded paper.
void follow_flat_split(std::span<const std::uint16_t> old_indices, std::size_t old_count,
                       gltf_primitive& built)
{
    if (built.influence_sets == 0) { return; }
    const std::size_t per = static_cast<std::size_t>(built.influence_sets) * 4u;

    std::vector<std::uint16_t> joints;
    std::vector<float> weights;
    joints.reserve(old_indices.size() * per);
    weights.reserve(old_indices.size() * per);

    for (std::size_t t = 0; t + 2 < old_indices.size(); t += 3)
    {
        const std::uint16_t c[3]{old_indices[t], old_indices[t + 1], old_indices[t + 2]};
        if (c[0] >= old_count || c[1] >= old_count || c[2] >= old_count) { continue; }
        for (std::uint16_t i : c)
        {
            joints.insert(joints.end(), built.joints.begin() + static_cast<std::ptrdiff_t>(i * per),
                          built.joints.begin() + static_cast<std::ptrdiff_t>((i + 1u) * per));
            weights.insert(weights.end(), built.weights.begin() + static_cast<std::ptrdiff_t>(i * per),
                           built.weights.begin() + static_cast<std::ptrdiff_t>((i + 1u) * per));
        }
    }
    built.joints = std::move(joints);
    built.weights = std::move(weights);
}

/// Fill in what the file left out: flat normals, then tangents. One piece at a time.
void finish_geometry(gltf_primitive& built, bool made_normals, gltf_report& report)
{
    mesh_data& out = built.geometry;

    // ---- Normals we had to invent -----------------------------------------
    //
    // The spec says a client SHOULD compute flat normals when a primitive has
    // none, and `with_normals` (3.6) already does exactly that — including
    // splitting the vertices, which is why the result is assigned back wholesale
    // rather than having its normals array filled in place.
    if (made_normals)
    {
        // 7.7b: the split renumbers vertices, and the influences read with them are
        // numbered the old way. Keep the old indices long enough to follow it.
        const std::vector<std::uint16_t> old_indices = out.indices;
        const std::size_t old_count = out.vertices.size();
        out = with_normals(out.view(), normal_style::flat);
        follow_flat_split(old_indices, old_count, built);
    }

    // ---- Tangents we had to invent -----------------------------------------
    //
    // AFTER the normals, and the order is not arbitrary: `with_tangents`
    // orthogonalises against the normal, so it needs one to exist — and if flat
    // generation ran above it also split the vertices, so running the tangent
    // pass first would compute a frame for an array that no longer exists.
    //
    // The spec says a client SHOULD generate tangents with MikkTSpace when a
    // normal texture is present and TANGENT is not. We generate our own
    // (`with_tangents`), which is the honest 90% and is named as such: MikkTSpace
    // is a specific published algorithm whose whole point is that a baker and a
    // renderer agree bit-for-bit, and ours will differ at seams. §8 says so.
    if (out.tangents.empty() && !out.uvs.empty() && !out.normals.empty())
    {
        out = with_tangents(out.view());
        if (!out.tangents.empty()) { ++report.generated_tangents; }
    }
}

/// **Cut a primitive into pieces that a 16-bit index can name.** Lesson 6.19.
///
/// Walk the triangles in the file's order and give each piece its own numbering: a
/// vertex gets the next free number the first time a piece uses it. When the next
/// triangle would not fit, start another piece. A vertex whose triangles fall on both
/// sides of a cut is written into both, and that is the whole cost; exporters write
/// neighbouring triangles near one another, so cuts are short (6.19 §9 counts them).
///
/// `max_vertices` bounds a piece's vertices. `max_triangles` bounds its triangles, for
/// a primitive whose normals are missing: `with_normals` is about to give every
/// triangle three vertices of its own, and the ceiling applies to what comes OUT.
void cut_into_pieces(const gltf_primitive& whole, std::span<const std::uint32_t> indices,
                     std::size_t max_vertices, std::size_t max_triangles,
                     std::vector<gltf_primitive>& pieces, gltf_report& report)
{
    constexpr std::uint32_t k_unnamed = 0xFFFFFFFFu;
    const mesh_data& from = whole.geometry;
    const std::size_t per = static_cast<std::size_t>(whole.influence_sets) * 4u;   // 7.7b

    std::vector<std::uint32_t> local(from.vertices.size(), k_unnamed);   // this piece's names
    std::vector<std::uint32_t> used;                                     // ...and who has one
    std::vector<std::uint8_t> written(from.vertices.size(), 0);          // in any piece so far

    gltf_primitive piece;
    piece.influence_sets = whole.influence_sets;
    const auto close = [&] {
        if (piece.geometry.indices.empty()) { return; }
        pieces.push_back(std::move(piece));
        piece = {};
        piece.influence_sets = whole.influence_sets;
        for (const std::uint32_t v : used) { local[v] = k_unnamed; }
        used.clear();
    };

    for (std::size_t t = 0; t + 2 < indices.size(); t += 3)
    {
        std::size_t fresh = 0;
        for (std::size_t k = 0; k < 3; ++k) { fresh += local[indices[t + k]] == k_unnamed ? 1u : 0u; }
        if (used.size() + fresh > max_vertices || piece.geometry.indices.size() / 3 >= max_triangles)
        {
            close();
        }

        for (std::size_t k = 0; k < 3; ++k)
        {
            const std::uint32_t v = indices[t + k];
            if (local[v] == k_unnamed)
            {
                local[v] = static_cast<std::uint32_t>(used.size());
                used.push_back(v);
                if (written[v] != 0) { ++report.repeated_vertices; }
                written[v] = 1;

                mesh_data& to = piece.geometry;
                to.vertices.push_back(from.vertices[v]);
                if (!from.uvs.empty()) { to.uvs.push_back(from.uvs[v]); }
                if (!from.normals.empty()) { to.normals.push_back(from.normals[v]); }
                if (!from.tangents.empty()) { to.tangents.push_back(from.tangents[v]); }
                for (std::size_t j = v * per; j < (v + 1u) * per; ++j)
                {
                    piece.joints.push_back(whole.joints[j]);
                    piece.weights.push_back(whole.weights[j]);
                }
            }
            piece.geometry.indices.push_back(static_cast<std::uint16_t>(local[v]));
        }
    }
    close();
}

/// Build one primitive's geometry from its accessors: **usually one piece, more if it
/// is over the ceiling** (Lesson 6.19).
///
/// Returns false — having recorded WHY in the report — for the two cases a
/// primitive can be skipped: it is not made of triangles, or it has no positions.
///
/// Lesson 7.7b changed what it fills — whole primitives, rather than geometry
/// alone — because a skinned primitive's influences have to be read beside its
/// positions and must follow them through everything below.
[[nodiscard]] bool build_geometry(const cgltf_primitive& prim,
                                  std::vector<gltf_primitive>& pieces,
                                  gltf_report& report)
{
    gltf_primitive built;
    mesh_data& out = built.geometry;

    // TRIANGLES ONLY, and the skip is counted rather than silent. Strips and
    // fans are legal glTF and a renderer that draws them is a renderer with a
    // second index-buffer topology to configure everywhere; points and lines
    // are a different pipeline entirely (4.8). Converting a strip to a list is
    // ten lines and is Exercise 4.
    if (prim.type != cgltf_primitive_type_triangles)
    {
        ++report.skipped_non_triangles;
        return false;
    }

    // ---- Find the attributes we understand --------------------------------
    //
    // Iterated by NAME rather than fetched by index, because a glTF primitive's
    // attributes are a dictionary and their order carries no meaning. A file may
    // carry TANGENT, COLOR_0, JOINTS_0 and four texture coordinate sets; we take
    // three and ignore the rest without complaint, which is the correct
    // behaviour for a format designed to be extended. (Lesson 7.7b reads
    // JOINTS_n and WEIGHTS_n as well, in `read_influences`, by the same rule.)
    const cgltf_accessor* positions = nullptr;
    const cgltf_accessor* normals = nullptr;
    const cgltf_accessor* uvs = nullptr;
    const cgltf_accessor* tangents = nullptr;   // 6.7

    for (std::size_t a = 0; a < prim.attributes_count; ++a)
    {
        const cgltf_attribute& attr = prim.attributes[a];
        if (attr.type == cgltf_attribute_type_position && positions == nullptr)
        {
            positions = attr.data;
        }
        else if (attr.type == cgltf_attribute_type_normal && normals == nullptr)
        {
            normals = attr.data;
        }
        else if (attr.type == cgltf_attribute_type_tangent && tangents == nullptr)
        {
            // VEC4, not VEC3, and the fourth component is the handedness of the
            // frame (glTF §3.7.2.1: "the w component ... is 1 or -1 and
            // indicates the handedness of the tangent basis"). Reading it as a
            // VEC3 loses the sign, and the symptom is that a symmetric model —
            // whose uv chart is mirrored down the middle, as every symmetric
            // model's is — lights one half as the mirror image of the other.
            tangents = attr.data;
        }
        else if (attr.type == cgltf_attribute_type_texcoord && attr.index == 0)
        {
            // TEXCOORD_0 specifically. A material names which set it wants and
            // ours only ever wants the first, so a second set is data we can
            // read and have nothing to do with.
            uvs = attr.data;
        }
    }

    if (positions == nullptr || positions->count == 0)
    {
        ++report.skipped_no_positions;
        return false;
    }

    const int vertex_count = static_cast<int>(positions->count);
    report.max_primitive_vertices = std::max(report.max_primitive_vertices, vertex_count);

    // ---- Positions ---------------------------------------------------------
    //
    // NO AXIS CONVERSION. glTF is right-handed Y-up and so are we (see the
    // header). The three floats are copied into a vec3 in the order they were
    // written, and verify_66 §B asserts that a hand-computed position in the
    // file arrives at the same numbers in memory.
    std::vector<float> scratch;
    if (!read_floats(positions, 3, scratch)) { return false; }

    out.vertices.resize(static_cast<std::size_t>(vertex_count));
    for (int i = 0; i < vertex_count; ++i)
    {
        out.vertices[static_cast<std::size_t>(i)] =
            vec3{scratch[static_cast<std::size_t>(i) * 3 + 0],
                 scratch[static_cast<std::size_t>(i) * 3 + 1],
                 scratch[static_cast<std::size_t>(i) * 3 + 2]};
    }

    // ---- Texture coordinates ----------------------------------------------
    //
    // AND NO V FLIP EITHER, which is the surprise if you arrive here from the
    // OBJ loader. glTF §3.9.3: "The origin of the texture coordinates (0, 0)
    // corresponds to the upper left corner of a texture image." That is
    // `texture`'s convention exactly (3.9), and OBJ's is the opposite — so
    // `mesh_import::flip_uv_v`, which is correct for every OBJ this engine has
    // ever loaded, would turn every glTF asset upside down. The flip belongs to
    // the FORMAT, not to the importer's taste, which is why it is applied in
    // load_obj's caller and not here.
    if (uvs != nullptr && uvs->count == positions->count && read_floats(uvs, 2, scratch))
    {
        out.uvs.resize(static_cast<std::size_t>(vertex_count));
        for (int i = 0; i < vertex_count; ++i)
        {
            out.uvs[static_cast<std::size_t>(i)] =
                vec2{scratch[static_cast<std::size_t>(i) * 2 + 0],
                     scratch[static_cast<std::size_t>(i) * 2 + 1]};
        }
        ++report.with_uvs;
    }

    // ---- Normals -----------------------------------------------------------
    if (normals != nullptr && normals->count == positions->count
        && read_floats(normals, 3, scratch))
    {
        out.normals.resize(static_cast<std::size_t>(vertex_count));
        for (int i = 0; i < vertex_count; ++i)
        {
            out.normals[static_cast<std::size_t>(i)] =
                vec3{scratch[static_cast<std::size_t>(i) * 3 + 0],
                     scratch[static_cast<std::size_t>(i) * 3 + 1],
                     scratch[static_cast<std::size_t>(i) * 3 + 2]};
        }
        ++report.with_normals;
    }

    // ---- Tangents ----------------------------------------------------------
    //
    // Read if present; GENERATED below if not, and only when the primitive has
    // both uvs and normals — see `with_tangents`, which is where the derivation
    // lives. Note the asymmetry with normals: a file's normals are common and a
    // file's TANGENT is not, because most exporters emit it only when the
    // material has a normal texture.
    if (tangents != nullptr && tangents->count == positions->count
        && read_floats(tangents, 4, scratch))
    {
        out.tangents.resize(static_cast<std::size_t>(vertex_count));
        for (int i = 0; i < vertex_count; ++i)
        {
            out.tangents[static_cast<std::size_t>(i)] =
                vec4{scratch[static_cast<std::size_t>(i) * 4 + 0],
                     scratch[static_cast<std::size_t>(i) * 4 + 1],
                     scratch[static_cast<std::size_t>(i) * 4 + 2],
                     scratch[static_cast<std::size_t>(i) * 4 + 3]};
        }
        ++report.with_tangents;
    }

    // ---- Indices -----------------------------------------------------------
    //
    // A primitive may have none, in which case the vertices are consumed in
    // order — which is `mesh`'s "expanded" form (4.5) and is easiest to produce
    // by writing the identity index buffer rather than by giving the rest of the
    // engine a second case to handle.
    //
    // WIDE, until the ceiling below has been dealt with (6.19). The file's component
    // type may be uint8, uint16 or uint32, and `cgltf_accessor_read_index` returns a
    // cgltf_size whichever it was; narrowing here, before knowing whether the numbers
    // fit, is how a model turns into a spray of triangles.
    std::vector<std::uint32_t> wide(prim.indices != nullptr ? prim.indices->count
                                                            : static_cast<std::size_t>(vertex_count));
    for (std::size_t i = 0; i < wide.size(); ++i)
    {
        wide[i] = prim.indices != nullptr
            ? static_cast<std::uint32_t>(cgltf_accessor_read_index(prim.indices, i))
            : static_cast<std::uint32_t>(i);
    }

    // ---- Influences (Lesson 7.7b) ------------------------------------------
    //
    // Read against the vertex count as the FILE has it, before anything below
    // can renumber the vertices.
    read_influences(prim, static_cast<std::size_t>(vertex_count), built, report);

    // ---- The ceiling, Lesson 6.19 -------------------------------------------
    //
    // Two ways to be over it, and the second was a silent bug from 6.6 to 6.19. A
    // primitive with no normals is about to have its vertices un-shared, three to a
    // triangle, so 65,536 vertices allow only 21,845 triangles: a 150 x 150 grid
    // without normals was already past it, its indices wrapped, and it drew as the
    // spray this file's header warns about.
    const bool make_normals = out.normals.empty();
    if (make_normals) { ++report.generated_normals; }
    const std::size_t ceiling = static_cast<std::size_t>(k_max_primitive_vertices);
    const std::size_t triangles = wide.size() / 3;
    const bool fits = out.vertices.size() <= ceiling && (!make_normals || triangles * 3 <= ceiling);

    const std::size_t first = pieces.size();
    if (fits)
    {
        out.indices.assign(wide.size(), 0);
        for (std::size_t i = 0; i < wide.size(); ++i) { out.indices[i] = static_cast<std::uint16_t>(wide[i]); }
        pieces.push_back(std::move(built));
    }
    else
    {
        ++report.split_primitives;
        cut_into_pieces(built, wide, ceiling, make_normals ? ceiling / 3 : triangles + 1, pieces, report);
    }
    for (std::size_t i = first; i < pieces.size(); ++i) { finish_geometry(pieces[i], make_normals, report); }
    return true;
}

/// Walk one node and its children, emitting a primitive per mesh primitive.
///
/// Recursive, and the recursion is the shape of the data rather than a
/// preference: a glTF scene is a forest of nodes, each with a local transform,
/// and a node's world transform is the product down from the root. cgltf already
/// offers `cgltf_node_transform_world`, which walks up the parent chain — we use
/// it rather than accumulating on the way down, because it is the library's own
/// answer and it handles the `matrix` versus `TRS` distinction (a node may
/// specify either, never both) that we would otherwise have to re-implement.
void walk_node(const cgltf_node* node,
               const cgltf_data* data,
               gltf_scene_data& out,
               gltf_report& report)
{
    if (node == nullptr) { return; }
    ++report.nodes;

    if (node->mesh != nullptr)
    {
        float world[16];
        cgltf_node_transform_world(node, world);

        for (std::size_t p = 0; p < node->mesh->primitives_count; ++p)
        {
            const cgltf_primitive& prim = node->mesh->primitives[p];

            std::vector<gltf_primitive> pieces;
            if (!build_geometry(prim, pieces, report)) { continue; }

            // One, except for a primitive that had to be cut (6.19). The pieces share a
            // node, a skin and a material, so to everything downstream they are what a
            // file with several primitives in one mesh has always been.
            for (gltf_primitive& built : pieces)
            {
                built.world_from_local = to_mat4_column_major(world);
                built.node = static_cast<int>(cgltf_node_index(data, node));
                built.skin = (node->skin != nullptr)
                    ? static_cast<int>(cgltf_skin_index(data, node->skin))
                    : -1;
                if (built.skin >= 0 && built.influence_sets > 0) { ++report.skinned_primitives; }
                built.material = (prim.material != nullptr)
                    ? static_cast<int>(cgltf_material_index(data, prim.material))
                    : -1;
                built.node_name = (node->name != nullptr && node->name[0] != '\0')
                    ? node->name
                    : ("node_" + std::to_string(cgltf_node_index(data, node)));

                report.vertices  += static_cast<int>(built.geometry.vertices.size());
                report.triangles += static_cast<int>(built.geometry.triangle_count());
                ++report.primitives;

                out.primitives.push_back(std::move(built));
            }
        }
    }

    for (std::size_t c = 0; c < node->children_count; ++c)
    {
        walk_node(node->children[c], data, out, report);
    }
}

// ---------------------------------------------------------------------------
//  Lesson 7.7b: the tree, the skins and the animations, described
// ---------------------------------------------------------------------------

/// A name the file gave, or a generated one — never empty, for the reason
/// `describe_material` gives: an unnamed thing still needs to be findable.
[[nodiscard]] std::string name_or(const char* name, const char* kind, std::size_t index)
{
    return (name != nullptr && name[0] != '\0') ? std::string(name)
                                                : (std::string(kind) + "_" + std::to_string(index));
}

/// Every node, in the file's order, with its local transform as a `transform`.
///
/// **TRS is read field by field, not through `cgltf_node_transform_local`.**
/// That function would hand back a matrix, and a matrix would then have to be
/// decomposed again to get the rotation a clip interpolates — a round trip that
/// costs float error and buys nothing. cgltf has already filled the spec's
/// defaults into the fields a node omitted (identity rotation, unit scale), so a
/// node that wrote nothing reads as the identity with no special case.
///
/// A node that wrote `matrix` is the one case that has to be decomposed, and
/// `transform_from_affine` (Lesson 7.5) is the engine's one decomposer: its
/// `out_of_square` is carried so the importer can say whether the file kept the
/// spec's promise that such a matrix has no shear.
void describe_nodes(const cgltf_data* data, gltf_scene_data& out, gltf_report& report)
{
    out.nodes.resize(data->nodes_count);
    for (std::size_t i = 0; i < data->nodes_count; ++i)
    {
        const cgltf_node& n = data->nodes[i];
        gltf_node_desc& d = out.nodes[i];

        d.name = name_or(n.name, "node", i);
        d.parent = (n.parent != nullptr) ? static_cast<int>(cgltf_node_index(data, n.parent)) : -1;
        d.mesh = (n.mesh != nullptr) ? static_cast<int>(cgltf_mesh_index(data, n.mesh)) : -1;
        d.skin = (n.skin != nullptr) ? static_cast<int>(cgltf_skin_index(data, n.skin)) : -1;

        if (n.has_matrix)
        {
            const transform_extraction e = transform_from_affine(to_mat4_column_major(n.matrix));
            d.local = e.value;
            d.from_matrix = true;
            d.out_of_square = e.out_of_square;
            ++report.matrix_nodes;
        }
        else
        {
            d.local.position = {n.translation[0], n.translation[1], n.translation[2]};
            d.local.rotation = quat_from_xyzw(n.rotation[0], n.rotation[1],
                                              n.rotation[2], n.rotation[3]);
            d.local.scale = {n.scale[0], n.scale[1], n.scale[2]};
        }
    }
}

/// Every skin: its joint list, and its inverse bind matrices if it has any.
void describe_skins(const cgltf_data* data, gltf_scene_data& out, gltf_report& report)
{
    out.skins.resize(data->skins_count);
    report.skins = static_cast<int>(data->skins_count);

    for (std::size_t i = 0; i < data->skins_count; ++i)
    {
        const cgltf_skin& s = data->skins[i];
        gltf_skin_desc& d = out.skins[i];

        d.name = name_or(s.name, "skin", i);
        d.skeleton = (s.skeleton != nullptr) ? static_cast<int>(cgltf_node_index(data, s.skeleton)) : -1;
        d.joints.reserve(s.joints_count);
        for (std::size_t j = 0; j < s.joints_count; ++j)
        {
            d.joints.push_back(static_cast<int>(cgltf_node_index(data, s.joints[j])));
        }

        // ABSENT IS NOT MISSING. No accessor means identity matrices, by the
        // spec's own default; `inverse_bind` stays empty and the importer
        // applies that default rather than inventing matrices of its own.
        if (s.inverse_bind_matrices == nullptr) { continue; }

        std::vector<float> m;
        if (!read_floats(s.inverse_bind_matrices, 16, m) || s.inverse_bind_matrices->count < s.joints_count)
        {
            ++report.short_inverse_binds;
            continue;
        }
        d.inverse_bind.reserve(s.joints_count);
        for (std::size_t j = 0; j < s.joints_count; ++j)
        {
            // Column-major in the file and column-major in `mat4` — the same
            // no-transpose coincidence `to_mat4_column_major` documents.
            d.inverse_bind.push_back(to_mat4_column_major(&m[j * 16]));
        }
    }
}

/// Every animation, with its samplers' keys read out and its channels resolved to
/// node indices.
///
/// Values are read as floats whatever the accessor stored — a rotation may be
/// written as normalised bytes or shorts — with one correction cgltf does not make.
/// The spec decodes a normalised SIGNED component as `max(c / 127, -1)` (and
/// `/ 32767` for shorts), and cgltf 1.15 divides without the `max`: the one value
/// of each type that has no positive twin, -128 or -32768, decodes to -1.0079 or
/// -1.00003 instead of -1. A rotation key is renormalised on import anyway, so this
/// clamp changes no picture — it is here because a decode that disagrees with the
/// spec is a bug report waiting for the asset that finds it.
void describe_animations(const cgltf_data* data, gltf_scene_data& out, gltf_report& report)
{
    out.animations.resize(data->animations_count);
    report.animations = static_cast<int>(data->animations_count);

    for (std::size_t i = 0; i < data->animations_count; ++i)
    {
        const cgltf_animation& a = data->animations[i];
        gltf_animation_desc& d = out.animations[i];
        d.name = name_or(a.name, "animation", i);

        d.samplers.resize(a.samplers_count);
        for (std::size_t s = 0; s < a.samplers_count; ++s)
        {
            const cgltf_animation_sampler& src = a.samplers[s];
            gltf_sampler_desc& dst = d.samplers[s];

            switch (src.interpolation)
            {
            case cgltf_interpolation_type_step:
                dst.interpolation = gltf_interpolation::step;
                break;
            case cgltf_interpolation_type_cubic_spline:
                dst.interpolation = gltf_interpolation::cubic_spline;
                break;
            default:
                dst.interpolation = gltf_interpolation::linear;
                break;
            }

            if (src.input == nullptr || src.output == nullptr) { continue; }
            dst.components = static_cast<int>(cgltf_num_components(src.output->type));
            if (!read_floats(src.input, 1, dst.times)
                || !read_floats(src.output, static_cast<std::size_t>(dst.components), dst.values))
            {
                dst.times.clear();
                dst.values.clear();
                continue;
            }

            const cgltf_component_type ct = src.output->component_type;
            if (src.output->normalized
                && (ct == cgltf_component_type_r_8 || ct == cgltf_component_type_r_16))
            {
                for (float& v : dst.values) { v = std::max(v, -1.0f); }
            }
        }

        d.channels.resize(a.channels_count);
        for (std::size_t c = 0; c < a.channels_count; ++c)
        {
            const cgltf_animation_channel& src = a.channels[c];
            gltf_channel_desc& dst = d.channels[c];

            dst.node = (src.target_node != nullptr)
                ? static_cast<int>(cgltf_node_index(data, src.target_node))
                : -1;
            dst.sampler = (src.sampler != nullptr)
                ? static_cast<int>(cgltf_animation_sampler_index(&a, src.sampler))
                : -1;
            switch (src.target_path)
            {
            case cgltf_animation_path_type_translation: dst.path = gltf_path::translation; break;
            case cgltf_animation_path_type_rotation:    dst.path = gltf_path::rotation;    break;
            case cgltf_animation_path_type_scale:       dst.path = gltf_path::scale;       break;
            case cgltf_animation_path_type_weights:     dst.path = gltf_path::weights;     break;
            default:
                // A path this parser does not know (an extension's, or a typo).
                // Spelt out rather than defaulted to translation, which would
                // animate the node's position with somebody else's numbers:
                // with no target it is simply ignored, as §3.11 says a channel
                // with no node is.
                dst.node = -1;
                break;
            }
            ++report.channels;
        }
    }
}

}   // namespace

// ---------------------------------------------------------------------------
//  The public surface
// ---------------------------------------------------------------------------

const char* name_of(gltf_status s)
{
    switch (s)
    {
    case gltf_status::ok:                    return "ok";
    case gltf_status::cannot_open:           return "cannot open";
    case gltf_status::invalid_format:        return "not glTF, or unreadable JSON";
    case gltf_status::invalid_content:       return "violates the glTF specification";
    case gltf_status::missing_buffer:        return "a buffer could not be resolved";
    case gltf_status::no_primitives:         return "nothing to draw";
    case gltf_status::unsupported_primitive: return "unsupported primitive mode";
    case gltf_status::missing_positions:     return "a primitive has no POSITION";
    case gltf_status::too_many_vertices:     return "over the uint16 index ceiling";
    case gltf_status::unsupported_extension: return "requires an extension we do not implement";
    }
    return "?";
}

gltf_material_desc gltf_default_material()
{
    // glTF §5.19: a primitive with no material uses base colour (1,1,1,1),
    // metallic 1.0, roughness 1.0. Spelled as the spec's numbers rather than as
    // `microsurface{}`'s defaults, which are the ENGINE's opinion (0.5 / 0.0)
    // and a different thing entirely.
    gltf_material_desc desc;
    desc.name = "glTF default";
    desc.base_colour = {1.0f, 1.0f, 1.0f};
    desc.alpha = 1.0f;
    desc.surface.metallic = 1.0f;
    desc.surface.roughness = 1.0f;
    return desc;
}

gltf_report parse_gltf(std::span<const std::byte> bytes,
                       const char* base_dir,
                       gltf_scene_data& out)
{
    gltf_report report;
    out.clear();

    if (bytes.empty())
    {
        report.status = gltf_status::cannot_open;
        ENGINE_LOG_ERROR(log_asset, "glTF: empty input");
        return report;
    }

    // Zero-initialised options means "auto-detect the container and use the
    // default allocator and file reader". The auto-detect reads the first four
    // bytes: "glTF" is the binary container, anything else is parsed as JSON.
    cgltf_options options{};
    cgltf_data* data = nullptr;

    cgltf_result result = cgltf_parse(&options, bytes.data(), bytes.size(), &data);
    if (result != cgltf_result_success)
    {
        report.status = status_of(result);
        ENGINE_LOG_ERROR(log_asset, "glTF: parse failed (%s)", name_of(report.status));
        return report;
    }

    // From here every exit must free `data`. This is C, so there is no
    // destructor to lean on — which is itself the argument for keeping cgltf
    // inside one file with one exit path per failure, rather than letting a
    // `cgltf_data*` travel.
    report.binary = (data->file_type == cgltf_file_type_glb);
    report.meshes = static_cast<int>(data->meshes_count);
    report.file_materials = static_cast<int>(data->materials_count);
    report.file_images = static_cast<int>(data->images_count);
    if (data->asset.generator != nullptr) { report.generator = data->asset.generator; }

    // Before anything is read from it: can this file be read at all?
    for (std::size_t i = 0; i < data->extensions_required_count; ++i)
    {
        if (implements_extension(data->extensions_required[i])) { continue; }

        report.status = gltf_status::unsupported_extension;
        report.missing_extension = data->extensions_required[i];
        ENGINE_LOG_ERROR(log_asset, "glTF: the file requires %s, which this engine does not "
                                    "implement. Re-export it without that option.",
                         report.missing_extension.c_str());
        cgltf_free(data);
        return report;
    }

    // RESOLVE THE BUFFERS, which is the step that turns a description into
    // bytes. Three sources, all handled here: an external `.bin` beside the
    // file, a base64 `data:` URI inline in the JSON, and the binary chunk of a
    // `.glb`. `base_dir` is what makes the first one possible, and its absence
    // is exactly why `parse_gltf` takes it.
    //
    // Passed through untouched, null included. cgltf reads null as "there is no
    // directory" and refuses external buffers, and reads "" as the working
    // directory — so folding the empty string into null, which this line used to
    // do, made `load_gltf("cube.gltf")` fail while `"./cube.gltf"` worked.
    result = cgltf_load_buffers(&options, data, base_dir);
    if (result != cgltf_result_success)
    {
        report.status = gltf_status::missing_buffer;
        ENGINE_LOG_ERROR(log_asset,
                         "glTF: buffers unresolved (base dir '%s'). An external .bin "
                         "must sit beside the .gltf that names it.",
                         base_dir != nullptr ? base_dir : "(none)");
        cgltf_free(data);
        return report;
    }

    // cgltf_validate checks the invariants the SPEC states and the parser does
    // not: that accessors fit inside their buffer views, that an index accessor
    // has an integer component type, that a mesh's attributes agree on a count.
    // Running it is the difference between rejecting a bad file and reading past
    // the end of a buffer — and it is one line, plus the one question it does not
    // ask (see `plausible_count`).
    result = cgltf_validate(data);
    const bool counts_ok = std::all_of(data->accessors, data->accessors + data->accessors_count,
                                       plausible_count);
    if (result != cgltf_result_success || !counts_ok)
    {
        report.status = gltf_status::invalid_content;
        ENGINE_LOG_ERROR(log_asset, "glTF: failed validation");
        cgltf_free(data);
        return report;
    }

    // ---- Images, then materials, so that each index means something --------
    describe_images(options, data, out, report);

    out.materials.reserve(data->materials_count);
    for (std::size_t i = 0; i < data->materials_count; ++i)
    {
        const cgltf_material& m = data->materials[i];
        out.materials.push_back(describe_material(data, m, i));
        gltf_material_desc& desc = out.materials.back();
        if (desc.base_colour_map.present()) { desc.base_colour_uri = out.images[static_cast<std::size_t>(desc.base_colour_map.image)].uri; }
        if (desc.normal_map.present()) { desc.normal_uri = out.images[static_cast<std::size_t>(desc.normal_map.image)].uri; }
        for (const cgltf_texture_view* view : {&m.pbr_metallic_roughness.base_color_texture,
                                               &m.pbr_metallic_roughness.metallic_roughness_texture,
                                               &m.normal_texture, &m.occlusion_texture, &m.emissive_texture})
        {
            if (!reads_as_written(*view)) { ++report.unsupported_texture_views; }
        }

        // LESSON 6.11. Counted here rather than inside `describe_material`,
        // because that function is pure — a `cgltf_material` in, a description
        // out — and reaching into the report from inside it would give it a
        // second job and a reason to care what order it is called in.
        switch (out.materials.back().mode)
        {
        case alpha_mode::mask:   ++report.masked_materials;  break;
        case alpha_mode::blend:  ++report.blended_materials; break;
        case alpha_mode::opaque: break;
        }
    }

    // ---- Then the scene ----------------------------------------------------
    //
    // `data->scene` is the file's DEFAULT scene, which may be absent — a glTF
    // file is allowed to be a library of nodes with no scene selected, and a
    // viewer is then free to pick. We fall back to the first declared scene, and
    // failing that to every root node in the file, so that a hand-written test
    // file without a `scene` property still loads.
    const cgltf_scene* scene = data->scene;
    if (scene == nullptr && data->scenes_count > 0) { scene = &data->scenes[0]; }

    if (scene != nullptr)
    {
        for (std::size_t n = 0; n < scene->nodes_count; ++n)
        {
            walk_node(scene->nodes[n], data, out, report);
        }
    }
    else
    {
        for (std::size_t n = 0; n < data->nodes_count; ++n)
        {
            if (data->nodes[n].parent == nullptr)
            {
                walk_node(&data->nodes[n], data, out, report);
            }
        }
    }

    // ---- Lesson 7.7b: the tree, the skins, the animations ------------------
    //
    // After the walk, and independent of it: the walk visits only what the
    // scene reaches and flattens it, while these three describe the whole file
    // in its own indices. A file with no skins and no animations — every file
    // this engine loaded before this lesson — gets a node table and two empty
    // vectors, and nothing above changed for it.
    describe_nodes(data, out, report);
    describe_skins(data, out, report);
    describe_animations(data, out, report);

    cgltf_free(data);

    // ---- Was any of that worth having? ------------------------------------
    if (out.primitives.empty())
    {
        // The skip counters are what makes this diagnosable: "nothing to draw" plus
        // "3 primitives with no positions" is a bug report, and the status alone is a
        // shrug. (`too_many_vertices` is never the answer since 6.19.)
        report.status = report.skipped_no_positions > 0 ? gltf_status::missing_positions
                      : report.skipped_non_triangles > 0
                          ? gltf_status::unsupported_primitive
                          : gltf_status::no_primitives;
        ENGINE_LOG_ERROR(log_asset, "glTF: %s (nodes %d, meshes %d)",
                         name_of(report.status), report.nodes, report.meshes);
        return report;
    }

    report.status = gltf_status::ok;
    return report;
}

gltf_report load_gltf(const char* path, gltf_scene_data& out)
{
    gltf_report report;
    out.clear();

    if (path == nullptr)
    {
        report.status = gltf_status::cannot_open;
        return report;
    }

    std::size_t size = 0;
    void* data = SDL_LoadFile(path, &size);
    if (data == nullptr)
    {
        report.status = gltf_status::cannot_open;
        ENGINE_LOG_ERROR(log_asset, "glTF: cannot open '%s': %s", path, SDL_GetError());
        return report;
    }

    // The directory the file came from, WITH its trailing separator, because
    // that is what cgltf concatenates a relative buffer URI onto. A file in the
    // working directory has no separator at all and gets an empty base dir —
    // which names the working directory, and is not the same as no base dir.
    std::string base_dir(path);
    const std::size_t cut = base_dir.find_last_of("/\\");
    base_dir = (cut == std::string::npos) ? std::string() : base_dir.substr(0, cut + 1);

    report = parse_gltf(std::span<const std::byte>(static_cast<const std::byte*>(data), size),
                        base_dir.c_str(), out);

    // SDL_free, not free: memory allocated inside SDL is returned to SDL's
    // allocator, for the cross-runtime reason load_obj states at length (3.5).
    SDL_free(data);
    return report;
}

}   // namespace engine
