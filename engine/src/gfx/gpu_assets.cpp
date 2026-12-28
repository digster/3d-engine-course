// engine/src/gfx/gpu_assets.cpp — see the header. Lesson 9.5.
#include <engine/gfx/gpu_assets.hpp>

#include <engine/core/assert.hpp>
#include <engine/core/log.hpp>
#include <engine/gfx/image.hpp>

namespace engine {

namespace {

/// The slot for a handle, made if there is none yet.
template <class Slots>
auto& slot_of(Slots& slots, std::uint32_t index)
{
    if (index >= slots.size()) { slots.resize(index + 1u); }
    return slots[index];
}

/// A `texture` holds ARGB words (1.6) and an upload wants the bytes R, G, B, A (4.7).
image_data image_of(const texture& t)
{
    image_data out;
    out.width = t.width();
    out.height = t.height();
    out.source_channels = 4;
    out.pixels.reserve(t.texels().size() * 4u);
    for (const Uint32 texel : t.texels())
    {
        out.pixels.push_back(static_cast<std::uint8_t>(texel >> 16));
        out.pixels.push_back(static_cast<std::uint8_t>(texel >> 8));
        out.pixels.push_back(static_cast<std::uint8_t>(texel));
        out.pixels.push_back(static_cast<std::uint8_t>(texel >> 24));
    }
    return out;
}

} // namespace

void gpu_assets::destroy()
{
    meshes_.clear();
    textures_.clear();
    device_ = nullptr;
}

const gpu_mesh* gpu_assets::mesh(SDL_GPUCommandBuffer* cb, const mesh_pool& meshes, mesh_handle h)
{
    ENGINE_ASSERT(device_ != nullptr);
    const mesh_data* const source = meshes.get(h);
    if (source == nullptr) { return nullptr; }

    mesh_slot& s = slot_of(meshes_, h.index());
    if (s.generation == h.generation() && !s.stale) { return s.mesh.valid() ? &s.mesh : nullptr; }

    // Written down before the upload is tried. If it fails it will fail again next frame, and
    // one message is a message and sixty a second are not.
    s.generation = h.generation();
    s.stale = false;
    s.bounds = bounds_of(source->vertices);
    ++uploads_;
    if (source->normals.empty())
    {
        ENGINE_LOG_WARN(log_gpu, "gpu_assets: mesh %u has no normals, so no light will find it: see with_normals (3.6)", h.index());
    }
    if (!s.mesh.create(*device_, cb, source->view(), index_mode::indexed, "asset"))
    {
        ENGINE_LOG_ERROR(log_gpu, "gpu_assets: mesh %u was not uploaded; it will not be drawn", h.index());
        s.mesh.destroy();
        return nullptr;
    }
    return &s.mesh;
}

aabb gpu_assets::bounds(mesh_handle h) const
{
    return h.index() < meshes_.size() && meshes_[h.index()].generation == h.generation() ? meshes_[h.index()].bounds : aabb{};
}

SDL_GPUTexture* gpu_assets::texture(SDL_GPUCommandBuffer* cb, const texture_pool& textures, texture_handle h)
{
    ENGINE_ASSERT(device_ != nullptr);
    const engine::texture* const source = textures.get(h);
    if (source == nullptr || source->empty()) { return nullptr; }

    texture_slot& s = slot_of(textures_, h.index());
    if (s.generation == h.generation() && !s.stale) { return s.texture.handle(); }

    s.generation = h.generation();
    s.stale = false;
    ++uploads_;
    const bool colour = source->space() == texel_space::srgb;
    if (!s.texture.create_sampled(*device_, cb, image_of(*source), colour, "asset", true))
    {
        ENGINE_LOG_ERROR(log_gpu, "gpu_assets: texture %u was not uploaded; its surface will be plain", h.index());
        s.texture.destroy();
    }
    return s.texture.handle();
}

void gpu_assets::changed(mesh_handle h)
{
    if (h.index() < meshes_.size()) { meshes_[h.index()].stale = true; }
}

void gpu_assets::changed(texture_handle h)
{
    if (h.index() < textures_.size()) { textures_[h.index()].stale = true; }
}

void gpu_assets::forget_unloaded(const mesh_pool& meshes, const texture_pool& textures)
{
    for (std::uint32_t i = 0; i < meshes_.size(); ++i)
    {
        if (meshes_[i].generation != 0 && meshes.get(make_handle<mesh_data>(i, meshes_[i].generation)) == nullptr) { meshes_[i] = mesh_slot{}; }
    }
    for (std::uint32_t i = 0; i < textures_.size(); ++i)
    {
        if (textures_[i].generation != 0 && textures.get(make_handle<engine::texture>(i, textures_[i].generation)) == nullptr) { textures_[i] = texture_slot{}; }
    }
}

} // namespace engine
