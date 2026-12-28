// engine/src/gfx/instancing.cpp — turning a visible set into as few draws as possible.
//
// Lesson 6.16. Three things live here: the `object_uniforms` -> `gpu_instance`
// unpack, the instance-rate vertex layout, and the sort-then-run-length pass that
// is the whole of batching.

#include <engine/gfx/instancing.hpp>

#include <engine/core/arena.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <numeric>

namespace engine {

gpu_instance instance_of(const mat4& world_from_model, const mat3& normal_from_model)
{
    gpu_instance out{};
    out.world_from_model = world_from_model;

    // THE SAME UNPACK `gpu_scene_renderer::render` DOES BEFORE PUSHING. Three
    // columns, each padded to a `vec4` whose `w` nothing reads — gpu_uniform.hpp
    // argues at length why a `float3x3` is not used, and every word of that
    // argument survives the move to a vertex attribute, because a vertex
    // attribute of three floats is a `float3` and reassembling a 3x3 from three
    // of them is exactly the same three multiply-adds.
    out.normal_from_model[0] = vec4{normal_from_model.c0.x, normal_from_model.c0.y,
                                    normal_from_model.c0.z, 0.0f};
    out.normal_from_model[1] = vec4{normal_from_model.c1.x, normal_from_model.c1.y,
                                    normal_from_model.c1.z, 0.0f};
    out.normal_from_model[2] = vec4{normal_from_model.c2.x, normal_from_model.c2.y,
                                    normal_from_model.c2.z, 0.0f};
    return out;
}

pipeline_desc& describe_instances(pipeline_desc& desc, Uint32 slot)
{
    // `instance_buffer`, not `vertex_buffer`. One enum value inside
    // (`SDL_GPU_VERTEXINPUTRATE_INSTANCE`), and it changes what the hardware
    // multiplies the stride by: the vertex index for a vertex-rate buffer, the
    // instance index for this one. Everything else about the fetch — base
    // address, pitch, offset — is identical, which is Lesson 4.5's formula
    // unchanged.
    desc.instance_buffer(slot, static_cast<Uint32>(sizeof(gpu_instance)));

    // FOUR ATTRIBUTES FOR ONE MATRIX. A vertex attribute is at most four
    // components in every backend SDL_GPU targets, so a 4x4 is four consecutive
    // `float4`s and the shader puts them back together. `offsetof` per column,
    // never a literal 16 — Lesson 4.4's rule, and here it matters more than
    // usual because the four offsets are the one place a transpose could be
    // introduced without any type noticing.
    desc.attribute(4, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, world_from_model)))
        .attribute(5, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, world_from_model)
                                       + sizeof(vec4)))
        .attribute(6, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, world_from_model)
                                       + 2 * sizeof(vec4)))
        .attribute(7, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, world_from_model)
                                       + 3 * sizeof(vec4)))
        .attribute(8, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, normal_from_model)))
        .attribute(9, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, normal_from_model)
                                       + sizeof(vec4)))
        .attribute(10, slot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                   static_cast<Uint32>(offsetof(gpu_instance, normal_from_model)
                                       + 2 * sizeof(vec4)));
    return desc;
}

bool batch_key::matches(const batch_key& other) const
{
    // `memcmp` ON THE MATERIAL, and it is safe here for a reason worth stating
    // rather than assuming: `material_uniforms` is a plain struct of floats with
    // no padding (its own `static_assert` in gpu_uniform.hpp pins the size), so
    // there are no indeterminate bytes for `memcmp` to read. On a struct WITH
    // padding this would compare uninitialised memory and two identical
    // materials would fail to batch, intermittently, depending on what was last
    // on the stack — one of the nastiest bugs in this shape of code.
    //
    // Float equality is also deliberate. Two materials that differ in the last
    // bit genuinely cannot share a draw, because the shader would receive one of
    // the two values for both; a tolerance here would be a rendering error
    // rather than a convenience.
    return mesh == other.mesh
        && texture == other.texture
        && normal_map == other.normal_map
        && maps == other.maps
        && style == other.style
        && blend == other.blend
        && std::memcmp(&material, &other.material, sizeof(material)) == 0;
}

