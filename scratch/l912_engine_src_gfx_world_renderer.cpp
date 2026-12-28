// engine/src/gfx/world_renderer.cpp — Module 6, in one frame. Lesson 9.5.
//
// Read `draw` first: it is the frame, top to bottom. Gather what is in the world, decide what is
// worth drawing, write down the passes, and let the frame graph run them.
#include <engine/gfx/world_renderer.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/arena.hpp>
#include <engine/core/log.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/font.hpp>
#include <engine/gfx/frame_graph.hpp>
#include <engine/gfx/frustum.hpp>
#include <engine/gfx/gpu_assets.hpp>
#include <engine/gfx/gpu_lines.hpp>
#include <engine/gfx/gpu_overlay.hpp>
#include <engine/gfx/gpu_particles.hpp>
#include <engine/gfx/gpu_post.hpp>
#include <engine/gfx/gpu_scene.hpp>
#include <engine/gfx/gpu_shadow.hpp>
#include <engine/gfx/gpu_skybox.hpp>
#include <engine/gfx/instancing.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/transform.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace engine {

namespace {

constexpr int k_max_spark_steps = 8;     // simulation steps in one frame: `max_steps_per_frame`
constexpr int k_max_lamps = 64;

/// The frame graph has room for so many passes (6.17). What is not a shadow needs at most: the
/// sparks' steps and two more, the scene, bloom down and up, and the end. The rest is for shadows.
constexpr int k_other_passes = k_max_spark_steps + 2 + 1 + (2 * k_max_bloom_levels - 1) + 1;
constexpr int k_max_shadow_passes = k_max_fg_passes - k_other_passes;

/// Everything `create` needs from disk and nothing needs afterwards: a pipeline keeps what it
/// wants of a shader (4.4). So this lives as long as `create` does.
struct shader_set
{
    gpu_shader scene, scene_instanced, surface;
    gpu_shader shadow_vs, shadow_fs;
    gpu_shader sky_vs, sky_fs;
    gpu_shader screen, tonemap, bright, down, up;
    gpu_shader spark_vs, spark_fs;
    gpu_shader overlay_vs, overlay_fs;
    gpu_shader lines_vs, lines_fs;

    [[nodiscard]] bool load(const gpu_device& dev, bool sparks);
};

struct shader_file
{
    gpu_shader shader_set::*member;
    const char* name;
    shader_stage stage;
};

constexpr shader_file k_shader_files[] = {
    {&shader_set::scene, "scene.vert", shader_stage::vertex},
    {&shader_set::scene_instanced, "scene_instanced.vert", shader_stage::vertex},
    {&shader_set::surface, "scene.frag", shader_stage::fragment},
    {&shader_set::shadow_vs, "shadow.vert", shader_stage::vertex},
    {&shader_set::shadow_fs, "shadow.frag", shader_stage::fragment},
    {&shader_set::sky_vs, "skybox.vert", shader_stage::vertex},
    {&shader_set::sky_fs, "skybox.frag", shader_stage::fragment},
    {&shader_set::screen, "fullscreen.vert", shader_stage::vertex},
    {&shader_set::tonemap, "tonemap.frag", shader_stage::fragment},
    {&shader_set::bright, "bloom_bright.frag", shader_stage::fragment},
    {&shader_set::down, "bloom_down.frag", shader_stage::fragment},
    {&shader_set::up, "bloom_up.frag", shader_stage::fragment},
    {&shader_set::overlay_vs, "overlay.vert", shader_stage::vertex},
    {&shader_set::overlay_fs, "overlay.frag", shader_stage::fragment},
    {&shader_set::lines_vs, "lines.vert", shader_stage::vertex},
    {&shader_set::lines_fs, "lines.frag", shader_stage::fragment},
    {&shader_set::spark_vs, "particle.vert", shader_stage::vertex},
    {&shader_set::spark_fs, "particle.frag", shader_stage::fragment},
};
constexpr std::size_t k_spark_files = 2;   // the last ones, and not everybody has sparks

/// What each of them reads: so many textures, so many buffers.
using shader_needs = std::array<shader_resources, std::size(k_shader_files)>;

bool shader_set::load(const gpu_device& dev, bool sparks)
{
    const std::span<const shader_file> wanted(k_shader_files, std::size(k_shader_files) - (sparks ? 0 : k_spark_files));
    return std::all_of(wanted.begin(), wanted.end(), [&](const shader_file& f) { return (this->*f.member).load(dev, f.name, f.stage); });
}

/// The most samples a pixel may have, up to what was asked for (6.14).
SDL_GPUSampleCount samples_for(const gpu_device& dev, SDL_GPUTextureFormat depth, int asked)
{
    SDL_GPUSampleCount best = SDL_GPU_SAMPLECOUNT_1;
    constexpr std::array<std::pair<int, SDL_GPUSampleCount>, 3> k_counts{
        {{2, SDL_GPU_SAMPLECOUNT_2}, {4, SDL_GPU_SAMPLECOUNT_4}, {8, SDL_GPU_SAMPLECOUNT_8}}};
    for (const auto& [n, count] : k_counts)
    {
        if (n <= asked && SDL_GPUTextureSupportsSampleCount(dev.handle(), k_hdr_format, count)
            && SDL_GPUTextureSupportsSampleCount(dev.handle(), depth, count))
        {
            best = count;
        }
    }
    return best;
}

/// The card is reached through SDL's video, which a program without a window may not have started.
/// SDL counts how often it was asked for, so this is harmless if it has.
struct video_subsystem
{
    bool started = SDL_InitSubSystem(SDL_INIT_VIDEO) || without_a_screen();
    video_subsystem() = default;
    /// A picture can be made where there is no screen: on a server, or in a container. SDL has a driver
    /// for that and does not take it unasked. (Lesson 9.12. A program with a window has started
    /// the video before, or stopped, and never comes here.)
    [[nodiscard]] static bool without_a_screen()
    {
        return SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen") && SDL_InitSubSystem(SDL_INIT_VIDEO);
    }
    ~video_subsystem()
    {
        if (started) { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
    }
    video_subsystem(const video_subsystem&) = delete;
    video_subsystem& operator=(const video_subsystem&) = delete;
};

/// Is this placement a mirror? Then every triangle has turned its back to front, and culling
/// back faces would remove the ones we want (3.4).
bool mirrors(const mat4& m) { return dot(cross(xyz(m.c0), xyz(m.c1)), xyz(m.c2)) < 0.0f; }

} // namespace

/// Everything that is made from shaders. It is made as a whole, so that it can be made again while
/// the old one still draws (Lesson 9.9).
struct shader_programs
{
    gpu_scene_renderer surfaces;
    gpu_shadow_map cascades;
    gpu_local_shadows lamp_shadows;
    gpu_instanced_depth depth_batches;
    gpu_skybox sky;
    gpu_bloom bloom;
    gpu_tonemap_pass tonemap;
    gpu_overlay overlay;
    gpu_lines lines;
    gpu_particles sparks;
};

struct world_renderer::state
{
    // ---- What lives as long as the renderer. Members are destroyed from the last to the first, so
    //      the device goes after everything that was made with it, and SDL's video after the device.
    //      There is no list to forget something in: only this order, and it is the order in which
    //      the things depend on each other.
    video_subsystem video;
    gpu_device device;
    world_renderer_config config;
    SDL_GPUTextureFormat display_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUTextureFormat depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUTextureFormat shadow_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;

