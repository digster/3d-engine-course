// engine/include/engine/scene/live_reload.hpp — change a file, and see it in the running program.
//
// Lesson 9.9. It ties four things together: the watcher that notices, the asset store that puts new
// data behind old handles, the renderer that swaps its shaders, and the build that compiles them.
//
//     live_.start();                                      // once
//     const engine::live_news& news = live_.update(world_, assets_, &view_);   // each frame
//
// A program that was packed and sent away has no build tree (9.9 §6), and there this does nothing.
#pragma once

#include <engine/core/file_watcher.hpp>

#include <SDL3/SDL_process.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine {

namespace ecs {
class registry;
}
class asset_store;
class world_renderer;

/// What has happened in one `update`.
struct live_news
{
    std::vector<std::string> assets;   ///< read again: their names in the store
    std::vector<std::string> others;   ///< changed, and yours to read: what you gave to `watch`
    bool shaders = false;              ///< new ones are in use
    std::string trouble;               ///< something is wrong with a file and the old version stays: for a person to read

    [[nodiscard]] bool any() const { return shaders || !assets.empty() || !others.empty() || !trouble.empty(); }
};

/// Everything that is loaded again while the program runs (Lesson 9.9). See the top of this file.
class live_reload
{
public:
    live_reload() = default;
    ~live_reload();
    live_reload(const live_reload&) = delete;
    live_reload& operator=(const live_reload&) = delete;

    /// Begin to watch. False, and nothing will ever happen, if this is not a build tree.
    bool start();

    /// A file among the assets that the store does not read itself, such as a scene.
    void watch(std::string_view name, const asset_store& assets);

    /// Once a frame, between frames: afterwards meshes, textures and shaders may be others. Without
    /// a renderer the shaders are left alone. Good until the next call.
    const live_news& update(ecs::registry& world, asset_store& assets, world_renderer* view);

    [[nodiscard]] bool running() const { return running_; }
    [[nodiscard]] bool compiling() const { return compiler_ != nullptr; }

private:
    void look_at_compiler();
    void start_compiler();

    file_watcher watcher_;
    bool running_ = false;
    std::size_t known_files_ = 0;                             ///< of the store's, how many are watched
    std::unordered_map<std::string, std::string> assets_;     ///< path to name
    std::unordered_map<std::string, std::string> others_;
    SDL_Process* compiler_ = nullptr;
    bool compile_again_ = false;                              ///< something changed while it ran
    std::string shader_;                                      ///< that was changed last
    std::string said_;                                        ///< by the compiler, so far
    live_news news_;
};

} // namespace engine
