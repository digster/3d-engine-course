// engine/include/engine/gfx/gpu_skybox.hpp — the sky, behind everything.
//
// Lesson 9.5. The shaders are 6.15's and have had no class until now: a triangle that covers the
// screen, at the far plane, asking a cube map what is in the direction of each pixel. Draw it
// AFTER the opaque surfaces, so that it is shaded only where nothing was drawn, and before the
// transparent ones, which blend over it.
#pragma once

#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_pipeline.hpp>
#include <engine/math/mat4.hpp>

#include <SDL3/SDL.h>

namespace engine {

/// Draws the sky behind everything else: one triangle over the whole picture, and only where nothing stands.
class gpu_skybox
{
public:
    [[nodiscard]] bool create(const gpu_device& dev, SDL_GPUShader* vertex, SDL_GPUShader* fragment,
                              SDL_GPUTextureFormat colour_format, SDL_GPUTextureFormat depth_format,
                              SDL_GPUSampleCount samples);
    void destroy() { pipeline_.destroy(); }
    [[nodiscard]] bool valid() const { return pipeline_.valid(); }

    /// @param world_from_camera  a rigid placement; the camera looks along its -z
    /// @param sky                a cube map of linear radiance
    void record(SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* pass, const mat4& world_from_camera, float fovy,
                float aspect, SDL_GPUTexture* sky, SDL_GPUSampler* sampler, float intensity) const;

private:
    gpu_pipeline pipeline_;
};

} // namespace engine