    gpu_assets assets;
    std::unique_ptr<shader_programs> programs;
    std::optional<shader_needs> needs;   ///< of the first shaders. What we bind was written for those.
    font_atlas font;                ///< for the overlay, if that is made again
    gpu_sampler surface_sampler;
    gpu_sampler sky_sampler;
    gpu_sampler lut_sampler;
    gpu_stream_buffer lamps_buffer;
    gpu_stream_buffer instances_buffer;
    gpu_texture picture;            ///< what is drawn to when there is no window
    gpu_texture sky_cube, irradiance, prefiltered, brdf;
    int prefilter_levels = 0;
    frame_graph graph;
    bool log_graph = false;
    bool time_graph = false;
    std::vector<frame_graph::pass_time> times;
    std::vector<pass_cost> costs;
    SDL_GPUFence* last_frame = nullptr;   ///< of a picture, which no screen makes us wait for

    // ---- What a frame is made of. Kept between frames for the memory only (3.10).
    arena scratch;                              ///< and what is needed for part of one (9.7)
    std::vector<gpu_draw_item> items;
    std::vector<aabb> bounds;
    std::vector<int> visible;
    std::vector<int> solid;                     ///< indices of visible things that may be batched
    std::vector<int> by_mesh;                   ///< everything that casts a shadow, sorted
    std::vector<gpu_draw_item> single;          ///< opaque, and cannot be
    std::vector<gpu_draw_item> glass;           ///< blended, furthest first
    std::vector<std::pair<float, int>> by_depth;
    std::vector<gpu_instance> instances;
    std::vector<instance_batch> batches;
    std::vector<local_light> lamps;
    std::array<gpu_local_light, k_max_lamps> lamp_records{};
    int lamp_count = 0;

    emission_clock spark_clock;
    emitter_settings emitter;
    std::array<step_uniforms, k_max_spark_steps> spark_steps{};
    int spark_step_count = 0;
    particle_draw_uniforms spark_look;

    // ---- What the passes read, while the graph runs. A pass is a function and a pointer (6.17),
    //      and the pointer is always `this`, or a shadow_pass that points back here.
    struct shadow_pass
    {
        const state* st = nullptr;
        int lamp_job = -1;          ///< an index into `lamp_shadows`' jobs, or -1 for a cascade
        light_camera cam;
        std::vector<depth_batch> casters;   ///< their placements are in `instances`, after the scene's
    };
    std::array<shadow_pass, k_max_shadow_passes> shadow_passes;
    struct bloom_pass
    {
        const state* st = nullptr;
        bloom_stage stage = bloom_stage::bright;
        fg_texture source;
        Uint32 width = 0;
        Uint32 height = 0;
    };
    std::array<bloom_pass, 2 * k_max_bloom_levels> bloom_passes;
    struct spark_pass
    {
        const state* st = nullptr;
        int step = 0;
    };
    std::array<spark_pass, k_max_spark_steps> spark_passes;

    frame_settings settings;
    frame_report report;
    mat4 world_from_camera;
    ecs::camera lens;
    float aspect = 1.0f;
    float picture_width = 0.0f;
    float picture_height = 0.0f;
    camera_uniforms camera;
    scene_light_uniforms light;
    cascade_uniforms cascade_data;
    fg_texture cascade_maps, spot_maps, point_maps, scene_colour, bloom_result;
    fg_buffer spark_state, spark_alive;
    const overlay_batch* hud = nullptr;
    const draw_on_top* on_top = nullptr;

    [[nodiscard]] bool create(SDL_Window* window, const world_renderer_config& c);
    [[nodiscard]] std::unique_ptr<shader_programs> make_programs();
    ~state();
    void wait_for_last_frame();

    void gather(SDL_GPUCommandBuffer* cb, ecs::registry& world, const asset_store& store);
    void choose();
    int fit_shadows();
    void send_instances(SDL_GPUCommandBuffer* cb);
    void declare(SDL_GPUTexture* target, Uint32 width, Uint32 height, int shadow_count);

