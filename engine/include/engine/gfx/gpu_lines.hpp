// engine/include/engine/gfx/gpu_lines.hpp — `debug_lines` (5.11), drawn by the graphics card.
//
// Lesson 9.11. Over the finished picture and not hidden by anything in it: for what one wants to see
// in any case, the handles of an editor and the box round what is selected.
#pragma once

#include <engine/gfx/debug_lines.hpp>
#include <engine/gfx/gpu_buffer.hpp>
#include <engine/gfx/gpu_device.hpp>
#include <engine/gfx/gpu_pipeline.hpp>
#include <engine/math/mat4.hpp>

#include <SDL3/SDL_gpu.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace engine {

/// One line, as the card gets it. `lines.vert.hlsl` reads it once for six corners.
struct gpu_line
{
    vec3 a;
    float pixels = 1.5f;
    vec3 b;
    std::uint8_t rgba[4]{};
};
static_assert(sizeof(gpu_line) == 32, "must match gpu_lines::create");

/// b0 of `lines.vert.hlsl`.
struct line_uniforms
{
    mat4 clip_from_world;
    float half_viewport[2]{};
    float pad0[2]{};
};
static_assert(sizeof(line_uniforms) == 80, "must match lines.vert.hlsl");

/// Draws a `debug_lines` with the card, each line as wide as it wants to be. See the top of this file.
class gpu_lines
{
public:
    [[nodiscard]] bool create(const gpu_device& dev, SDL_GPUShader* vertex, SDL_GPUShader* fragment, SDL_GPUTextureFormat target, int capacity = 8192);
    [[nodiscard]] bool valid() const { return pipeline_.valid(); }

    /// Before the pass. Lines beyond the capacity are left out, and it says so.
    void upload(SDL_GPUCommandBuffer* cb, std::span<const debug_line> lines);

    /// In a pass without a depth buffer. `encode`: the target is plain UNORM (6.1).
    void record(SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* pass, const mat4& clip_from_world, float width, float height, bool encode) const;

private:
    gpu_pipeline pipeline_;
    gpu_stream_buffer buffer_;
    std::vector<gpu_line> records_;
    std::size_t capacity_ = 0;
};

} // namespace engine
