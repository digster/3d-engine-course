// engine/include/engine/gfx/lens.hpp — from the world to a pixel, and from a pixel into the world.
//
// Lesson 9.11. The way there is the whole of Module 2. The way back is not a point but a ray: a
// pixel has two numbers and a place in the world has three.
#pragma once

#include <engine/ecs/camera.hpp>
#include <engine/math/mat4.hpp>
#include <engine/math/ray.hpp>
#include <engine/math/vec2.hpp>
#include <engine/math/vec3.hpp>

#include <cmath>

namespace engine {

/// A camera, where it stands, and how large its picture is. Pixels count from the top left, as the
/// mouse does.
struct lens
{
    vec3 eye{};
    vec3 right{1.0f, 0.0f, 0.0f};
    vec3 up{0.0f, 1.0f, 0.0f};
    vec3 forward{0.0f, 0.0f, -1.0f};
    float fovy = 0.87f;
    float width = 1.0f;
    float height = 1.0f;

    [[nodiscard]] float aspect() const { return width / height; }

    /// Everything that lies behind this pixel, as far as `range`. Its direction is not of length one:
    /// `t` = 1 is at the end.
    [[nodiscard]] ray through(vec2 pixel, float range = 1000.0f) const
    {
        return ray_through(eye, forward, right, up, fovy, aspect(), 2.0f * pixel.x / width - 1.0f, 1.0f - 2.0f * pixel.y / height, range);
    }

    /// How far in front of the eye, measured along the way it looks. Behind it: negative.
    [[nodiscard]] float depth_of(vec3 p) const { return dot(p - eye, forward); }

    /// Which pixel shows `p`. False if it is behind the eye, and then `pixel` is not touched.
    [[nodiscard]] bool project(vec3 p, vec2& pixel) const
    {
        const float depth = depth_of(p);
        if (depth < 1.0e-4f) { return false; }
        const float k = 1.0f / (depth * std::tan(0.5f * fovy));   // similar triangles (2.10)
        pixel = {0.5f * width * (1.0f + dot(p - eye, right) * k / aspect()), 0.5f * height * (1.0f - dot(p - eye, up) * k)};
        return true;
    }

    /// How long something at `p` has to be in the world to be one pixel long on the screen. With this
    /// a handle can be as large in the distance as in front of us.
    [[nodiscard]] float pixel_at(vec3 p) const { return 2.0f * std::fmax(depth_of(p), 1.0e-4f) * std::tan(0.5f * fovy) / height; }
};

/// The lens of a camera entity, for a picture of so many pixels.
[[nodiscard]] inline lens lens_of(const ecs::world_transform& at, const ecs::camera& c, float width, float height)
{
    const vec4 r = at.matrix.c0;
    const vec4 u = at.matrix.c1;
    const vec4 b = at.matrix.c2;   // backwards: a camera looks along -z (2.9)
    return {translation_of(at.matrix), {r.x, r.y, r.z}, {u.x, u.y, u.z}, {-b.x, -b.y, -b.z}, c.fovy, width, height};
}

} // namespace engine