    static void run_shadow(const fg_pass_context& ctx, void* user);
    static void run_scene(const fg_pass_context& ctx, void* user);
    static void run_bloom(const fg_pass_context& ctx, void* user);
    static void run_finish(const fg_pass_context& ctx, void* user);
};

// ---- Making it, and ending it ---------------------------------------------------------------

world_renderer::world_renderer() = default;
world_renderer::~world_renderer() { destroy(); }
bool world_renderer::valid() const { return st_ != nullptr; }
const gpu_device& world_renderer::device() const { return st_->device; }
SDL_GPUTextureFormat world_renderer::display_format() const { return st_->display_format; }
void world_renderer::log_next_frame() { st_->log_graph = true; }
void world_renderer::time_next_frame() { st_->time_graph = st_->device.window() == nullptr; }
std::span<const world_renderer::pass_cost> world_renderer::pass_costs() const { return st_->costs; }

bool world_renderer::create(SDL_Window* window, const world_renderer_config& config)
{
    ENGINE_ZONE("world_renderer::create");
    destroy();
    st_ = std::make_unique<state>();
    if (!st_->create(window, config)) { destroy(); }
    return st_ != nullptr;
}

void world_renderer::destroy() { st_.reset(); }

world_renderer::state::~state()
{
    if (!device.valid()) { return; }
    wait_for_last_frame();
    // The card may still be drawing with the members, which are about to go.
    SDL_WaitForGPUIdle(device.handle());
}

/// All of them or none. What is wrong has been logged by whoever noticed it.
std::unique_ptr<shader_programs> world_renderer::state::make_programs()
{
    ENGINE_ZONE("make shader programs");
    shader_set shaders;
    if (!shaders.load(device, config.sparks > 0))
    {
        ENGINE_LOG_ERROR(log_gpu, "world_renderer: a shader is missing or cannot be used. They belong in `shaders/` beside the program (4.3)");
        return nullptr;
    }

    // A shader that reads another texture than the one before compiles, and the card takes it. But
    // the lines that bind the textures are in this program, and they are as they were (9.9).
    shader_needs now;
    for (std::size_t i = 0; i < now.size(); ++i)
    {
        now[i] = (shaders.*k_shader_files[i].member).resources();
        if (needs && !(now[i] == (*needs)[i]))
        {
            const shader_resources& was = (*needs)[i];
            ENGINE_LOG_ERROR(log_gpu, "world_renderer: %s reads %u textures and %u buffers now, and the program gives it %u and %u. That needs a change in C++, and a new start",
                             k_shader_files[i].name, now[i].samplers + now[i].storage_textures, now[i].uniform_buffers + now[i].storage_buffers,
                             was.samplers + was.storage_textures, was.uniform_buffers + was.storage_buffers);
            return nullptr;
        }
    }

    auto p = std::make_unique<shader_programs>();
    const bool made = p->surfaces.create(device, shaders.scene.handle(), shaders.surface.handle(), depth_format, k_hdr_format, samples, shaders.scene_instanced.handle())
                   && p->cascades.create(device, shaders.shadow_vs.handle(), shaders.shadow_fs.handle(), config.shadow_resolution, shadow_format, k_max_cascades)
                   && p->depth_batches.create(device, shaders.scene_instanced.handle(), shaders.shadow_fs.handle(), shadow_format)
                   && p->lamp_shadows.create(device, shaders.shadow_vs.handle(), shaders.shadow_fs.handle(), shadow_format, {}, config.spot_shadows, config.point_shadows)
                   && p->sky.create(device, shaders.sky_vs.handle(), shaders.sky_fs.handle(), k_hdr_format, depth_format, samples)
                   && p->bloom.create(device, shaders.screen.handle(), shaders.bright.handle(), shaders.down.handle(), shaders.up.handle())
                   && p->tonemap.create(device, shaders.screen.handle(), shaders.tonemap.handle(), display_format)
                   && p->overlay.create(device, shaders.overlay_vs.handle(), shaders.overlay_fs.handle(), display_format)
                   && p->lines.create(device, shaders.lines_vs.handle(), shaders.lines_fs.handle(), display_format)
                   && (config.sparks == 0 || p->sparks.create(device, config.sparks, shaders.spark_vs.handle(), shaders.spark_fs.handle(), k_hdr_format, depth_format, samples));
    if (!made) { return nullptr; }
    needs = now;
    return p;
}

bool world_renderer::state::create(SDL_Window* window, const world_renderer_config& c)
{
    config = c;
    // Said here, once, and not in the frame in which the last lamp is lit.
    if (const int asked = k_max_cascades + c.spot_shadows + k_cube_faces * c.point_shadows; asked > k_max_shadow_passes)
    {
        ENGINE_LOG_ERROR(log_gpu, "world_renderer: %d spot and %d point shadows need up to %d passes, and there is room for %d",
                         c.spot_shadows, c.point_shadows, asked, k_max_shadow_passes);
        return false;
    }
    if (!device.create(window, c.debug).ok()) { return false; }   // it has said why

    constexpr SDL_GPUTextureFormat k_depths[] = {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM, SDL_GPU_TEXTUREFORMAT_D16_UNORM};
    depth_format = supported_depth_format(device, k_depths, 3);
    shadow_format = supported_shadow_format(device, k_depths, 3);
    samples = samples_for(device, depth_format, c.samples);
    display_format = window != nullptr ? device.report().swapchain_format : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    assets.create(device);
    programs = make_programs();
    const bool made = programs != nullptr
                   && surface_sampler.create(device, filter::linear, address_mode::repeat, "surfaces", filter::linear, 8)
                   && sky_sampler.create(device, filter::linear, address_mode::clamp_to_edge, "sky", filter::linear)
                   && lut_sampler.create(device, filter::linear, address_mode::clamp_to_edge, "brdf table")
                   && lamps_buffer.create(device, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, k_max_lamps * static_cast<Uint32>(sizeof(gpu_local_light)), "lamps")
                   && (window != nullptr
                       || picture.create_colour_target(device, display_format, static_cast<Uint32>(c.width), static_cast<Uint32>(c.height), "picture"));
    if (!made) { ENGINE_LOG_ERROR(log_gpu, "world_renderer: not everything could be made; see above"); }
    return made;
}

/// A window's swapchain has two or three pictures, and when all are taken, asking for the next
/// one waits. That is the only thing that keeps a program from queueing frames faster than the
/// card can draw them, each with its own copies of everything that `cycle` renews (4.6). Without
/// a window we have to wait for ourselves.
void world_renderer::state::wait_for_last_frame()
{
    if (last_frame == nullptr) { return; }
    ENGINE_ZONE("wait for the card");
    (void)SDL_WaitForGPUFences(device.handle(), true, &last_frame, 1);
    SDL_ReleaseGPUFence(device.handle(), last_frame);
    last_frame = nullptr;
}

bool world_renderer::set_sky(const sky_settings& sky, job_system* jobs)
{
    sky_settings no_sun = sky;
    no_sun.sun_radiance = {0.0f, 0.0f, 0.0f};
    return set_sky(make_sky_environment(256, sky), make_sky_environment(64, no_sun), jobs);
}

bool world_renderer::set_sky(const cube_map& shown, const cube_map& light, job_system* jobs)
{
    ENGINE_ZONE("world_renderer::set_sky");
    const environment env = bake_environment(light, 32, 6, 64, jobs);
    if (!shown.valid() || !env.valid()) { return false; }

    image_data table;   // two numbers for each texel, in red and green (6.15)
    table.width = env.brdf_lut.width();
    table.height = env.brdf_lut.height();
    table.source_channels = 4;
    for (const Uint32 t : env.brdf_lut.texels())
    {
        for (const int shift : {16, 8, 0, 24}) { table.pixels.push_back(static_cast<std::uint8_t>(t >> shift)); }
    }

    SDL_GPUCommandBuffer* const cb = SDL_AcquireGPUCommandBuffer(st_->device.handle());
    if (cb == nullptr) { return false; }
    const bool ok = st_->sky_cube.create_cube(st_->device, cb, shown, k_hdr_format, "sky")
                 && st_->irradiance.create_cube(st_->device, cb, env.irradiance, k_hdr_format, "irradiance")
                 && st_->prefiltered.create_cube(st_->device, cb, env.prefiltered, k_hdr_format, "prefiltered sky")
                 && st_->brdf.create_sampled(st_->device, cb, table, false, "brdf table");
    st_->prefilter_levels = env.prefiltered.levels();
    return SDL_SubmitGPUCommandBuffer(cb) && ok;
}

bool world_renderer::set_font(const font_atlas& atlas)
{
    if (&atlas != &st_->font) { st_->font = atlas; }
    SDL_GPUCommandBuffer* const cb = SDL_AcquireGPUCommandBuffer(st_->device.handle());
    if (cb == nullptr) { return false; }
    const bool ok = st_->programs->overlay.set_font(st_->device, cb, atlas);
    return SDL_SubmitGPUCommandBuffer(cb) && ok;
}

bool world_renderer::reload_shaders()
{
    ENGINE_ZONE("world_renderer::reload_shaders");
    // The new ones first. If one of them does not work we have lost nothing, and the picture stays.
    std::unique_ptr<shader_programs> fresh = st_->make_programs();
    if (fresh == nullptr) { return false; }

    // The card may be busy with a frame that uses the old ones. SDL knows, and lets go of them only
    // when it has finished: "release" means that WE will not use them again.
    st_->programs = std::move(fresh);
    return !st_->font.valid() || set_font(st_->font);
}

void world_renderer::changed(mesh_handle h) { st_->assets.changed(h); }
void world_renderer::changed(texture_handle h) { st_->assets.changed(h); }
void world_renderer::forget_unloaded(const asset_store& store) { st_->assets.forget_unloaded(store.meshes(), store.textures()); }

void world_renderer::step_sparks(const emitter_settings& emitter, float h)
{
    if (!st_->programs->sparks.valid() || st_->spark_step_count >= k_max_spark_steps) { return; }
    const Uint32 room = st_->programs->sparks.capacity();
    const emission_window born = st_->spark_clock.advance(emitter.rate, h, room);
    st_->spark_steps[static_cast<std::size_t>(st_->spark_step_count++)] = make_step_uniforms(emitter, born, h, room);
}

// ---- The frame -------------------------------------------------------------------------------

frame_report world_renderer::draw(ecs::registry& world, const asset_store& assets, const frame_settings& settings,
                                  const overlay_batch* hud, const draw_on_top& on_top, const debug_lines* lines)
{
    ENGINE_ZONE("world_renderer::draw");
    state& s = *st_;
    s.report = {};
    s.scratch.reset();
    s.assets.reset_uploads();

    const ecs::entity eye = ecs::find_active_camera(world);
    const auto* const place = world.get<ecs::world_transform>(eye);
    const auto* const lens = world.get<ecs::camera>(eye);
    if (place == nullptr || lens == nullptr)
    {
        ENGINE_LOG_WARN(log_gfx, "world_renderer: no active camera with a place in the world; nothing was drawn");
        return s.report;
    }

    s.wait_for_last_frame();
    SDL_GPUCommandBuffer* const cb = SDL_AcquireGPUCommandBuffer(s.device.handle());
    if (cb == nullptr) { return s.report; }

    SDL_GPUTexture* target = s.picture.handle();
    Uint32 width = static_cast<Uint32>(s.config.width);
    Uint32 height = static_cast<Uint32>(s.config.height);
    if (s.device.window() != nullptr
        && (!SDL_WaitAndAcquireGPUSwapchainTexture(cb, s.device.window(), &target, &width, &height) || target == nullptr))
    {
        (void)SDL_SubmitGPUCommandBuffer(cb);   // minimised, probably. The buffer must be handed back even so (4.4)
        return s.report;
    }

    s.settings = settings;
    s.world_from_camera = place->matrix;
    s.lens = *lens;
    s.aspect = static_cast<float>(width) / static_cast<float>(height);
    s.camera.clip_from_world = ecs::projection_of(*lens, s.aspect) * ecs::view_from_camera(*place);
    s.on_top = on_top ? &on_top : nullptr;

    s.gather(cb, world, assets);
    s.choose();
    const int shadows = s.fit_shadows();
    s.send_instances(cb);
    s.programs->lines.upload(cb, lines != nullptr ? lines->lines() : std::span<const debug_line>{});
    s.picture_width = static_cast<float>(width);
    s.picture_height = static_cast<float>(height);
    s.hud = hud != nullptr && s.programs->overlay.upload(cb, *hud) ? hud : nullptr;
    if (s.lamp_count > 0)
    {
        (void)s.lamps_buffer.write(cb, s.lamp_records.data(), static_cast<Uint32>(s.lamp_count) * static_cast<Uint32>(sizeof(gpu_local_light)));
    }

    s.declare(target, width, height, shadows);
    if (s.graph.compile(s.device))
    {
        if (s.log_graph)
        {
            // Somebody asked, so it is said, whatever the category is set to (5.2).
            const SDL_LogPriority usual = SDL_GetLogPriority(log_gpu);
            SDL_SetLogPriority(log_gpu, SDL_LOG_PRIORITY_INFO);
            dump_frame_graph(s.graph);
            SDL_SetLogPriority(log_gpu, usual);
            s.log_graph = false;
        }
        s.report.passes = s.graph.live_pass_count();
        s.report.drawn = true;
        if (s.time_graph)
        {
            // Every pass its own command buffer, and `cb` went with the first of them.
            s.time_graph = false;
            s.costs.clear();
            const bool timed = s.graph.execute_one_by_one(s.device, cb, s.times);
            for (const frame_graph::pass_time& t : s.times) { s.costs.push_back({t.name, static_cast<float>(t.ns) * 1.0e-6f}); }
            s.spark_step_count = 0;
            s.report.uploads = s.assets.uploads();
            s.report.drawn = timed;
            return s.report;
        }
        ENGINE_ZONE("record");
        s.graph.execute(cb);
    }
    s.spark_step_count = 0;
    s.report.uploads = s.assets.uploads();
    if (s.device.window() != nullptr) { (void)SDL_SubmitGPUCommandBuffer(cb); }
    else { s.last_frame = SDL_SubmitGPUCommandBufferAndAcquireFence(cb); }
    return s.report;
}

/// Every entity with a mesh and a place becomes a draw item, and every lamp a light. This is the
/// seven hundred lines that 5.12 found inside the sandbox.
void world_renderer::state::gather(SDL_GPUCommandBuffer* cb, ecs::registry& world, const asset_store& store)
{
    ENGINE_ZONE("gather");
    items.clear();
    bounds.clear();
    lamps.clear();

    world.view<ecs::world_transform, renderable>().each([&](const ecs::world_transform& w, const renderable& r) {
        ++report.renderables;
        const gpu_mesh* const mesh = assets.mesh(cb, store.meshes(), r.mesh);
        if (mesh == nullptr)
        {
            ++report.missing;
            return;
        }
        // The matrix as it is. The software path takes it apart into a transform and may lose a
        // shear on the way (5.12 §8.2); the card never asked for the parts.
        gpu_draw_item item;
        item.mesh = mesh;
        item.world_from_model = w.matrix;
        item.normal_from_model = normal_matrix(w.matrix);
        item.material = uniforms_of(r.mat, settings.specular_aa);
        item.texture = assets.texture(cb, store.textures(), r.mat.albedo_map);
        item.normal_map = assets.texture(cb, store.textures(), r.mat.normal_map);
        item.maps = {.metallic_roughness = assets.texture(cb, store.textures(), r.mat.metallic_roughness_map),
                     .occlusion = assets.texture(cb, store.textures(), r.mat.occlusion_map),
                     .emissive = assets.texture(cb, store.textures(), r.mat.emissive_map)};
        // A map that is not there must not be read: what would be bound in its place is white.
        if (item.texture == nullptr) { item.material.textured = 0.0f; }
        if (item.normal_map == nullptr) { item.material.normal_mapped = 0.0f; }
        item.style = r.closed && !mirrors(w.matrix) ? surface_style::solid : surface_style::two_sided;
        item.blend = r.mat.needs_sorting() ? blend_style::alpha : blend_style::opaque;
        items.push_back(item);
        bounds.push_back(transformed(assets.bounds(r.mesh), w.matrix));
    });

    // A lamp hangs in its entity's own space: put it where the entity is, and turn it with it.
    world.view<ecs::world_transform, local_light>().each([&](const ecs::world_transform& w, const local_light& l) {
        if (lamps.size() >= static_cast<std::size_t>(k_max_lamps)) { return; }
        local_light placed = l;
        placed.position = xyz(w.matrix * point(l.position));
        placed.direction = normalised_or(linear_of(w.matrix) * l.direction, l.direction);
        lamps.push_back(placed);
    });
    report.lamps = static_cast<int>(lamps.size());
}

/// What the camera sees, and in which of three ways to draw it: many at once, one by one, or one
/// by one from the back.
void world_renderer::state::choose()
{
    ENGINE_ZONE("choose");
    visible.resize(items.size());
    if (settings.culling)
    {
        visible.resize(static_cast<std::size_t>(cull_visible(frustum_of(camera.clip_from_world), bounds, visible)));
    }
    else
    {
        for (std::size_t i = 0; i < items.size(); ++i) { visible[i] = static_cast<int>(i); }
    }
    report.visible = static_cast<int>(visible.size());

    solid.clear();
    single.clear();
    glass.clear();
    by_depth.clear();
    const vec3 eye = xyz(world_from_camera.c3);
    const vec3 forward = -xyz(world_from_camera.c2);
    for (const int i : visible)
    {
        const gpu_draw_item& item = items[static_cast<std::size_t>(i)];
        if (item.blend != blend_style::opaque)
        {
            const aabb& box = bounds[static_cast<std::size_t>(i)];
            by_depth.emplace_back(dot((box.min + box.max) * 0.5f - eye, forward), i);
        }
        else if (settings.instancing && item.style == surface_style::solid) { solid.push_back(i); }
        else { single.push_back(item); }
    }
    // Furthest first (6.11). Stable, so that two panes at one distance do not take turns.
    std::stable_sort(by_depth.begin(), by_depth.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [depth, i] : by_depth) { glass.push_back(items[static_cast<std::size_t>(i)]); }

    batch_instances(items, solid, instances, batches, nullptr, &scratch);
}

/// The placements of everything that is drawn many at a time, for the scene and for every shadow
/// map, in one buffer that is written once (9.5 found out what happens to one that is not).
void world_renderer::state::send_instances(SDL_GPUCommandBuffer* cb)
{
    if (instances.empty()) { return; }
    const Uint32 bytes = static_cast<Uint32>(instances.size() * sizeof(gpu_instance));
    if (instances_buffer.size() < bytes)
    {
        // Twice what is needed, so that a world that grows does not do this every frame.
        instances_buffer.destroy();
        (void)instances_buffer.create(device, SDL_GPU_BUFFERUSAGE_VERTEX, 2u * bytes, "instances");
    }
    if (!instances_buffer.write(cb, instances.data(), bytes)) { batches.clear(); }
}

/// Where every shadow map looks from, and what it can see. Returns how many passes that is.
int world_renderer::state::fit_shadows()
{
    ENGINE_ZONE("fit shadows");
    light = {};
    light.to_light = settings.sun.key.to_light();
    light.key = vec3{settings.sun.key.colour.r, settings.sun.key.colour.g, settings.sun.key.colour.b} * settings.sun.key.irradiance;
    light.ambient = vec3{settings.sun.ambient.r, settings.sun.ambient.g, settings.sun.ambient.b};
    light.eye_world = xyz(world_from_camera.c3);
    light.spec_model = static_cast<float>(specular_model::cook_torrance);
    if (sky_cube.valid())
    {
        light.ibl_intensity = settings.sky_intensity;
        light.ibl_max_level = static_cast<float>(prefilter_levels - 1);
    }

    // Glass casts no shadow here. Everything else, with the same meshes side by side: a shadow
    // map sees no materials, so a run of one mesh is one draw (9.6).
    aabb casters;
    by_mesh.clear();
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        if (items[i].blend != blend_style::opaque) { continue; }
        casters.expand(bounds[i]);
        by_mesh.push_back(static_cast<int>(i));
    }
    std::sort(by_mesh.begin(), by_mesh.end(), [&](int a, int b) {
        return std::less<const gpu_mesh*>{}(items[static_cast<std::size_t>(a)].mesh, items[static_cast<std::size_t>(b)].mesh);
    });

