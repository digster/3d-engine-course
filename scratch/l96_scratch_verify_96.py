#!/usr/bin/env python3
"""scratch/verify_96.py — the measurements behind Lesson 9.6.

Run from the repository root after `cmake --build build` (RelWithDebInfo, with shaders):

    python3 scratch/verify_96.py --zones     A  what a zone costs, recording and not                §3
    python3 scratch/verify_96.py --timeline  B  a frame of the viewer on four threads               §3
    python3 scratch/verify_96.py --speeds    C  a thread with two speeds, started many times        §4
    python3 scratch/verify_96.py --where     D  the instruction it waits for (Linux, needs perf)    §4
    python3 scratch/verify_96.py --passes    E  what the card's time depends on (needs a card)      §6
    python3 scratch/verify_96.py --crowd     F  four thousand and twenty thousand things            §6, §7
    python3 scratch/verify_96.py --groups    G  sorting ten thousand things, and grouping them      §7
    python3 scratch/verify_96.py --steps     H  smaller steps or more sweeps                        §8

B, C, E, F and H write scratch/l96_*.json, from which figs_96.py draws. Times are from the machine
this ran on: four hardware threads of a virtual x86-64 server, and lavapipe for a graphics card.
"""
import argparse
import collections
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECKS = FAILURES = 0
QUIET = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
CARD = {**QUIET, "SDL_VIDEODRIVER": "offscreen"} if sys.platform == "linux" else dict(os.environ)
TMP = tempfile.mkdtemp(prefix="verify_96_")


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
        sys.exit(f"verify_96: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout + p.stderr


def note(name, data):
    with open(f"{ROOT}/scratch/l96_{name}.json", "w", encoding="utf-8") as fh:
        json.dump(data, fh, separators=(",", ":"))


# ---- A program of our own, for what no demo does ---------------------------------------------

PROGRAM = r"""
#include <engine/asset/asset_store.hpp>
#include <engine/core/denormals.hpp>
#include <engine/core/timeline.hpp>
#include <engine/gfx/gpu_mesh.hpp>
#include <engine/gfx/instancing.hpp>
#include <engine/gfx/soft_renderer.hpp>
#include <engine/math/bounds.hpp>
#include <engine/math/transform.hpp>
#include <engine/phys/broadphase.hpp>
#include <engine/phys/collide.hpp>
#include <engine/phys/convex.hpp>
#include <engine/phys/manifold.hpp>
#include <engine/phys/rigid_body.hpp>
#include <engine/phys/shape.hpp>
#include <engine/phys/solver.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <numeric>
#include <thread>
#include <vector>
using namespace engine;
using namespace engine::phys;
using clk = std::chrono::steady_clock;
static double us(clk::time_point a) { return std::chrono::duration<double, std::micro>(clk::now() - a).count(); }

static void zones()
{
    const auto cost = [](auto&& body) {
        double best = 1e9;
        for (int k = 0; k < 15; ++k) { const auto a = clk::now(); for (int i = 0; i < 50000; ++i) { body(); } best = std::min(best, us(a) / 50.0); }
        return best;   // ns each
    };
    volatile int x = 0;
    const double nothing = cost([&] { x = x + 1; });
    timeline::stop();
    const double off = cost([&] { ENGINE_ZONE("off"); x = x + 1; }) - nothing;
    timeline::start(50000 * 15);
    const double on = cost([&] { ENGINE_ZONE("on"); x = x + 1; }) - nothing;
    timeline::stop();
    const double clock = cost([&] { x = x + static_cast<int>(SDL_GetTicksNS() & 1); }) - nothing;
    std::printf("zones %.2f %.1f %.1f\n", off, on, clock);
}

// The lantern, by the software renderer, on the main thread and then on a new one.
// What a function finds in the unused part of its stack is what earlier ones left there.
__attribute__((noinline)) static void leave_behind(std::uint64_t what)
{
    volatile std::uint64_t old[8192];
    for (auto& word : old) { word = what; }
}

static void speeds(const char* how, int rounds)
{
    if (std::strcmp(how, "flush") == 0) { flush_denormals(); }
    // A pointer into the C library: read as two floats, the second is 4.6e-41.
    const bool pointers = std::strcmp(how, "pointers") == 0 || std::strcmp(how, "flush") == 0;
    const bool zeros = std::strcmp(how, "zeros") == 0;
    asset_store assets;
    const model_load m = assets.load_model("lantern.glb");
    if (!m.ok()) { std::puts("no model"); return; }
    const int w = 960, h = 540;
    framebuffer fb(w, h);
    depth_buffer depth(w, h);
    std::vector<scene_object> objects;
    for (std::size_t i = 0; i < m.meshes.size(); ++i)
    {
        scene_object o{};
        o.geometry = m.meshes[i];
        if (const material* mat = assets.materials().get(m.mesh_material[i])) { o.mat = *mat; }
        objects.push_back(o);
    }
    const lighting lights;
    const projector pr{perspective(0.7f, 16.0f / 9.0f, 0.05f, 50.0f), viewport{0, 0, static_cast<float>(w), static_cast<float>(h), 0, 1}, near_mode::clip};
    std::vector<raster_triangle> tris;
    projection_scratch scratch;
    const vec3 eye{1.2f, 1.0f, 1.6f};
    collect_triangles(tris, scratch, objects, assets.meshes(), {look_at(eye, {0, 0.45f, 0}, {0, 1, 0}), eye}, pr, lights, {.cull = cull_choice::back});
    fill_style style;
    style.shade = shading::lit;
    style.lights = &lights;
    style.eye = eye;
    style.cull = cull_mode::back;
    style.albedo = bind_albedo(objects[0].mat, assets.textures());
    const bool mixed = std::strcmp(how, "mixed") == 0;
    const std::thread::id home = std::this_thread::get_id();
    const auto best = [&] {
        double b = 1e9;
        for (int k = 0; k < rounds; ++k)
        {
            fb.clear(0u);
            depth.clear();
            const bool here = std::this_thread::get_id() == home;
            if (pointers || (mixed && here)) { leave_behind(0x00007ffff7fbc2a0ull); }
            if (zeros || (mixed && !here)) { leave_behind(0u); }
            const auto a = clk::now();
            draw_triangles(fb, &depth, tris, false, style);
            b = std::min(b, us(a));
        }
        return b;
    };
    const double on_main = best();
    double on_other = 0.0;
    std::thread([&] { on_other = best(); }).join();
    std::printf("speeds %.0f %.0f\n", on_main, on_other);
}

// Lesson 6.16's way: sort them all by the whole key, then cut the list where it changes.
static std::size_t sorted(const std::vector<gpu_draw_item>& items, std::vector<gpu_instance>& out)
{
    const auto key = [&](int i) { const gpu_draw_item& d = items[static_cast<std::size_t>(i)]; return batch_key{d.mesh, d.texture, d.normal_map, d.style, d.blend, d.material, d.maps}; };
    const auto less = [](const batch_key& a, const batch_key& b) {
        if (a.mesh != b.mesh) { return std::less<const void*>{}(a.mesh, b.mesh); }
        if (a.texture != b.texture) { return std::less<const void*>{}(a.texture, b.texture); }
        if (a.normal_map != b.normal_map) { return std::less<const void*>{}(a.normal_map, b.normal_map); }
        return std::memcmp(&a.material, &b.material, sizeof a.material) < 0;
    };
    std::vector<int> order(items.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return less(key(a), key(b)); });
    out.clear();
    std::size_t batches = 0;
    batch_key last;
    for (const int i : order)
    {
        const batch_key k = key(i);
        if (batches == 0 || !last.matches(k)) { ++batches; last = k; }
        out.push_back(instance_of(items[static_cast<std::size_t>(i)].world_from_model, items[static_cast<std::size_t>(i)].normal_from_model));
    }
    return batches;
}

static void groups()
{
    gpu_mesh meshes[4];
    for (const int n : {100, 1000, 10000, 50000})
    {
        std::vector<gpu_draw_item> items;
        unsigned s = 1;
        for (int i = 0; i < n; ++i)
        {
            s = s * 1664525u + 1013904223u;
            const int kind = static_cast<int>((s >> 16) % 13u);
            gpu_draw_item it;
            it.mesh = &meshes[kind % 4];
            it.material = uniforms_of(material{});
            it.material.roughness = 0.05f * static_cast<float>(kind);
            it.world_from_model = translation({static_cast<float>(i), 0.0f, 0.0f});
            items.push_back(it);
        }
        std::vector<gpu_instance> out;
        std::vector<instance_batch> batches;
        double a = 1e9, b = 1e9;
        std::size_t na = 0;
        for (int k = 0; k < 9; ++k)
        {
            auto t = clk::now();
            na = sorted(items, out);
            a = std::min(a, us(t));
            t = clk::now();
            batch_instances(items, out, batches);
            b = std::min(b, us(t));
        }
        std::printf("groups %d %.1f %.1f %zu %zu\n", n, a, b, na, batches.size());
    }
}

// As in tests/unit/phys.cpp: 8.10's pipeline by hand, a frame cut into `steps`.
struct little_world
{
    body_world world;
    std::vector<shape> shapes;
    manifold_cache cache;
    constraint_solver solver;
    solver_config cfg;

    void add(const rigid_body& b, const shape& s) { world.add(b); shapes.push_back(s); }

    void step(float h)
    {
        cfg.restitution_bias = world.gravity() * h;
        world.integrate_velocities(h);
        const auto bodies = world.bodies();
        std::vector<proxy> proxies;
        for (std::size_t i = 0; i < bodies.size(); ++i) { proxies.push_back({bounds_of(shapes[i], bodies[i].state.position, bodies[i].orientation), static_cast<std::uint32_t>(i)}); }
        uniform_grid grid;
        grid.build(proxies);
        std::vector<contact_manifold> manifolds;
        std::vector<broadphase_pair> who;
        manifolds.reserve(grid.pairs().size());
        cache.begin_frame();
        for (const broadphase_pair& p : grid.pairs())
        {
            const obb a = world_obb(shapes[p.a], bodies[p.a].state.position, bodies[p.a].orientation);
            const obb b = world_obb(shapes[p.b], bodies[p.b].state.position, bodies[p.b].orientation);
            contact_manifold m = collide_manifold(as_convex(a), as_convex(b));
            if (m.count == 0) { continue; }
            if (const contact_manifold* old = cache.find(pair_key(p.a, p.b))) { carry_impulses(m, *old); }
            manifolds.push_back(m);
            who.push_back(p);
        }
        solver.begin(world.bodies());
        for (std::size_t i = 0; i < manifolds.size(); ++i) { solver.add(who[i].a, who[i].b, manifolds[i], contact_material{}); }
        solver.solve(h, cfg);
        for (std::size_t i = 0; i < manifolds.size(); ++i) { cache.store(pair_key(who[i].a, who[i].b), manifolds[i]); }
        cache.end_frame();
        world.integrate_positions(h);
    }
};

static void steps()
{
    const vec3 half{0.25f, 0.25f, 0.25f};
    struct way { int steps, sweeps; };
    for (const way y : {way{1, 8}, way{1, 32}, way{1, 64}, way{1, 200}, way{2, 4}, way{4, 2}, way{8, 1}, way{16, 1}})
    {
        int tallest = 0;
        double ten = 0.0;
        for (int n = 1; n <= 24; ++n)
        {
            little_world w;
            w.cfg.velocity_iterations = y.sweeps;
            w.add(make_fixed({0.0f, -0.5f, 0.0f}), box_shape({20.0f, 0.5f, 20.0f}));
            for (int i = 0; i < n; ++i) { w.add(make_box({0.0f, 0.25f + 0.501f * static_cast<float>(i), 0.0f}, 10.0f, half), box_shape(half)); }
            const auto a = clk::now();
            for (int f = 0; f < 600; ++f)
            {
                for (int s = 0; s < y.steps; ++s) { w.step(1.0f / 60.0f / static_cast<float>(y.steps)); }
                if (f == 59 && n == 10) { ten = us(a) / 60.0; }   // before anything goes to sleep
            }
            bool stands = true;
            for (int i = 0; i < n; ++i)
            {
                const vec3 p = w.world.bodies()[static_cast<std::size_t>(i + 1)].state.position;
                stands = stands && std::fabs(p.y - (0.25f + 0.5f * static_cast<float>(i))) < 0.006f * static_cast<float>(i + 1) && std::fabs(p.x) < 0.06f && std::fabs(p.z) < 0.06f;
            }
            if (!stands && n > 10) { break; }
            if (stands && tallest == n - 1) { tallest = n; }
        }
        std::printf("steps %d %d %d %.0f\n", y.steps, y.sweeps, tallest, ten);
    }
}

int main(int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "zones") { flush_denormals(); zones(); }
    if (what == "speeds") { speeds(argc > 2 ? argv[2] : "", argc > 3 ? std::atoi(argv[3]) : 6); }
    if (what == "groups") { flush_denormals(); groups(); }
    if (what == "steps") { flush_denormals(); steps(); }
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
            with open(f"{TMP}/p.cpp", "w", encoding="utf-8") as fh:
                fh.write(PROGRAM)
            cls.exe = f"{TMP}/p"
            must(["c++", "-std=c++20", "-O2", "-g", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include", *system,
                  f"{TMP}/p.cpp", *libraries, "-o", cls.exe])
            os.symlink(f"{build}/demos/assets", f"{TMP}/assets")
        return cls.exe

    @classmethod
    def run(cls, build, *args):
        return [ln.split() for ln in must([cls.path(build), *args]).strip().split("\n")]


# ---- The parts -------------------------------------------------------------------------------

def zones(build):
    rule("A. WHAT A ZONE COSTS")
    off, on, clock = map(float, Program.run(build, "zones")[0][1:])
    print(f"  not recording {off:6.2f} ns\n  recording     {on:6.1f} ns, of which {2 * clock:.1f} are two looks at the clock")
    check(off < 3.0, "while nobody records, a zone costs a nanosecond or two at most")
    check(on < 400.0, "and well under a microsecond while somebody does")


def lanes_of(path):
    with open(path, encoding="utf-8") as fh:
        events = json.load(fh)["traceEvents"]
    names = {e["tid"]: e["args"]["name"] for e in events if e["ph"] == "M"}
    out = collections.defaultdict(list)
    for e in events:
        if e["ph"] == "X":
            out[names[e["tid"]]].append((e["name"], e["ts"], e["dur"]))
    return out


def timeline(build):
    rule("B. A FRAME OF THE VIEWER, ON FOUR THREADS")
    path = f"{TMP}/view.json"
    demos = f"{build}/demos"
    must([f"{demos}/gltf_view", "--model", "lantern.glb", "--env", "--hdr", "--bloom", "--bench", "12", "--timeline", path], demos)
    lanes = lanes_of(path)
    # The quickest frame: from the beginning of its sky to the end of its post.
    skies = sorted(e[1] for e in lanes["main"] if e[0] == "sky")
    posts = sorted(e[1] + e[2] for e in lanes["main"] if e[0] == "post")
    begin, end = min(zip(skies, posts), key=lambda p: p[1] - p[0])
    inside = {n: [e for e in es if e[1] >= begin and e[1] + e[2] <= end + 0.01] for n, es in lanes.items()}
    note("timeline", {"frame": [begin, end], "lanes": inside})
    for name in sorted(inside):
        busy = sum(e[2] for e in inside[name] if e[0] == "piece")
        print(f"  {name:9s} {len(inside[name]):5d} zones, {busy / 1000:6.1f} ms in pieces of loops, {100 * busy / (end - begin):5.1f} % of the frame")
    check(len([n for n in inside if n.startswith("worker")]) >= 1 and "main" in inside, "every thread has a lane with its own name")
    check(all(e[2] >= 0 for es in inside.values() for e in es) and end - begin > 1000, f"the file is JSON, and the quickest frame in it took {(end - begin) / 1000:.1f} ms")


def speeds(build):
    rule("C. A THREAD WITH TWO SPEEDS")
    runs = {}
    told = {"as_it_was": "whatever was on the stack", "zeros": "zeros left on the stack", "pointers": "pointers left on the stack", "flush": "pointers, denormals off"}
    for how, words in told.items():
        runs[how] = [tuple(int(x) / 1000 for x in Program.run(build, "speeds", how)[0][1:]) for _ in range(16 if how == "as_it_was" else 6)]
        mains, others = (sorted(r[i] for r in runs[how]) for i in (0, 1))
        print(f"  {words:27s} main thread {mains[0]:.1f} to {mains[-1]:.1f} ms;   another {others[0]:.1f} to {others[-1]:.1f}")
    note("speeds", runs)
    mid = {how: sorted(r[0] for r in rs)[len(rs) // 2] for how, rs in runs.items()}
    base = min(mid.values())
    slow = sum(r[0] > 1.2 * base for r in runs["as_it_was"])
    print(f"  slow starts, with whatever was on the stack: {slow} of 16. (How many depends on the program, and on nothing you can see.)")
    check(mid["pointers"] > 1.2 * mid["zeros"], f"the same picture takes {100 * (mid['pointers'] / mid['zeros'] - 1):.0f} % longer if old pointers lie under the stack")
    check(all(r[1] > 1.2 * base for r in runs["pointers"]), "on another thread as well: it was never about the thread")
    check(mid["flush"] < 1.06 * mid["zeros"], "and not with denormals switched off")


def where(build):
    rule("D. THE INSTRUCTION IT WAITS FOR")
    def runs(p):   # Ubuntu's /usr/bin/perf is a script that wants the one for exactly this kernel
        return subprocess.run([p, "--version"], capture_output=True, check=False).returncode == 0
    perf = next((p for p in [shutil.which("perf"), *sorted(glob.glob("/usr/lib/linux-tools/*/perf"))] if p and runs(p)), None)
    if perf is None or sys.platform != "linux":
        print("  no perf here: skipped (Ubuntu: apt install linux-tools-generic)")
        return
    exe = Program.path(build)
    data = f"{TMP}/perf.data"
    # `mixed`: pointers under the stack of the main thread, zeros under the other's.
    out = must([perf, "record", "-q", "-e", "cpu-clock", "-F", "8000", "-o", data, exe, "speeds", "mixed", "12"])
    a, b = map(int, re.search(r"speeds (\d+) (\d+)", out).groups())
    samples = collections.defaultdict(collections.Counter)
    symbol = {}
    for ln in must([perf, "script", "-i", data, "-F", "tid,ip,sym"]).split("\n"):
        w = ln.split(None, 2)
        if len(w) == 3:
            samples[w[0]][w[1]] += 1
            symbol[w[1]] = w[2]
    (t1, c1), (t2, c2) = sorted(samples.items(), key=lambda kv: -sum(kv[1].values()))[:2]
    ip, _ = max(c1.items(), key=lambda kv: kv[1] - c2[kv[0]])
    print(f"  main thread {sum(c1.values())} samples ({a / 1000:.1f} ms a picture), another thread {sum(c2.values())} ({b / 1000:.1f} ms)")
    print(f"  the address with the largest difference: {c1[ip]} samples on one, {c2[ip]} on the other, in {re.sub(r'[(].*', '', symbol[ip])}")
    maps = must([perf, "script", "-i", data, "--show-mmap-events", "-F", "comm,tid"])
    m = re.search(r"\[0x([0-9a-f]+)\(0x[0-9a-f]+\) @ (0x[0-9a-f]+|0) [^\]]*\]: r-xp " + re.escape(exe), maps)
    for ln in must(["readelf", "-lW", exe]).split("\n"):
        if "LOAD" in ln and "R E" in ln:
            f = ln.split()
            at = int(ip, 16) - int(m.group(1), 16) + int(m.group(2), 16) - int(f[1], 16) + int(f[2], 16)
    listing = must(["objdump", "-d", "--no-show-raw-insn", f"--start-address={at - 40}", f"--stop-address={at + 1}", exe]).strip().split("\n")
    for ln in listing[-6:]:
        print("   ", ln.strip())
    before = [ln.split("\t")[1].strip() for ln in listing if "\t" in ln]
    # A sample lands on the instruction AFTER the one that kept the processor waiting.
    check(c1[ip] > 20 * max(1, c2[ip]), "one place in the program takes many samples on the slow thread and hardly any on the fast one")
    check(any(x.startswith("divps") for x in before[-3:]), "and just before it is a packed division")


def passes_of(build, *args):
    out = must([f"{build}/demos/world", "--passes", *args], f"{build}/demos", CARD)
    return [(float(a), b) for a, b in re.findall(r"pass: +([\d.]+) ms  (.+)", out)], re.search(r"(\d+) shadow draws", out).group(1)


def passes(build):
    rule("E. WHAT THE CARD'S TIME DEPENDS ON")
    whole, _ = passes_of(build)
    note("passes", whole)
    groups = collections.OrderedDict()
    for ms, name in whole:
        if name.startswith(("all of", "nothing", "uploads")):
            continue
        k = "bloom" if name.startswith("bloom") else "sparks" if "spark" in name else name
        groups[k] = groups.get(k, 0.0) + ms
    total = sum(groups.values())
    for k, ms in groups.items():
        print(f"  {k:14s} {ms:7.2f} ms  {100 * ms / total:5.1f} %")
    nothing = next(ms for ms, n in whole if n.startswith("nothing"))
    print(f"  {'(nothing)':14s} {nothing:7.3f} ms, what asking costs")
    print("\n  one by one, as before this lesson:")
    print("                                         three cascades    shadow draws")
    model = {}
    for label, args in (("2048 x 2048", ()), ("1024 x 1024", ("--shadow-size", "1024")), ("512 x 512", ("--shadow-size", "512")),
                        ("2048, and 1000 things more", ("--many", "1000")), ("2048, and 4000 things more", ("--many", "4000"))):
        p, draws = passes_of(build, "--without", "instancing", *args)
        model[label] = (sum(ms for ms, n in p if n == "cascade"), int(draws))
        print(f"  {label:36s} {model[label][0]:9.1f} ms   {model[label][1]:9d}")
    p, draws = passes_of(build, "--many", "4000")
    batched = sum(ms for ms, n in p if n == "cascade")
    print(f"  {'the last, a draw for each mesh':36s} {batched:9.1f} ms   {int(draws):9d}")
    note("model", {**model, "batched": (batched, int(draws))})
    a, b = model["2048 x 2048"], model["2048, and 4000 things more"]
    each = 1000 * (b[0] - a[0]) / (3 * (4000 - 30))
    print(f"  so a draw costs about {each:.1f} us here, and the courtyard's own are {each * a[1] / 1000:.1f} ms of {total:.0f}")
    check(each * a[1] / 1000 < 0.06 * total, "in the courtyard the number of shadow draws hardly matters")
    check(b[0] > 3 * a[0], "with four thousand things more it is all that matters")


def crowd(build):
    rule("F. FOUR THOUSAND AND TWENTY THOUSAND THINGS")
    demos = f"{build}/demos"
    out = {}
    for label, args in (("4000 one by one", ("--many", "4000", "--without", "instancing")), ("4000", ("--many", "4000")), ("20000", ("--many", "20000"))):
        path = f"{TMP}/crowd.json"
        text = must([f"{demos}/world", "--bench", "12", *args, "--timeline", path], demos, CARD)
        ms = float(re.search(r"([\d.]+) ms each", text).group(1))
        main = collections.defaultdict(list)
        for name, _, dur in lanes_of(path)["main"]:
            main[name].append(dur / 1000)
        ours = {n: sorted(v)[len(v) // 2] for n, v in main.items() if n in ("gather", "choose", "fit shadows", "record")}
        out[label] = {"frame": ms, **ours}
        print(f"  {label:17s} {ms:6.0f} ms a frame, {re.search(r'(\d+) shadow draws', text).group(1):>6s} shadow draws;  ours: "
              + ", ".join(f"{n} {v:.2f}" for n, v in ours.items()))
    note("crowd", out)
    check(out["4000 one by one"]["frame"] > 1.5 * out["4000"]["frame"], "casters by the batch: the frame with four thousand things is much shorter")


def groups(build):
    rule("G. SORTING TEN THOUSAND THINGS, AND GROUPING THEM")
    rows = [(int(n), float(a), float(b), int(x), int(y)) for _, n, a, b, x, y in Program.run(build, "groups")]
    print("  things     sorted    grouped")
    for n, a, b, _, _ in rows:
        print(f"  {n:6d}  {a:7.0f} us  {b:7.0f} us   {a / b:4.1f} times")
    check(all(x == y for *_, x, y in rows), "the same number of batches both ways")
    check(rows[2][1] > 1.5 * rows[2][2], "at ten thousand, grouping is clearly faster")


def steps(build):
    rule("H. SMALLER STEPS, OR MORE SWEEPS")
    rows = [tuple(map(float, r[1:])) for r in Program.run(build, "steps")]
    note("steps", rows)
    print("  steps x sweeps    crates that stand    ten crates, a frame")
    for s, w, n, t in rows:
        print(f"  {s:5.0f} x {w:<5.0f}    {n:12.0f}    {t:15.0f} us")
    by = {(int(s), int(w)): (n, t) for s, w, n, t in rows}
    check(by[(1, 32)][0] > by[(8, 1)][0] and by[(1, 32)][1] < by[(8, 1)][1], "cheap: 32 sweeps in one step hold more than 8 steps of one sweep, and cost less")
    check(by[(16, 1)][0] > by[(1, 200)][0], "dear: 16 steps of one sweep hold more than 200 sweeps in one step, for about the same time")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"zones": zones, "timeline": timeline, "speeds": speeds, "where": where, "passes": passes, "crowd": crowd, "groups": groups, "steps": steps}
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
