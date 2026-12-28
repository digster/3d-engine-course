// engine/include/engine/gfx/world_renderer.hpp — give it a world, and it draws it.
//
// Lesson 9.5. Lesson 5.12 wrote the first game against the public API and found that there was no
// way from an entity to the graphics card. This is it:
//
//     engine::world_renderer view;
//     if (!view.create(window())) { return false; }
//     view.set_sky({});
//     ...
//     view.draw(world, assets, settings);        // once a frame
//
// WHAT IT LOOKS FOR in the registry, all of it on entities with a `world_transform` (5.9):
//
//     renderable     a mesh and a material                          (5.12, 6.5, 6.19)
//     local_light    a lamp, placed and turned with its entity      (6.17b)
//     camera         and `active_camera` on one of them             (5.10)
//
// WHAT IT OWNS is everything else: the device, every shader and pipeline, what has been uploaded,
// the shadow maps, the frame graph. One object, so that there is one answer to "in which order
// do these die?" (6.18b found out what happens otherwise).
//
// WHAT IT DOES NOT DO: decide anything about the world. It reads components and writes none.
#pragma once

#include <engine/gfx/cascade.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/hdr.hpp>
#include <engine/gfx/bloom.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/overlay.hpp>
#include <engine/gfx/particles.hpp>
#include <engine/gfx/texture.hpp>

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <span>

namespace engine {

namespace ecs {
class registry;
}
class asset_store;
class debug_lines;
struct font_atlas;
class gpu_device;
class job_system;

/// What is decided once, because pipelines and targets are made for it.
struct world_renderer_config
{
    int samples = 4;                ///< for each pixel (6.14): 1, 2, 4 or 8, or what the card can do
    int shadow_resolution = 2048;   ///< of each cascade (6.9)
    int spot_shadows = 4;           ///< how many spots, and how many points, may cast one (6.17b).
    int point_shadows = 2;          ///< A point costs six passes; `create` refuses more than fit.
    Uint32 sparks = 0;              ///< room for this many particles (6.18b)
    int width = 1280;               ///< of the picture, when there is no window
    int height = 720;
    bool debug = false;             ///< the graphics driver's own checks (4.9)
};

/// What may change from one frame to the next.
struct frame_settings
{
    lighting sun;                       ///< `sun.ambient` counts only while there is no sky
    float sky_intensity = 1.0f;
    cascade_settings cascades{.count = 3, .lambda = 0.6f, .blend_fraction = 0.1f, .near_d = 0.1f, .far_d = 40.0f};
    shadow_settings shadows;
    tonemap_settings tone{.op = tonemap::aces};
    bloom_settings bloom{.enabled = true};
    bool specular_aa = true;            ///< 6.14's roughness filter
    bool culling = true;                ///< off, to see what it saves
    bool instancing = true;             ///< the same
};

/// What the last `draw` did. For a corner of the screen, and for tests.
struct frame_report
{
    int renderables = 0;    ///< entities with a mesh and a place
    int missing = 0;        ///< of which the mesh is gone
    int visible = 0;        ///< in front of the camera
    int draw_calls = 0;     ///< for the picture itself
    int shadow_calls = 0;   ///< and for all the shadow maps together
    int lamps = 0;
    int passes = 0;         ///< that the frame graph kept
    int uploads = 0;        ///< meshes and textures sent to the card this frame
    Uint32 triangles = 0;   ///< in the picture
    bool drawn = false;     ///< false when there was nothing to draw to: a minimised window
};

/// Draws an ECS world with everything from Module 6 in it. See the top of this file for how little it wants.
class world_renderer
{
public:
    world_renderer();
    ~world_renderer();
    world_renderer(const world_renderer&) = delete;
    world_renderer& operator=(const world_renderer&) = delete;

    /// Open the graphics card and make everything. `window` may be null: then it draws to a
    /// picture of `config.width` by `config.height`, for `read_back`.
    ///
    /// False if there is no card that will do, or the shaders were not found next to the
    /// program; the log says which. Nothing is left half made.
    [[nodiscard]] bool create(SDL_Window* window, const world_renderer_config& config = {});

    /// Wait for the card to finish, and release everything. The destructor does the same.
    void destroy();
    [[nodiscard]] bool valid() const;

    /// Show this sky, and light the world with it. Bakes 6.15's three maps on the CPU, which takes
    /// a good part of a second on one thread, so pass a job system if you have one (9.4).
    ///
    /// The sun is drawn and lights nothing. It is a light already, `frame_settings::sun`, and a
    /// sun that is also in the baked maps shines on everything twice, the second time in blotches.
    bool set_sky(const sky_settings& sky, job_system* jobs = nullptr);

    /// The same from any two pictures: the one to look at, and the one to be lit by.
    bool set_sky(const cube_map& shown, const cube_map& light, job_system* jobs = nullptr);

    /// The font for `hud`. Without one, `hud` draws nothing.
    bool set_font(const font_atlas& atlas);

    /// Draw the world through its active camera, and present it. `on_top` is called at the end of
    /// the last pass, over the finished picture, for whatever else wants to draw there: a debug
    /// interface, say. It must not begin a pass of its own. `lines` are drawn over the picture and
    /// under `hud`, and nothing hides them (Lesson 9.11).
    using draw_on_top = std::function<void(SDL_GPUCommandBuffer*, SDL_GPURenderPass*)>;
    frame_report draw(ecs::registry& world, const asset_store& assets, const frame_settings& settings,
                      const overlay_batch* hud = nullptr, const draw_on_top& on_top = {}, const debug_lines* lines = nullptr);

    /// Read the compiled shaders again and draw with those from now on. If one of them cannot be
    /// used everything stays as it was, and the log says why. The sparks begin anew. Lesson 9.9.
    bool reload_shaders();

    /// Let the sparks burn on for one step of the simulation, at the next `draw`. Call it from
    /// `on_fixed_step`. Needs `config.sparks`.
    void step_sparks(const emitter_settings& emitter, float h);

    /// The mesh or texture behind this handle has been written to. The next `draw` sends it again.
    void changed(mesh_handle h);
    void changed(texture_handle h);

    /// Something has been unloaded: give back what the card has of it.
    void forget_unloaded(const asset_store& assets);

    /// Copy the last picture drawn without a window. Waits for the card.
    [[nodiscard]] bool read_back(framebuffer& out);

    /// For those who need more than this: the editor's interface, a pass of your own.
    [[nodiscard]] const gpu_device& device() const;
    [[nodiscard]] SDL_GPUTextureFormat display_format() const;

    /// Write the next frame's passes to the log, with what each loads and stores (6.17).
    void log_next_frame();

    /// Draw the next frame one pass at a time, waiting for the card after each, and see
    /// `pass_costs` for how long each took. Slow, and only without a window. Lesson 9.6.
    void time_next_frame();

    struct pass_cost
    {
        const char* name = nullptr;
        float ms = 0.0f;
    };
    /// In the order they ran. The first is everything before the passes, and the second is an empty
    /// command buffer: smaller differences than that mean nothing.
    [[nodiscard]] std::span<const pass_cost> pass_costs() const;

private:
    struct state;
    std::unique_ptr<state> st_;
};

} // namespace engine