    int n = 0;
    const auto add = [&](const light_camera& cam, int lamp_job) {
        if (n >= k_max_shadow_passes) { return; }
        shadow_pass& p = shadow_passes[static_cast<std::size_t>(n)];
        p.st = this;
        p.lamp_job = lamp_job;
        p.cam = cam;
        p.casters.clear();
        // What the light cannot see casts no shadow, and the light's frustum was fitted to include
        // whatever stands between it and the slice (6.9).
        const frustum f = frustum_of(cam.clip_from_world);
        for (const int index : by_mesh)
        {
            const std::size_t i = static_cast<std::size_t>(index);
            if (settings.culling && !intersects(f, bounds[i])) { continue; }
            if (p.casters.empty() || p.casters.back().mesh != items[i].mesh || !settings.instancing)
            {
                p.casters.push_back({items[i].mesh, static_cast<int>(instances.size()), 0});
            }
            instances.push_back(instance_of(items[i].world_from_model, items[i].normal_from_model));
            ++p.casters.back().count;
        }
        report.shadow_calls += static_cast<int>(p.casters.size());
        ++n;
    };

    if (!casters.empty() && settings.shadows.strength > 0.0f)
    {
        const cascade_fit fit = fit_cascades(settings.cascades, settings.sun.key,
                                             {.world_from_view = world_from_camera, .fovy_radians = lens.fovy, .aspect = aspect},
                                             casters, config.shadow_resolution);
        gpu_shadow_map::fill_uniforms(light, fit.cams[0], settings.shadows, config.shadow_resolution);
        gpu_shadow_map::fill_cascade_uniforms(cascade_data, fit, -xyz(world_from_camera.c2));
        for (int i = 0; i < fit.count; ++i) { add(fit.cams[i], -1); }
    }

