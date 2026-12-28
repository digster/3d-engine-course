// engine/include/engine/gfx/gpu_assets.hpp — what has been sent to the graphics card.
//
// Lesson 9.5. The asset store (5.5) keeps meshes and textures in our memory and names them with
// handles. The card has memory of its own. This is the list of what is there: ask it for a
// handle, and the first time it uploads, and after that it answers.
//
// A handle is a slot and a generation (5.4), and both matter here. The slot says where to look.
// If the generation is another one, the mesh that was in that slot has been unloaded and
// something else has moved in, and what the card has is a picture of the previous tenant.
#pragma once

#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_mesh.hpp>
#include <engine/gfx/gpu_texture.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/texture.hpp>
#include <engine/math/bounds.hpp>

#include <SDL3/SDL.h>

#include <cstdint>
#include <deque>

namespace engine {

/// The card's copies of what is in an `asset_store`: a mesh or a texture is sent when it is first drawn. See the top of this file.
class gpu_assets
{
public:
    /// The device must outlive this.
    void create(const gpu_device& dev) { device_ = &dev; }
    void destroy();

    /// The mesh on the card, or nullptr if the handle is dead or the upload failed. Uploading
    /// records a copy into `cb`, so call it before any pass of the frame has begun.
    [[nodiscard]] const gpu_mesh* mesh(SDL_GPUCommandBuffer* cb, const mesh_pool& meshes, mesh_handle h);

    /// The mesh's own box, in model space. Of a mesh that `mesh` has returned.
    [[nodiscard]] aabb bounds(mesh_handle h) const;

    /// The texture on the card, with its mipmaps, or nullptr. Colours go up as sRGB and data as it
    /// is, by what the texture says it holds (`texture::space`, 6.7).
    [[nodiscard]] SDL_GPUTexture* texture(SDL_GPUCommandBuffer* cb, const texture_pool& textures, texture_handle h);

    /// The mesh or texture behind this handle has been written to: send it again when it is next
    /// asked for. (A character skinned on the CPU does this every frame.)
    void changed(mesh_handle h);
    void changed(texture_handle h);

    /// Give back everything whose handle no longer names anything. Call it when something has
    /// been unloaded, or now and then.
    void forget_unloaded(const mesh_pool& meshes, const texture_pool& textures);

    [[nodiscard]] int uploads() const { return uploads_; }
    void reset_uploads() { uploads_ = 0; }

private:
    struct mesh_slot
    {
        std::uint32_t generation = 0;   ///< 0 is no generation: nothing here
        bool stale = false;
        gpu_mesh mesh;
        aabb bounds;
    };
    struct texture_slot
    {
        std::uint32_t generation = 0;
        bool stale = false;
        gpu_texture texture;
    };

    const gpu_device* device_ = nullptr;
    /// By the handle's index. Deques and not vectors, because `mesh` hands out pointers and the
    /// next call may add a slot: a deque grows at its end without moving what it has.
    std::deque<mesh_slot> meshes_;
    std::deque<texture_slot> textures_;
    int uploads_ = 0;
};

} // namespace engine
