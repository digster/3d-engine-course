// engine/src/gfx/gpu_skybox.cpp — see the header. Lesson 9.5.
#include <engine/gfx/gpu_skybox.hpp>

#include <engine/core/log.hpp>
#include <engine/math/vec3.hpp>

#include <cmath>

namespace engine {

namespace {

/// `cbuffer Skybox` in skybox.vert.hlsl: three directions, each padded to a register (4.6).
struct skybox_rays
{
    vec3 right;
    float pad0 = 0.0f;
    vec3 up;
    float pad1 = 0.0f;
    vec3 forward;
    float pad2 = 0.0f;
};
static_assert(sizeof(skybox_rays) == 48, "three registers");

/// `cbuffer SkyboxShade` in skybox.frag.hlsl.
struct skybox_shade
{
    float intensity = 1.0f;
    float level = 0.0f;
    float pad0 = 0.0f;
    float pad1 = 0.0f;
};

} // namespace

bool gpu_skybox::create(const gpu_device& dev, SDL_GPUShader* vertex, SDL_GPUShader* fragment,
                        SDL_GPUTextureFormat colour_format, SDL_GPUTextureFormat depth_format, SDL_GPUSampleCount samples)
{
    pipeline_desc desc(dev, vertex, fragment);
    desc.colour_target_format(colour_format).samples(samples).depth_write(false);
    SDL_GPUGraphicsPipelineCreateInfo& raw = desc.raw();
    raw.target_info.has_depth_stencil_target = true;
    raw.target_info.depth_stencil_format = depth_format;
    raw.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;   // a triangle with no inside: whichever way round
    raw.depth_stencil_state.enable_depth_test = true;
    // The triangle is at depth 1 exactly, and so is a cleared buffer. LESS would draw no sky.
    raw.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    if (!pipeline_.create(dev, desc.info()))
    {
        ENGINE_LOG_ERROR(log_gpu, "gpu_skybox: the pipeline was not created");
        return false;
    }
    return true;
}

void gpu_skybox::record(SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* pass, const mat4& world_from_camera, float fovy,
                        float aspect, SDL_GPUTexture* sky, SDL_GPUSampler* sampler, float intensity) const
{
    if (!valid() || sky == nullptr || sampler == nullptr) { return; }
    const float half_height = std::tan(0.5f * fovy);
    skybox_rays rays;
    rays.right = xyz(world_from_camera.c0) * (half_height * aspect);
    rays.up = xyz(world_from_camera.c1) * half_height;
    rays.forward = -xyz(world_from_camera.c2);
    const skybox_shade shade{.intensity = intensity};

    SDL_BindGPUGraphicsPipeline(pass, pipeline_.handle());
    SDL_PushGPUVertexUniformData(cb, 0, &rays, sizeof rays);
    SDL_PushGPUFragmentUniformData(cb, 0, &shade, sizeof shade);
    const SDL_GPUTextureSamplerBinding binding{.texture = sky, .sampler = sampler};
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}

} // namespace engine