    lamp_count = programs->lamp_shadows.prepare(lamps, lamp_records);
    light.local_light_count = static_cast<float>(lamp_count);
    for (int j = 0; j < programs->lamp_shadows.job_count(); ++j) { add(programs->lamp_shadows.job(j).cam, j); }
    return n;
}

/// The frame, as a list of passes and what each reads and writes. The graph works out the order,
/// the loads and the stores, and which memory can be used twice (6.17).
void world_renderer::state::declare(SDL_GPUTexture* target, Uint32 width, Uint32 height, int shadow_count)
{
    ENGINE_ZONE("declare");
    graph.reset();

    // ---- Shadows: a layer of an array, or a face of a cube, for each
    const auto depth_array = [&](int size, int layers, SDL_GPUTextureFormat format) {
        return fg_texture_desc{.width = static_cast<Uint32>(size), .height = static_cast<Uint32>(size), .format = format, .layers = static_cast<Uint32>(layers), .array = true, .depth = true};
    };
    cascade_maps = graph.import("cascades", programs->cascades.texture(), depth_array(programs->cascades.resolution(), programs->cascades.layers(), programs->cascades.format()));
    spot_maps = graph.import("spot shadows", programs->lamp_shadows.spot_texture(),
                             depth_array(programs->lamp_shadows.settings().spot_resolution, programs->lamp_shadows.max_spots(), programs->lamp_shadows.format()));
    point_maps = graph.import("point shadows", programs->lamp_shadows.point_texture(),
                              depth_array(programs->lamp_shadows.settings().point_resolution, 6 * programs->lamp_shadows.max_points(), programs->lamp_shadows.format()));
    for (int i = 0; i < shadow_count; ++i)
    {
        shadow_pass& p = shadow_passes[static_cast<std::size_t>(i)];
        if (p.lamp_job < 0)
        {
            const int pass = graph.add_pass("cascade", run_shadow, &p);
            cascade_maps = graph.clear_depth(pass, cascade_maps, 1.0f, static_cast<Uint32>(i));
            continue;
        }
        const local_shadow_job& job = programs->lamp_shadows.job(p.lamp_job);
        const bool spot = job.kind == local_light_kind::spot;
        const int pass = graph.add_pass(spot ? "spot shadow" : "point shadow", run_shadow, &p);
        fg_texture& maps = spot ? spot_maps : point_maps;
        maps = graph.clear_depth(pass, maps, 1.0f, job.layer);
    }

    // ---- Sparks: compute, and only when there are any (6.18b)
    fg_buffer args;
    if (programs->sparks.valid())
    {
        spark_state = graph.import_buffer("spark state", programs->sparks.state(), programs->sparks.state_bytes());
        spark_alive = graph.import_buffer("spark list", programs->sparks.alive(), programs->sparks.capacity() * 4u);
        args = graph.import_buffer("spark count", programs->sparks.args(), 16u);
        for (int k = 0; k < spark_step_count; ++k)
        {
            spark_passes[static_cast<std::size_t>(k)] = {this, k};
            const int pass = graph.add_compute_pass("step sparks", [](const fg_pass_context& ctx, void* user) {
                const auto& p = *static_cast<const spark_pass*>(user);
                p.st->programs->sparks.record_step(ctx.cb, ctx.compute, p.st->spark_steps[static_cast<std::size_t>(p.step)]); }, &spark_passes[static_cast<std::size_t>(k)]);
            spark_state = graph.keep_buffer(pass, spark_state, 0);
        }
        const int clear = graph.add_compute_pass("clear spark count", [](const fg_pass_context& ctx, void* user) { static_cast<const state*>(user)->programs->sparks.record_clear(ctx.compute); }, this);
        args = graph.write_buffer(clear, args, 0);
        const int compact = graph.add_compute_pass("list living sparks", [](const fg_pass_context& ctx, void* user) {
            const auto& s = *static_cast<const state*>(user);
            s.programs->sparks.record_compact(ctx.cb, ctx.compute, ctx.buffer(s.spark_state)); }, this);
        graph.read_buffer(compact, spark_state);
        args = graph.keep_buffer(compact, args, 0);
        spark_alive = graph.write_buffer(compact, spark_alive, 1);
    }

    // ---- The scene, in light, with as many samples as we have
    fg_texture_desc colour{.width = width, .height = height, .format = k_hdr_format};
    fg_texture_desc depth{.width = width, .height = height, .format = depth_format, .samples = samples, .depth = true, .sampled = false};
    const SDL_FColor background{settings.sun.ambient.r, settings.sun.ambient.g, settings.sun.ambient.b, 1.0f};
    const int scene = graph.add_pass("scene", run_scene, this);
    graph.sample(scene, cascade_maps);
    graph.sample(scene, spot_maps);
    graph.sample(scene, point_maps);
    if (programs->sparks.valid())
    {
        graph.read_buffer(scene, spark_state);
        graph.read_buffer(scene, spark_alive);
        graph.read_buffer(scene, args);
    }
    scene_colour = graph.create("scene", colour);
    if (samples == SDL_GPU_SAMPLECOUNT_1) { scene_colour = graph.clear(scene, scene_colour, background); }
    else
    {
        fg_texture_desc many = colour;
        many.samples = samples;
        many.sampled = false;
        const fg_texture drawn = graph.clear(scene, graph.create("scene, every sample", many), background);
        scene_colour = graph.resolve(scene, drawn, scene_colour);
    }
    (void)graph.clear_depth(scene, graph.create("depth", depth), 1.0f);

    // ---- Bloom: down the pyramid, and up again (6.13)
    bloom_result = {};
    if (settings.bloom.enabled)
    {
        const int levels = std::clamp(settings.bloom.levels, 1, k_max_bloom_levels);
        std::array<fg_texture, k_max_bloom_levels> level;
        std::array<std::pair<Uint32, Uint32>, k_max_bloom_levels> size;
        int count = 0;
        const auto stage = [&](const char* name, bloom_stage kind, fg_texture from, Uint32 w, Uint32 h) {
            bloom_pass& p = bloom_passes[static_cast<std::size_t>(count++)];
            p = {this, kind, from, w, h};
            const int pass = graph.add_pass(name, run_bloom, &p);
            graph.sample(pass, from);
            return pass;
        };
        for (int i = 0; i < levels; ++i)
        {
            const std::size_t at = static_cast<std::size_t>(i);
            size[at] = {std::max(1u, (width / 2u) >> i), std::max(1u, (height / 2u) >> i)};
            fg_texture_desc d = colour;
            d.width = size[at].first;
            d.height = size[at].second;
            const int pass = i == 0 ? stage("bloom, bright", bloom_stage::bright, scene_colour, width, height)
                                    : stage("bloom, down", bloom_stage::down, level[at - 1], size[at - 1].first, size[at - 1].second);
            level[at] = graph.discard_write(pass, graph.create("bloom", d));
        }
        for (int i = levels - 1; i > 0; --i)
        {
            const std::size_t at = static_cast<std::size_t>(i);
            const int pass = stage("bloom, up", bloom_stage::up, level[at], size[at].first, size[at].second);
            level[at - 1] = graph.keep(pass, level[at - 1]);   // added to what is there
        }
        bloom_result = level[0];
    }

    // ---- And the picture: tone curve, text, and whoever else
    const int finish = graph.add_pass("finish", run_finish, this);
    graph.sample(finish, scene_colour);
    if (bloom_result.valid()) { graph.sample(finish, bloom_result); }
    (void)graph.discard_write(finish, graph.import("picture", target, {.width = width, .height = height, .format = display_format}));
}