namespace {

/// A total order over keys, so that equal keys become adjacent runs.
///
/// The order itself is arbitrary — it exists to group, not to rank — which is
/// why it compares POINTERS. That makes the batching non-deterministic across
/// runs (allocation addresses move), and for opaque geometry that is harmless
/// because the z-buffer does not care what order draws arrive in (Lesson 3.1).
/// It would be unacceptable for anything whose output depends on draw order,
/// which is exactly why blended draws never reach this comparator.
[[nodiscard]] bool key_less(const batch_key& a, const batch_key& b)
{
    if (a.mesh != b.mesh) { return std::less<const void*>{}(a.mesh, b.mesh); }
    if (a.texture != b.texture) { return std::less<const void*>{}(a.texture, b.texture); }
    if (a.normal_map != b.normal_map)
    {
        return std::less<const void*>{}(a.normal_map, b.normal_map);
    }
    for (SDL_GPUTexture* gpu_surface_maps::*slot : {&gpu_surface_maps::metallic_roughness,
                                                    &gpu_surface_maps::occlusion, &gpu_surface_maps::emissive})
    {
        if (a.maps.*slot != b.maps.*slot) { return std::less<const void*>{}(a.maps.*slot, b.maps.*slot); }
    }
    if (a.style != b.style) { return a.style < b.style; }
    if (a.blend != b.blend) { return a.blend < b.blend; }
    return std::memcmp(&a.material, &b.material, sizeof(a.material)) < 0;
}

/// A number for a key: equal keys have equal ones, and others nearly never. Eight bytes at a
/// time, each multiplied into the rest by an odd constant with its bits well spread.
[[nodiscard]] std::uint64_t hash_of(const batch_key& k)
{
    std::uint64_t h = 0;
    const auto mix = [&h](std::uint64_t v) {
        h = (h ^ v) * 0x9E3779B97F4A7C15ull;
        h ^= h >> 32;
    };
    for (const void* p : {static_cast<const void*>(k.mesh), static_cast<const void*>(k.texture), static_cast<const void*>(k.normal_map),
                          static_cast<const void*>(k.maps.metallic_roughness), static_cast<const void*>(k.maps.occlusion),
                          static_cast<const void*>(k.maps.emissive)})
    {
        mix(reinterpret_cast<std::uintptr_t>(p));
    }
    mix(static_cast<std::uint64_t>(k.style) << 32 | static_cast<std::uint64_t>(k.blend));
    static_assert(sizeof(k.material) % 8 == 0);
    std::uint64_t words[sizeof(k.material) / 8];
    std::memcpy(words, &k.material, sizeof words);
    for (const std::uint64_t w : words) { mix(w); }
    return h;
}

[[nodiscard]] batch_key key_of(const gpu_draw_item& item)
{
    return {item.mesh, item.texture, item.normal_map, item.style, item.blend, item.material, item.maps};
}

} // namespace

