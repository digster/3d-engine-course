// engine/src/gfx/gpu_lines.cpp — see gpu_lines.hpp. Lesson 9.11.
#include <engine/gfx/gpu_lines.hpp>

#include <engine/core/log.hpp>
#include <engine/gfx/colour.hpp>

namespace engine {

bool gpu_lines::create(const gpu_device& dev, SDL_GPUShader* vertex, SDL_GPUShader* fragment, SDL_GPUTextureFormat target, int capacity)
{
    pipeline_desc desc(dev, vertex, fragment);
    desc.colour_target_format(target).instance_buffer(0, static_cast<Uint32>(sizeof(gpu_line)));
    desc.attribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0);
    desc.attribute(1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, 12);
    desc.attribute(2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 16);
    desc.attribute(3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 28);
    (void)desc.blend(false);
    desc.raw().rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;   // which way round depends on where the line runs
    capacity_ = static_cast<std::size_t>(capacity);
    if (!pipeline_.create(dev, desc.info())
        || !buffer_.create(dev, SDL_GPU_BUFFERUSAGE_VERTEX, static_cast<Uint32>(capacity_ * sizeof(gpu_line)), "lines"))
    {
        ENGINE_LOG_ERROR(log_gpu, "gpu_lines: the pipeline or the buffer was not created");
        pipeline_.destroy();
        return false;
    }
    return true;
}

void gpu_lines::upload(SDL_GPUCommandBuffer* cb, std::span<const debug_line> lines)
{
    records_.clear();
    if (!valid() || lines.empty()) { return; }
    if (lines.size() > capacity_)
    {
        ENGINE_LOG_WARN(log_gpu, "gpu_lines: %zu lines, and room for %zu", lines.size(), capacity_);
        lines = lines.first(capacity_);
    }
    for (const debug_line& l : lines) { records_.push_back({l.a, l.pixels, l.b, {red_of(l.colour), green_of(l.colour), blue_of(l.colour), alpha_of(l.colour)}}); }
    if (!buffer_.write(cb, records_.data(), static_cast<Uint32>(records_.size() * sizeof(gpu_line)))) { records_.clear(); }
}

void gpu_lines::record(SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* pass, const mat4& clip_from_world, float width, float height, bool encode) const
{
    if (records_.empty()) { return; }
    SDL_BindGPUGraphicsPipeline(pass, pipeline_.handle());
    const SDL_GPUBufferBinding from{.buffer = buffer_.handle(), .offset = 0};
    SDL_BindGPUVertexBuffers(pass, 0, &from, 1);
    const line_uniforms lens{clip_from_world, {0.5f * width, 0.5f * height}, {}};
    SDL_PushGPUVertexUniformData(cb, 0, &lens, sizeof lens);
    const float target[4] = {encode ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f};
    SDL_PushGPUFragmentUniformData(cb, 0, target, sizeof target);
    // Six corners for each record, and all of them in one call.
    SDL_DrawGPUPrimitives(pass, 6, static_cast<Uint32>(records_.size()), 0, 0);
}

} // namespace engine
