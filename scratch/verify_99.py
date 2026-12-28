#!/usr/bin/env python3
"""scratch/verify_99.py — the measurements behind Lesson 9.9.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_99.py --questions   A  what it costs to ask about a file                        §3
    python3 scratch/verify_99.py --half        B  reading at the first sign of life, and waiting for rest  §3
    python3 scratch/verify_99.py --handles     C  who has to be told that a mesh is new                    §4
    python3 scratch/verify_99.py --latency     D  from saving a file to a world that has it                §7
    python3 scratch/verify_99.py --shaders     E  from saving a shader to a new picture                    §5, §7
    python3 scratch/verify_99.py --loop        F  the way it was: build, start, look                       §1

E and F need a graphics card, or Mesa's lavapipe, and shadercross. No file of the repository is
changed: D works on a copy, and E only touches a shader so that the build compiles it.
"""
import argparse
import json
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECKS = FAILURES = 0
QUIET = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
TMP = tempfile.mkdtemp(prefix="verify_99_")


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def must(cmd, cwd=ROOT, env=None, timeout=300):
    p = subprocess.run(cmd, cwd=cwd, env=env or QUIET, capture_output=True, text=True, errors="replace", timeout=timeout, stdin=subprocess.DEVNULL)
    if p.returncode:
        sys.exit(f"verify_99: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout


PROGRAM = r"""
#include <engine/asset/asset_store.hpp>
#include <engine/core/file_watcher.hpp>
#include <engine/core/jobs.hpp>
#include <engine/core/log.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/gpu_shader.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/scene/live_reload.hpp>
#include <engine/scene/scene_file.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>
using namespace engine;
namespace fs = std::filesystem;
using clk = std::chrono::steady_clock;
static double us(clk::time_point a) { return std::chrono::duration<double, std::micro>(clk::now() - a).count(); }
static std::string whole(const std::string& path) { std::ifstream f(path, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }

static void questions(const std::string& root)
{
    std::vector<std::string> files;
    for (const auto& e : fs::recursive_directory_iterator(root)) { if (e.is_regular_file()) { files.push_back(e.path().string()); } }
    double best = 1e18;
    for (int k = 0; k < 50; ++k)
    {
        const auto a = clk::now();
        for (const std::string& f : files) { SDL_PathInfo i{}; (void)SDL_GetPathInfo(f.c_str(), &i); }
        best = std::min(best, us(a) / static_cast<double>(files.size()));
    }
    file_watcher w;
    for (const std::string& f : files) { w.watch(f); }
    Uint64 now = 0;
    double worst = 0.0, sum = 0.0;
    const Uint64 before = w.questions();
    for (int frame = 0; frame < 600; ++frame)
    {
        now += 16'666'667;
        const auto a = clk::now();
        (void)w.update(now);
        const double t = us(a);
        worst = std::max(worst, t);
        sum += t;
    }
    std::printf("questions %zu %.2f %.2f %.1f %.1f\n", files.size(), best, sum / 600, worst, static_cast<double>(w.questions() - before) / 600);
}

// A program that saves 19 KB in five steps with a breath between them, and two that are waiting.
static void half(const std::string& dir)
{
    const std::string good = whole("assets/world.scene");
    const std::string path = dir + "/level.scene";
    std::ofstream(path, std::ios::binary) << good;
    std::atomic<bool> done = false;
    std::thread writer([&] {
        for (int i = 0; i < 60; ++i)
        {
            {
                std::ofstream f(path, std::ios::binary | std::ios::trunc);
                for (std::size_t at = 0; at < good.size(); at += 4096)
                {
                    f.write(good.data() + at, static_cast<std::streamsize>(std::min<std::size_t>(4096, good.size() - at)));
                    f.flush();
                    std::this_thread::sleep_for(std::chrono::milliseconds(4));
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(180));
        }
        done = true;
    });
    int seen[2]{}, broken[2]{};
    fs::file_time_type last{};
    file_watcher patient(20'000'000, 100'000'000);
    patient.watch(path);
    while (!done)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        std::error_code e;
        if (const auto t = fs::last_write_time(path, e); !e && t != last)
        {
            last = t;
            ++seen[0];
            broken[0] += whole(path) != good;
        }
        for (const std::string& p : patient.update(SDL_GetTicksNS()))
        {
            ++seen[1];
            broken[1] += whole(p) != good;
        }
    }
    writer.join();
    std::printf("half %d %d %d %d\n", seen[0], broken[0], seen[1], broken[1]);
}

static component_types all_types()
{
    struct spin { vec3 axis{0.0f, 1.0f, 0.0f}; float speed = 0.5f; };
    component_types t;
    add_engine_components(t);
    t.add<spin>("spin", {field<&spin::axis>("axis"), field<&spin::speed>("speed")});
    return t;
}

struct level
{
    ecs::registry world;
    asset_store store;
    component_types types = all_types();
    level()
    {
        (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        (void)store.insert_mesh("torus", make_torus(64, 32, 0.55f, 0.16f));
        (void)store.insert_mesh("pane", with_normals(quad_mesh(), normal_style::flat));
        (void)load_scene("world.scene", world, store, types);
    }
};

static void handles()
{
    level l;
    const mesh_handle cube = l.store.find_mesh("cube");
    int holders = 0;
    l.world.view<renderable>().each([&](const renderable& r) { holders += r.mesh == cube; });
    std::printf("handles %d\n", holders);
}

// This program stands in a directory with a `build_tree.txt` that names a copy of our sources, so
// it reads those, and we may change them.
static void latency(const std::string& source)
{
    level l;
    const mesh_handle torus = l.store.load_mesh("torus.obj").handle;
    const texture_handle grid = l.store.load_texture("uv_grid.png").handle;
    live_reload live;
    if (!live.start()) { std::printf("latency none\n"); return; }
    live.watch("world.scene", l.store);
    for (int i = 0; i < 40; ++i) { (void)live.update(l.world, l.store, nullptr); SDL_Delay(16); }
    int n = 0;
    for (const char* name : {"world.scene", "torus.obj", "uv_grid.png", "lantern.glb"})
    {
        const std::string path = source + "/assets/" + name;
        const std::string content = whole(path);
        std::vector<double> waited, worked;
        for (int k = 0; k < 9; ++k)
        {
            // Frames go by before somebody saves, and never the same number of them.
            for (int i = 13 * ++n % 17; i > 0; --i) { (void)live.update(l.world, l.store, nullptr); SDL_Delay(16); }
            const std::string extra = std::string(name).ends_with(".glb") ? "" : "\n";
            { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << content << extra; }
            const auto saved = clk::now();
            for (;;)
            {
                const auto a = clk::now();
                const live_news& news = live.update(l.world, l.store, nullptr);
                bool there = !news.assets.empty();
                if (!news.others.empty())
                {
                    ecs::registry fresh;
                    there = load_scene("world.scene", fresh, l.store, l.types).entities > 0;
                    l.world = std::move(fresh);
                }
                if (there) { worked.push_back(us(a) / 1000); waited.push_back(us(saved) / 1000); break; }
                if (us(saved) > 5e6) { std::printf("latency none\n"); return; }
                SDL_Delay(16);
            }
        }
        std::sort(waited.begin(), waited.end());
        std::sort(worked.begin(), worked.end());
        std::printf("latency %s %.0f %.0f %.2f\n", name, waited[4], waited[8], worked[4]);
    }
    std::printf("same %d %d\n", l.store.find_mesh("torus.obj") == torus && l.store.mesh_at(torus) != nullptr ? 1 : 0, l.store.texture_at(grid) != nullptr ? 1 : 0);
}

static void shaders()
{
    const auto begin = clk::now();
    level l;
    ecs::hierarchy tree;
    (void)tree.rebuild_and_resolve(l.world);
    world_renderer view;
    if (!SDL_Init(SDL_INIT_VIDEO) || !view.create(nullptr, {.sparks = 1u << 14})) { std::printf("shaders none\n"); return; }
    frame_settings how;
    job_system jobs;
    l.world.view<sky_settings>().each([&](const sky_settings& sky) { (void)view.set_sky(sky, &jobs); });
    (void)view.draw(l.world, l.store, how);
    framebuffer before(1, 1), after(1, 1);
    (void)view.read_back(before);
    const double start = us(begin) / 1.0e6;
    std::vector<double> t;
    for (int i = 0; i < 9; ++i)
    {
        const auto a = clk::now();
        if (!view.reload_shaders()) { std::printf("shaders none\n"); return; }
        t.push_back(us(a) / 1000);
        (void)view.draw(l.world, l.store, how);
    }
    (void)view.read_back(after);
    bool same = before.width() == after.width();
    for (int y = 0; same && y < before.height(); ++y)
    {
        for (int x = 0; x < before.width(); ++x) { same = same && before.pixel_at(x, y) == after.pixel_at(x, y); }
    }
    std::sort(t.begin(), t.end());
    std::printf("shaders %.1f %d %.2f\n", t[4], same ? 1 : 0, start);
}

int main(int argc, char** argv)
{
    (void)set_log_levels("error");
    const std::string what = argv[1];
    if (what == "questions") { questions(argv[2]); }
    if (what == "half") { half(argv[2]); }
    if (what == "handles") { handles(); }
    if (what == "latency" && argc > 2) { latency(argv[2]); }
    if (what == "shaders") { shaders(); }
}
"""


class Program:
    exe = None

    @classmethod
    def path(cls, build):
        if cls.exe is None:
            with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
                w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/gfx/gltf.cpp")).split()
            system = [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]
            with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
                libraries = [x for x in fh.read().split("\n")[1].split(";") if x]
            os.makedirs(f"{TMP}/bin")
            with open(f"{TMP}/bin/p.cpp", "w", encoding="utf-8") as fh:
                fh.write(PROGRAM)
            cls.exe = f"{TMP}/bin/p"
            must(["c++", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include", *system, f"{TMP}/bin/p.cpp", *libraries, "-o", cls.exe])
            # Its own copy of the sources, and the note that sends it there.
            shutil.copytree(f"{ROOT}/assets", f"{TMP}/source/assets")
            shutil.copytree(f"{ROOT}/shaders", f"{TMP}/source/shaders")
            if os.path.isdir(f"{build}/demos/shaders"):
                shutil.copytree(f"{build}/demos/shaders", f"{TMP}/bin/shaders")
            with open(f"{TMP}/bin/build_tree.txt", "w", encoding="utf-8") as fh:
                fh.write(f'source "{TMP}/source"\nbuild "{TMP}/nowhere"\ncmake cmake\nconfig RelWithDebInfo\nshaders none\nshaders_done "{TMP}/bin/done"\n')
        return cls.exe

    @classmethod
    def run(cls, build, *args, env=None):
        out = must([cls.path(build), *args], env={**QUIET, **(env or {})})
        return [ln.split()[1:] for ln in out.split("\n") if ln.startswith(args[0])], out


def questions(build):
    rule("A. WHAT IT COSTS TO ASK")
    (row,), _ = Program.run(build, "questions", f"{TMP}/source") if Program.path(build) else None
    n, each, mean, worst, asked = row
    print(f"  {n} files; the time and the size of one: {float(each):.2f} us")
    print(f"  the watcher, in a frame: {float(asked):.1f} questions, {float(mean):.1f} us, and {float(worst):.0f} at the worst")
    check(float(mean) < 167, f"that is {float(mean) / 166.67:.2f} % of a frame at 60 Hz")


def half(build):
    rule("B. HALF A FILE")
    (row,), _ = Program.run(build, "half", TMP)
    seen, broken, patient, patient_broken = map(int, row)
    print(f"  60 times a program saves a level, in five steps. Read as soon as its time changes: {seen} readings, {broken} of them of half a level")
    print(f"  read when it has been still for 100 ms: {patient} readings, {patient_broken} of half a level")
    check(broken > 30, "whoever is quick reads what is not there yet")
    check(patient_broken == 0 and patient >= 55, "whoever waits reads each of them once, and whole")


def handles(build):
    rule("C. WHO HAS TO BE TOLD")
    (row,), _ = Program.run(build, "handles")
    print(f"  the mesh 'cube' is drawn by {row[0]} things, and each of them has a handle")
    check(int(row[0]) > 50, "new data behind the handle: one entry changes, and none of them")


def latency(build):
    rule("D. FROM SAVING TO SEEING")
    rows, out = Program.run(build, "latency", f"{TMP}/source")
    if rows[0][0] == "none":
        sys.exit("verify_99: the live program did not notice")
    print("  file             until the world has it    at the worst    of which the reading")
    for name, middle, worst, worked in rows:
        print(f"  {name:14s} {int(middle):18d} ms {int(worst):12d} ms {float(worked):18.2f} ms")
    check(all(int(r[2]) < 500 for r in rows), "never half a second")
    check("same 1 1" in out, "and the handles are the same as before the first of them")


def compile_time(build):
    """How long the build takes when one shader has changed. Touching it is enough."""
    with open(f"{build}/demos/build_tree.txt", encoding="utf-8") as fh:
        note = dict(ln.rstrip("\n").split(" ", 1) for ln in fh if " " in ln and not ln.startswith("//"))
    target = note["shaders"]
    cmd = ["cmake", "--build", build, "--config", note["config"].strip('"'), "--target", target]
    must(cmd)
    t = []
    for _ in range(3):
        os.utime(f"{ROOT}/shaders/tonemap.frag.hlsl")
        a = time.monotonic()
        out = must(cmd)
        t.append(time.monotonic() - a)
    return statistics.median(t), "tonemap" in out


def shaders(build):
    rule("E. A SHADER")
    env = {"SDL_VIDEODRIVER": "offscreen"}
    rows, _ = Program.run(build, "shaders", env=env)
    if rows[0][0] == "none":
        print("  skipped: no graphics card or no shaders")
        return
    ms, same = float(rows[0][0]), rows[0][1] == "1"
    print(f"  everything that comes from shaders made again, and swapped: {ms:.0f} ms")
    check(same, "with the same shaders the picture is the same, to the last bit")
    if not os.path.exists(f"{build}/shaders/tonemap.frag.spv"):
        print("  no shadercross in this build: nothing to compile with")
        return
    seconds, compiled = compile_time(build)
    print(f"  the build, for one shader in all formats: {1000 * seconds:.0f} ms")
    check(compiled, "and it compiles that one")


def loop(build):
    rule("F. THE WAY IT WAS")
    rows, _ = Program.run(build, "shaders", env={"SDL_VIDEODRIVER": "offscreen"})
    if rows[0][0] == "none":
        print("  skipped: no graphics card or no shaders")
        return
    a = time.monotonic()
    must(["cmake", "--build", build, "--target", "assets_of_demos"])
    b = time.monotonic()
    print(f"  the build, with nothing to do: {1000 * (b - a):.0f} ms; from the start of the program to its first picture: {1000 * float(rows[0][2]):.0f} ms")
    print("  and then: walk to the lantern, and remember what it looked like before")
    check(float(rows[0][2]) > 0.3, "a program that starts anew loads, compiles and bakes everything anew")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"questions": questions, "half": half, "handles": handles, "latency": latency, "shaders": shaders, "loop": loop}
    for name in parts:
        ap.add_argument("--" + name, action="store_true")
    args = ap.parse_args()
    build = os.path.abspath(args.build)
    for name, body in parts.items():
        if getattr(args, name) or not any(getattr(args, n) for n in parts):
            body(build)
    shutil.rmtree(TMP, ignore_errors=True)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return FAILURES != 0


if __name__ == "__main__":
    sys.exit(main())