// ---- The passes ------------------------------------------------------------------------------

void world_renderer::state::run_shadow(const fg_pass_context& ctx, void* user)
{
    const auto& p = *static_cast<const shadow_pass*>(user);
    const int side = p.lamp_job < 0 ? p.st->programs->cascades.resolution() : p.st->programs->lamp_shadows.job(p.lamp_job).resolution;
    p.st->programs->depth_batches.record(ctx.cb, ctx.pass, side, p.cam, p.casters, p.st->instances_buffer.handle());
}

void world_renderer::state::run_scene(const fg_pass_context& ctx, void* user)
{
    auto& s = *static_cast<state*>(user);
    const gpu_scene_renderer::scene_environment around{.irradiance = s.irradiance.handle(),
                                                       .prefiltered = s.prefiltered.handle(),
                                                       .brdf_lut = s.brdf.handle(),
                                                       .cube_sampler = s.sky_sampler.handle(),
                                                       .lut_sampler = s.lut_sampler.handle()};
    const gpu_scene_renderer::scene_local_lights lamps{.lights = s.lamps_buffer.handle(),
                                                       .count = s.lamp_count,
                                                       .spot_shadows = ctx.texture(s.spot_maps),
                                                       .point_shadows = ctx.texture(s.point_maps),
                                                       .shadow_sampler = s.programs->lamp_shadows.sampler()};
    const auto count = [&](const draw_stats& d) {
        s.report.draw_calls += d.draws;
        s.report.triangles += d.triangles;
    };
    const auto one_by_one = [&](const std::vector<gpu_draw_item>& items) {
        count(s.programs->surfaces.render(ctx.cb, ctx.pass, items.data(), static_cast<int>(items.size()), s.camera, s.light, s.surface_sampler.handle(),
                                          nullptr, ctx.texture(s.cascade_maps), s.programs->cascades.sampler(), &s.cascade_data,
                                          around.complete() ? &around : nullptr, &lamps));
    };

    count(s.programs->surfaces.render_batched(ctx.cb, ctx.pass, s.batches.data(), static_cast<int>(s.batches.size()), s.instances_buffer.handle(), s.camera,
                                              s.light, s.surface_sampler.handle(), nullptr, ctx.texture(s.cascade_maps), s.programs->cascades.sampler(),
                                              &s.cascade_data, around.complete() ? &around : nullptr, &lamps));
    one_by_one(s.single);
    s.programs->sky.record(ctx.cb, ctx.pass, s.world_from_camera, s.lens.fovy, s.aspect, s.sky_cube.handle(), s.sky_sampler.handle(), s.settings.sky_intensity);
    one_by_one(s.glass);
    if (s.programs->sparks.valid())
    {
        particle_draw_uniforms look = s.spark_look;
        look.clip_from_world = s.camera.clip_from_world;
        look.right = normalised(xyz(s.world_from_camera.c0));
        look.up = normalised(xyz(s.world_from_camera.c1));
        s.programs->sparks.record_draw(ctx.cb, ctx.pass, look, ctx.buffer(s.spark_state));
    }
}