void batch_instances(std::span<const gpu_draw_item> items,
                     std::span<const int> visible,
                     std::vector<gpu_instance>& out_instances,
                     std::vector<instance_batch>& out_batches,
                     batch_report* report, arena* scratch)
{
    // `clear()` KEEPS THE CAPACITY, so a steady-state frame allocates nothing.
    // The same bargain `collect_triangles` struck in Lesson 3.10 and for the
    // same reason: the fix for allocation in a hot loop is not a faster
    // allocator, it is not allocating.
    out_instances.clear();
    out_batches.clear();

    batch_report local;

    // The lists of our own are gone when we return. Until Lesson 9.7 they were six
    // `static thread_local` vectors: no allocation either, and memory that every thread which
    // ever came by here kept until the program ended, and that nobody could see.
    arena own;   // asks for nothing until it is asked
    arena& memory = scratch != nullptr ? *scratch : own;
    const arena_scope until_we_return(memory);

    // ---- Gather the candidate indices --------------------------------------
    //
    // Exactly the ones asked for. (6.16 let an empty list mean "all", to save a second
    // function. "Nothing was visible" and "nobody looked" are different answers, and a list
    // cannot tell them apart: see the header.)
    arena_vector<int> opaque(memory);
    arena_vector<int> blended(memory);
    opaque.reserve(visible.size());

    for (const int idx : visible)
    {
        if (idx < 0 || static_cast<std::size_t>(idx) >= items.size()) { continue; }
        const gpu_draw_item& item = items[static_cast<std::size_t>(idx)];

        // NULL IS SKIPPED; INVALID IS NOT CHECKED, and the asymmetry is a
        // separation of concerns rather than an oversight. Batching is a pure
        // grouping over the draw list — it compares pointers, enums and 32 bytes
        // of material — and asking a mesh whether its GPU buffers uploaded drags
        // device state into a function that otherwise needs none. `render_batched`
        // checks `valid()` on each batch's mesh and skips it there, which is
        // where a scene whose model failed to load stops costing pixels.
        //
        // The practical dividend is that this function is testable with no GPU at
        // all, which is how §I of the lesson's harness runs headless.
        if (item.mesh == nullptr) { continue; }

        ++local.items;
        if (item.blend == blend_style::opaque) { opaque.push_back(idx); }
        else { blended.push_back(idx); ++local.blended; }
    }

    // ---- Grouped, and not sorted --------------------------------------------
    //
    // Until Lesson 9.6 this sorted every visible thing by its whole key, and with
    // twenty thousand things that was a quarter of what our side of a frame did:
    // a comparison looks at more than a hundred bytes behind two indices, and a sort
    // makes a hundred and thirty thousand of them. But nobody asked for an ORDER of
    // things. We need equal ones side by side, which a table of the keys seen so far
    // gives us in one pass. The GROUPS are sorted, because a renderer should not
    // draw in the order of a hash, and there are as many of those as draw calls.
    struct group
    {
        batch_key key;
        std::uint64_t hash = 0;
        int count = 0;
        int next = 0;   // where its next instance goes
    };
    arena_vector<group> groups(memory);
    arena_vector<int> group_of(memory);     // for each of `opaque`
    arena_vector<int> table(64, -1, memory);   // open addressing; -1 is an empty place
    groups.reserve(32);
    group_of.reserve(opaque.size());

    const auto place_of = [&](std::uint64_t hash) { return static_cast<std::size_t>(hash) & (table.size() - 1); };
    for (const int idx : opaque)
    {
        const batch_key key = key_of(items[static_cast<std::size_t>(idx)]);
        const std::uint64_t hash = hash_of(key);
        std::size_t at = place_of(hash);
        while (table[at] >= 0)
        {
            const group& g = groups[static_cast<std::size_t>(table[at])];
            if (g.hash == hash && g.key.matches(key)) { break; }   // the same hash is not yet the same key
            at = (at + 1) & (table.size() - 1);
        }
        if (table[at] < 0)
        {
            table[at] = static_cast<int>(groups.size());
            groups.push_back({key, hash, 0, 0});
        }
        const int g = table[at];
        ++groups[static_cast<std::size_t>(g)].count;
        group_of.push_back(g);

        // Never more than half full, or looking for a place becomes a walk.
        if (groups.size() * 2 > table.size())
        {
            table.assign(table.size() * 2, -1);
            for (std::size_t k = 0; k < groups.size(); ++k)
            {
                std::size_t p = place_of(groups[k].hash);
                while (table[p] >= 0) { p = (p + 1) & (table.size() - 1); }
                table[p] = static_cast<int>(k);
            }
        }
    }

    const std::span<int> order = memory.make_array<int>(groups.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        return key_less(groups[static_cast<std::size_t>(a)].key, groups[static_cast<std::size_t>(b)].key);
    });

    int placed = 0;
    for (const int o : order)
    {
        group& g = groups[static_cast<std::size_t>(o)];
        if (!out_batches.empty())
        {
            // WHY did the batch end? One reason, the most significant field first, so
            // that the counts add up to the breaks instead of counting some twice.
            const batch_key& prev = out_batches.back().key;
            if (prev.mesh != g.key.mesh) { ++local.split_by_mesh; }
            else if (prev.texture != g.key.texture || prev.normal_map != g.key.normal_map || !(prev.maps == g.key.maps))
            {
                ++local.split_by_texture;
            }
            else if (prev.style != g.key.style || prev.blend != g.key.blend) { ++local.split_by_style; }
            else { ++local.split_by_material; }
        }
        out_batches.push_back({g.key, placed, g.count});
        g.next = placed;
        placed += g.count;
    }

    out_instances.resize(static_cast<std::size_t>(placed));
    for (std::size_t k = 0; k < opaque.size(); ++k)
    {
        const gpu_draw_item& item = items[static_cast<std::size_t>(opaque[k])];
        int& next = groups[static_cast<std::size_t>(group_of[k])].next;
        out_instances[static_cast<std::size_t>(next++)] = instance_of(item.world_from_model, item.normal_from_model);
    }

    // ---- The blended tail, one batch each, IN ORDER ------------------------
    //
    // Not sorted, not merged, and both of those are correctness rather than
    // laziness: Lesson 6.11 established that `over` is not commutative, so the
    // back-to-front order the caller arrived with is part of the picture. They
    // still become `instance_batch`es of one so that the renderer has a single
    // list to walk — an instanced draw of one instance is an ordinary draw with
    // its matrices arriving by a different road, and costs nothing extra.
    for (int idx : blended)
    {
        const gpu_draw_item& item = items[static_cast<std::size_t>(idx)];
        out_batches.push_back(instance_batch{key_of(item),
                                             static_cast<int>(out_instances.size()), 1});
        out_instances.push_back(instance_of(item.world_from_model, item.normal_from_model));
    }

    for (const instance_batch& b : out_batches)
    {
        ++local.batches;
        if (b.count > 1) { ++local.instanced; }
        local.largest = std::max(local.largest, b.count);
    }

    if (report != nullptr) { *report = local; }
}

void batch_instances(std::span<const gpu_draw_item> items,
                     std::vector<gpu_instance>& out_instances,
                     std::vector<instance_batch>& out_batches,
                     batch_report* report, arena* scratch)
{
    arena own;
    arena& memory = scratch != nullptr ? *scratch : own;
    const arena_scope until_we_return(memory);
    const std::span<int> everything = memory.make_array<int>(items.size());
    std::iota(everything.begin(), everything.end(), 0);
    batch_instances(items, everything, out_instances, out_batches, report, &memory);
}

} // namespace engine
