// engine/src/scene/live_reload.cpp — see live_reload.hpp. Lesson 9.9.
#include <engine/scene/live_reload.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/build_tree.hpp>
#include <engine/core/log.hpp>
#include <engine/core/timeline.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <utility>

namespace engine {
namespace {

/// The lines a person wants from the output of a build: those that name an error, and not forty of
/// "[1/3] Building". If there are none, the end of it. The compiler gets the shader through a pipe
/// and calls it "hlsl.hlsl", so we put the name back.
[[nodiscard]] std::string errors_in(std::string_view output, const std::string& shader)
{
    constexpr std::string_view k_nameless = "hlsl.hlsl";
    std::string out;
    int found = 0;
    for (std::size_t at = 0; at < output.size() && found < 3;)
    {
        const std::size_t end = std::min(output.find('\n', at), output.size());
        const std::string_view line = output.substr(at, end - at);
        if (line.find("error") != std::string_view::npos)
        {
            const std::size_t name = line.find(k_nameless);
            out += (out.empty() ? "" : "\n") + (name == std::string_view::npos ? std::string(line) : shader + std::string(line.substr(name + k_nameless.size())));
            ++found;
        }
        at = end + 1;
    }
    return out.empty() ? std::string(output.substr(output.size() - std::min<std::size_t>(output.size(), 300))) : out;
}

} // namespace

live_reload::~live_reload()
{
    // A build that is running may finish; it only writes files. We just stop listening.
    if (compiler_ != nullptr) { SDL_DestroyProcess(compiler_); }
}

bool live_reload::start()
{
    const build_tree& here = this_build();
    running_ = here.found();
    if (!running_) { return false; }

    const std::string sources = here.source + "/shaders";
    int count = 0;
    if (char** const names = SDL_GlobDirectory(sources.c_str(), "*.hlsl", 0, &count))
    {
        for (int i = 0; i < count; ++i) { watcher_.watch(sources + "/" + names[i]); }
        SDL_free(static_cast<void*>(names));
    }
    // Compiled by us, by an IDE or in a terminal: whoever does it touches this file at the end.
    watcher_.watch(here.shaders_done);
    return true;
}

void live_reload::watch(std::string_view name, const asset_store& assets)
{
    const resolved_path where = assets.paths().resolve(name);
    if (!running_ || !where.ok()) { return; }
    others_[where.path] = std::string(name);
    watcher_.watch(where.path);
}

const live_news& live_reload::update(ecs::registry& world, asset_store& assets, world_renderer* view)
{
    news_ = {};
    if (!running_) { return news_; }
    ENGINE_ZONE("live reload");

    // Whatever the store has read since the last time.
    for (; known_files_ < assets.files().size(); ++known_files_)
    {
        const asset_file& f = assets.files()[known_files_];
        assets_[f.path] = f.name;
        watcher_.watch(f.path);
    }

    const build_tree& here = this_build();
    for (const std::string& path : watcher_.update(SDL_GetTicksNS()))
    {
        if (path == here.shaders_done)
        {
            if (view == nullptr) { continue; }
            news_.shaders = view->reload_shaders();
            if (!news_.shaders) { news_.trouble = "the new shaders cannot be used; the old ones stay. The log says why"; }
        }
        else if (path.ends_with(".hlsl"))
        {
            shader_ = path.substr(path.rfind('/') + 1);
            if (view != nullptr) { start_compiler(); }
        }
        else if (const auto other = others_.find(path); other != others_.end()) { news_.others.push_back(other->second); }
        else if (const auto known = assets_.find(path); known != assets_.end())
        {
            const std::string name = known->second;
            const asset_reload done = assets.reload(name);
            if (!done.ok)
            {
                news_.trouble = name + " cannot be read; the old one stays";
                continue;
            }
            news_.assets.push_back(name);
            if (done.model) { (void)refresh_model(world, assets, name); }
            if (view != nullptr)
            {
                for (const mesh_handle h : done.meshes) { view->changed(h); }
                for (const texture_handle h : done.textures) { view->changed(h); }
                view->forget_unloaded(assets);
            }
        }
    }
    look_at_compiler();

    for (const std::string& name : news_.assets) { ENGINE_LOG_INFO(log_asset, "live: read %s again", name.c_str()); }
    if (!news_.trouble.empty()) { ENGINE_LOG_WARN(log_asset, "live: %s", news_.trouble.c_str()); }
    return news_;
}

/// The build knows how to compile a shader (4.3). So we do not learn it a second time, but ask it.
void live_reload::start_compiler()
{
    if (compiler_ != nullptr)
    {
        compile_again_ = true;
        return;
    }
    const build_tree& here = this_build();
    const char* const command[] = {here.cmake.c_str(), "--build", here.build.c_str(), "--config", here.config.c_str(), "--target", here.shaders.c_str(), nullptr};
    const SDL_PropertiesID how = SDL_CreateProperties();
    (void)SDL_SetPointerProperty(how, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<char**>(command));
    (void)SDL_SetNumberProperty(how, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    (void)SDL_SetNumberProperty(how, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    (void)SDL_SetBooleanProperty(how, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    compiler_ = SDL_CreateProcessWithProperties(how);
    SDL_DestroyProperties(how);
    said_.clear();
    if (compiler_ == nullptr) { news_.trouble = std::string("the build cannot be started: ") + SDL_GetError(); }
}

void live_reload::look_at_compiler()
{
    if (compiler_ == nullptr) { return; }

    // Listen in every frame, and not only at the end. A pipe holds a few pages, and a program that
    // has more to say waits until somebody takes them: it would never finish, and we wait for that.
    const auto listen = [&] {
        char buffer[4096];
        SDL_IOStream* const out = SDL_GetProcessOutput(compiler_);
        for (std::size_t n = 0; out != nullptr && (n = SDL_ReadIO(out, buffer, sizeof buffer)) > 0;) { said_.append(buffer, n); }
    };
    listen();
    int code = 0;
    if (!SDL_WaitProcess(compiler_, false, &code)) { return; }   // still at work
    listen();
    SDL_DestroyProcess(compiler_);
    compiler_ = nullptr;

    // If it went well there is nothing to do: the watcher will see the new files.
    if (code != 0) { news_.trouble = errors_in(said_, shader_); }
    if (std::exchange(compile_again_, false)) { start_compiler(); }
}

} // namespace engine