void world_renderer::state::run_bloom(const fg_pass_context& ctx, void* user)
{
    const auto& p = *static_cast<const bloom_pass*>(user);
    p.st->programs->bloom.record_stage(ctx.cb, ctx.pass, p.stage, ctx.texture(p.source), p.width, p.height, p.st->settings.bloom, p.st->settings.tone.exposure);
}

void world_renderer::state::run_finish(const fg_pass_context& ctx, void* user)
{
    const auto& s = *static_cast<const state*>(user);
    const bool encode = !is_srgb_format(s.display_format);   // if the target will not, the shader must (6.1)
    s.programs->tonemap.render(ctx.cb, ctx.pass, ctx.texture(s.scene_colour), s.settings.tone, encode,
                               s.bloom_result.valid() ? ctx.texture(s.bloom_result) : nullptr, s.settings.bloom.intensity);
    s.programs->lines.record(ctx.cb, ctx.pass, s.camera.clip_from_world, s.picture_width, s.picture_height, encode);
    if (s.hud != nullptr) { s.programs->overlay.record(ctx.cb, ctx.pass, *s.hud, encode); }
    if (s.on_top != nullptr) { (*s.on_top)(ctx.cb, ctx.pass); }
}

// ---- Looking at it ---------------------------------------------------------------------------

bool world_renderer::read_back(framebuffer& out)
{
    state& s = *st_;
    if (!s.picture.valid()) { return false; }
    const Uint32 w = s.picture.width();
    const Uint32 h = s.picture.height();
    out = framebuffer(static_cast<int>(w), static_cast<int>(h));

    const SDL_GPUTransferBufferCreateInfo want{.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = w * h * 4u, .props = 0};
    SDL_GPUTransferBuffer* const landing = SDL_CreateGPUTransferBuffer(s.device.handle(), &want);
    SDL_GPUCommandBuffer* const cb = landing != nullptr ? SDL_AcquireGPUCommandBuffer(s.device.handle()) : nullptr;
    if (cb == nullptr)
    {
        SDL_ReleaseGPUTransferBuffer(s.device.handle(), landing);
        return false;
    }
    SDL_GPUTextureRegion from{};
    from.texture = s.picture.handle();
    from.w = w;
    from.h = h;
    from.d = 1;
    SDL_GPUTextureTransferInfo to{};
    to.transfer_buffer = landing;
    SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(cb);
    SDL_DownloadFromGPUTexture(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* const done = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    bool ok = done != nullptr && SDL_WaitForGPUFences(s.device.handle(), true, &done, 1);
    SDL_ReleaseGPUFence(s.device.handle(), done);
    if (const auto* const px = ok ? static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(s.device.handle(), landing, false)) : nullptr)
    {
        for (Uint32 y = 0; y < h; ++y)
        {
            Uint32* const row = out.row(static_cast<int>(y));
            for (Uint32 x = 0; x < w; ++x)
            {
                const Uint8* const p = px + 4u * (static_cast<std::size_t>(y) * w + x);
                row[x] = pack_argb(p[0], p[1], p[2]);
            }
        }
        SDL_UnmapGPUTransferBuffer(s.device.handle(), landing);
    }
    else { ok = false; }
    SDL_ReleaseGPUTransferBuffer(s.device.handle(), landing);
    return ok;
}

} // namespace engine
