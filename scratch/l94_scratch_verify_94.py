#!/usr/bin/env python3
"""scratch/verify_94.py — the measurements behind Lesson 9.4.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_94.py --cost      A  a piece, a loop, and waking somebody up      §5
    python3 scratch/verify_94.py --grain     B  the same work, cut finer and finer           §5
    python3 scratch/verify_94.py --frame     C  the viewer's frame on one thread and more    §6
    python3 scratch/verify_94.py --bands     D  equal shares, against bands on demand        §4
    python3 scratch/verify_94.py --memory    E  a loop that does not get faster              §6
    python3 scratch/verify_94.py --sums      F  adding in whatever order they finish         §7
    python3 scratch/verify_94.py --pictures  G  the same bits on any number of threads       §7

B, C and D start their program several times and keep the best of each number. On the machine this
was written on, a program's main thread runs at one of two speeds, a third apart, decided anew
by each start (see STARTS below). Lesson 9.6 goes after it.

D also writes scratch/l94_bands.json, from which figs_94.py draws who did what when.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECKS = FAILURES = 0
QUIET = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
THREADS = min(os.cpu_count() or 2, 4)

# With address randomisation off, `alone` in D takes 34 ms every time; with it on, 23 or 33. The
# other threads of the same process are never slow. Lesson 9.6 found out why: a packed division takes two
# lanes of leftovers from the stack along, and on the main thread they hold old pointers, which as floats
# are denormal. This program does not call flush_denormals, so it still shows both speeds.
STARTS = 6


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def must(cmd, cwd=ROOT, timeout=200):
    p = subprocess.run(cmd, cwd=cwd, env=QUIET, capture_output=True, text=True, errors="replace", timeout=timeout, stdin=subprocess.DEVNULL)
    if p.returncode:
        sys.exit(f"verify_94: {' '.join(cmd)[:200]}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout + p.stderr


def deps(build):
    with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
        w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/gfx/gltf.cpp")).split()
    return [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]


def link_line(build):
    with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
        return [x for x in fh.read().split("\n")[1].split(";") if x]


PROGRAM = r"""
#include <engine/asset/asset_store.hpp>
#include <engine/core/jobs.hpp>
#include <engine/gfx/soft_renderer.hpp>
#include <engine/math/transform.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <thread>
#include <vector>
using namespace engine;
using clk = std::chrono::steady_clock;
static double us(clk::time_point a) { return std::chrono::duration<double, std::micro>(clk::now() - a).count(); }
static double half(std::vector<double>& v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
static void nap() { std::this_thread::sleep_for(std::chrono::microseconds(400)); }   // long enough that workers go to sleep
static float burn(int n) { volatile float x = 1.1f; for (int i = 0; i < n; ++i) { x = x * 1.0001f + 0.1f; } return x; }

static void cost(int threads)
{
    job_system one(1), many(threads);
    const auto per_piece = [](job_system& j) {
        double best = 1e9;
        for (int k = 0; k < 7; ++k) { const auto a = clk::now(); j.parallel_for(1000000, 1, [](std::size_t, std::size_t) {}); best = std::min(best, us(a) / 1000.0); }
        return best;
    };
    std::printf("piece %.1f %.1f\n", per_piece(one), per_piece(many));
    std::vector<double> asleep, awake;
    for (int k = 0; k < 500; ++k)
    {
        nap();
        auto a = clk::now();
        many.parallel_for(16, 1, [](std::size_t, std::size_t) {});
        asleep.push_back(us(a));
        a = clk::now();
        many.parallel_for(16, 1, [](std::size_t, std::size_t) {});
        awake.push_back(us(a));
    }
    std::printf("loop %.2f %.2f\n", half(asleep), half(awake));
    // Ringing a bell: what it costs who rings, and how long until somebody has come.
    std::mutex m; std::condition_variable bell; int turn = 0; clk::time_point rung;
    std::vector<double> ring, came;
    std::thread sleeper([&] { for (int i = 1; i <= 500; ++i) { std::unique_lock l(m); bell.wait(l, [&] { return turn == i; }); came.push_back(us(rung)); } });
    for (int i = 1; i <= 500; ++i)
    {
        nap();
        { const std::scoped_lock l(m); turn = i; rung = clk::now(); }
        bell.notify_one();
        ring.push_back(us(rung));
        for (;;) { const std::scoped_lock l(m); if (static_cast<int>(came.size()) == i) { break; } }
    }
    sleeper.join();
    std::printf("bell %.2f %.2f\n", half(ring), half(came));
}

static void grain(int threads)
{
    std::vector<float> v(1 << 22);
    for (std::size_t i = 0; i < v.size(); ++i) { v[i] = std::sin(static_cast<float>(i)); }
    std::vector<float> out(v.size());
    const auto body = [&](std::size_t f, std::size_t l) { for (; f < l; ++f) { const float x = v[f]; out[f] = std::sqrt(x * x + 1.0f) * 0.5f + x / (x * x + 2.0f); } };
    const auto best = [&](job_system& j, std::size_t g) {
        double b = 1e9;
        for (int k = 0; k < 7; ++k) { nap(); const auto a = clk::now(); j.parallel_for(v.size(), g, body); b = std::min(b, us(a)); }
        return b;
    };
    job_system one(1), many(threads);
    const double alone = best(one, v.size());
    std::printf("alone %.0f\n", alone);
    for (std::size_t g : {1ul, 8ul, 64ul, 512ul, 4096ul, 32768ul, 262144ul, v.size() / static_cast<std::size_t>(threads)})
    {
        std::printf("grain %zu %.0f %.3f\n", g, best(many, g), alone * static_cast<double>(g) / static_cast<double>(v.size()));
    }
}

static void bands(int threads)
{
    asset_store assets;
    const model_load m = assets.load_model("lantern.glb");
    if (!m.ok()) { std::puts("no model"); return; }
    const int w = 960, hgt = 540;
    framebuffer fb(w, hgt);
    depth_buffer depth(w, hgt);
    std::vector<scene_object> objects;
    for (std::size_t i = 0; i < m.meshes.size(); ++i)
    {
        scene_object o{};
        o.geometry = m.meshes[i];
        if (const material* mat = assets.materials().get(m.mesh_material[i])) { o.mat = *mat; }
        objects.push_back(o);
    }
    const lighting lights;
    const projector pr{perspective(0.7f, 16.0f / 9.0f, 0.05f, 50.0f), viewport{0, 0, static_cast<float>(w), static_cast<float>(hgt), 0, 1}, near_mode::clip};
    std::vector<raster_triangle> tris;
    projection_scratch scratch;
    const vec3 eye{1.2f, 1.0f, 1.6f};
    collect_triangles(tris, scratch, objects, assets.meshes(), {look_at(eye, {0, 0.45f, 0}, {0, 1, 0}), eye}, pr, lights, {.cull = cull_choice::back});
    fill_style style;
    style.shade = shading::lit;
    style.lights = &lights;
    style.eye = eye;
    style.cull = cull_mode::back;
    if (!objects.empty()) { style.albedo = bind_albedo(objects[0].mat, assets.textures()); }
    job_system many(threads);
    struct span_of { int thread; double from, to; int row; };
    job_system one(1);
    // The four take turns, round after round. This machine is not equally fast from one second to
    // the next, and measured one after another they would not be compared with each other.
    const char* const how[4] = {"alone", "one", "shares", "bands"};   // "one" is one thread, in bands
    std::vector<span_of> best[4];
    double time[4] = {1e9, 1e9, 1e9, 1e9};
    for (int k = 0; k < 160; ++k)
    {
        const int h = k % 4;
        job_system& jobs = h == 1 ? one : many;
        const int rows = h == 0 ? hgt : h == 2 ? (hgt + threads - 1) / threads : k_band_rows;
        const int n = (hgt + rows - 1) / rows;
        fb.clear(0u);
        depth.clear();
        std::vector<span_of> log(static_cast<std::size_t>(n));
        jobs.parallel_for(static_cast<std::size_t>(threads) * 2, 1, [](std::size_t, std::size_t) { burn(20000); });   // everybody up
        const auto start = clk::now();
        jobs.parallel_for(static_cast<std::size_t>(n), 1, [&](std::size_t f, std::size_t) {
            const double from = us(start);
            fill_style mine = style;
            mine.first_row = static_cast<int>(f) * rows;
            mine.last_row = mine.first_row + rows - 1;
            draw_triangles(fb, &depth, tris, false, mine);
            log[f] = {job_system::this_thread(), from, us(start), mine.first_row};
        });
        const double t = us(start);
        if (t < time[h]) { time[h] = t; best[h] = log; }
    }
    for (int h = 0; h < 4; ++h)
    {
        std::printf("%s %.0f", how[h], time[h]);
        for (const span_of& s : best[h]) { std::printf(" %d:%.1f:%.1f:%d", s.thread, s.from, s.to, s.row); }
        std::printf("\n");
    }
    std::printf("triangles %zu\n", tris.size());
}

static void memory(int most)
{
    std::vector<float> a(1 << 26, 1.0f), b(a.size(), 0.0f);
    std::vector<float> small(4096, 1.0f);
    for (int t = 1; t <= most; ++t)
    {
        job_system jobs(t);
        double copy = 1e9, compute = 1e9;
        for (int k = 0; k < 6; ++k)
        {
            auto s = clk::now();
            jobs.parallel_for(a.size(), 1 << 16, [&](std::size_t f, std::size_t l) { std::memcpy(&b[f], &a[f], (l - f) * sizeof(float)); });
            copy = std::min(copy, us(s));
            s = clk::now();
            jobs.parallel_for(2000, 4, [&](std::size_t f, std::size_t l) { for (; f < l; ++f) { burn(5000); } });
            compute = std::min(compute, us(s));
        }
        std::printf("threads %d %.0f %.0f\n", t, copy, compute);
    }
}

static void sums(int threads)
{
    std::vector<float> v(200000);
    unsigned s = 1;
    for (float& x : v) { s = s * 1664525u + 1013904223u; x = std::ldexp(static_cast<float>(static_cast<int>(s) >> 8), static_cast<int>(s % 24) - 34); }
    job_system jobs(threads);
    std::set<float> careless, careful;
    const auto add = [&](std::size_t f, std::size_t l) { float t = 0.0f; for (; f < l; ++f) { t += v[f]; } return t; };
    for (int k = 0; k < 200; ++k)
    {
        std::mutex m;
        float total = 0.0f;
        jobs.parallel_for(v.size(), 256, [&](std::size_t f, std::size_t l) { const float t = add(f, l); const std::scoped_lock hold(m); total += t; });
        careless.insert(total);
        careful.insert(jobs.parallel_reduce(v.size(), 256, 0.0f, add, [](float a, float b) { return a + b; }));
    }
    std::printf("sums %zu %zu %.9g %.9g %.9g\n", careless.size(), careful.size(), static_cast<double>(*careless.begin()), static_cast<double>(*careless.rbegin()), static_cast<double>(*careful.begin()));
}

int main(int argc, char** argv)
{
    const int t = std::atoi(argv[2]);
    (void)argc;
    switch (argv[1][0]) { case 'c': cost(t); break; case 'g': grain(t); break; case 'b': bands(t); break; case 'm': memory(t); break; case 's': sums(t); break; default: break; }
}
"""


class Program:
    """The C++ above, built once for the parts that want it."""
    exe = None

    @classmethod
    def run(cls, build, part):
        if cls.exe is None:
            cls.dir = tempfile.TemporaryDirectory(prefix="v94_")
            with open(f"{cls.dir.name}/p.cpp", "w", encoding="utf-8") as fh:
                fh.write(PROGRAM)
            cls.exe = f"{cls.dir.name}/p"
            must(["c++", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include", *deps(build),
                  f"{cls.dir.name}/p.cpp", *link_line(build), "-o", cls.exe])
            os.symlink(f"{ROOT}/assets", f"{cls.dir.name}/assets")
        return [line.split() for line in must([cls.exe, part, str(THREADS)]).strip().split("\n")]


def cost(build):
    rule("§5  WHAT IT COSTS TO SHARE")
    r = {line[0]: [float(x) for x in line[1:]] for line in Program.run(build, "cost") if line[0] in ("piece", "loop", "bell")}
    print(f"    handing out one piece     {r['piece'][0]:6.1f} ns alone       {r['piece'][1]:6.1f} ns with {THREADS} threads taking them")
    print(f"    a loop of 16 empty pieces {r['loop'][0]:6.2f} us, the others asleep   {r['loop'][1]:6.2f} us, awake")
    print(f"    waking one sleeper        {r['bell'][0]:6.2f} us for who rings       {r['bell'][1]:6.2f} us until it has come")
    check(r["piece"][1] < 200, "A: a piece costs less than a fifth of a microsecond to hand out")
    check(r["loop"][0] < r["bell"][0], "A: a loop too short to share wakes nobody")


def grain(build):
    rule(f"§5  FOUR MILLION SMALL SUMS ON {THREADS} THREADS, CUT FINER AND FINER")
    starts = [Program.run(build, "grain") for _ in range(STARTS)]
    alone = min(float(s[0][1]) for s in starts)
    count = 1 << 22
    rows = [["grain", r[1], min(float(s[i][2]) for s in starts), alone * int(r[1]) / count] for i, r in enumerate(starts[0]) if r[0] == "grain"]
    print(f"    on one thread, in one piece: {alone / 1000:.2f} ms\n      a piece is        it takes      the loop     times faster")
    best = 0.0
    got = {}
    for r in rows:
        if r[0] == "grain":
            g, t, each = int(r[1]), float(r[2]), float(r[3])
            got[g] = alone / t
            best = max(best, alone / t)
            print(f"    {g:9,d} sums {each:9.3f} us {t / 1000:9.2f} ms     {alone / t:6.2f}")
    check(got[1] < 1.0, "B: cut into single sums it is slower than one thread")
    check(best > 0.6 * THREADS, f"B: cut well it is more than {0.6 * THREADS:.1f} times faster")


def frame(build):
    rule("§6  THE LANTERN'S FRAME")
    names = ("sky", "shadow", "collect", "draw", "post", "all")
    rows = {}
    print("    threads    bake s " + "".join(f"{n:>9s}" for n in names) + "    times faster")
    for t in range(1, THREADS + 1):
        tries = []
        for _ in range(STARTS):
            out = must([f"{build}/demos/gltf_view", "--model", "lantern.glb", "--env", "--hdr", "--bloom", "--threads", str(t), "--bench", "15"], f"{build}/demos")
            tries.append([float(re.search(r"([\d.]+) s on", out).group(1))] + [float(re.search(rf"{n} ([\d.]+)", out).group(1)) for n in names[:-1]])
        rows[t] = [min(column) for column in zip(*tries)]
        rows[t].append(sum(rows[t][1:]))
        print(f"    {t:7d} {rows[t][0]:9.2f} " + "".join(f"{x:9.2f}" for x in rows[t][1:]) + f"      {rows[1][-1] / rows[t][-1]:5.2f}")
    shared = rows[1][1] + rows[1][4] + rows[1][5]
    alone = rows[1][2] + rows[1][3]
    for what, serial in (("sky and draw shared, post not", alone + rows[1][5]), ("all three shared", alone)):
        total = rows[1][-1]
        print(f"    {what:30s} {serial:6.2f} ms cannot be shared: at best {total / (serial + (total - serial) / THREADS):.2f} times on {THREADS} threads, {total / serial:.1f} on any number")
    check(rows[1][-1] / rows[THREADS][-1] > 0.5 * THREADS, f"C: {THREADS} threads draw the frame more than {0.5 * THREADS:.0f} times faster")
    check(rows[1][0] / rows[THREADS][0] > 0.7 * THREADS, "C: and bake nearly as many times faster as there are threads")
    check(shared > alone, "C: most of the frame can be shared")


def bands(build):
    rule("§4  EQUAL SHARES, OR BANDS ON DEMAND")
    out = {}
    alone = []
    for _ in range(STARTS):
        for r in Program.run(build, "bands"):
            if r[0] in ("alone", "one", "shares", "bands"):
                if r[0] == "alone":
                    alone.append(float(r[1]) / 1000)
                if r[0] not in out or float(r[1]) < out[r[0]]["us"]:
                    out[r[0]] = {"us": float(r[1]), "work": [dict(zip(("thread", "start", "end", "row"), map(float, x.split(":")))) for x in r[2:]]}
            elif r[0] == "triangles":
                size = int(r[1])
    print(f"    {size:,d} triangles, 960 x 540, {THREADS} threads, best of 40 in each of {STARTS} starts")
    print(f"    one thread in one piece, start by start: {'  '.join(f'{x:.1f}' for x in alone)} ms")
    for how, d in out.items():
        busy = [sum(w["end"] - w["start"] for w in d["work"] if w["thread"] == t) for t in range(THREADS)]
        name = {"alone": "one thread, in one piece", "one": "one thread, in bands", "shares": "equal shares", "bands": "bands on demand"}[how]
        print(f"    {name:25s} {len(d['work']):3d} piece(s) {d['us'] / 1000:7.2f} ms   {out['alone']['us'] / d['us']:5.2f} times faster   busy: "
              + "  ".join(f"{100 * b / d['us']:3.0f} %" for b in busy))
    with open(f"{ROOT}/scratch/l94_bands.json", "w", encoding="utf-8") as fh:
        json.dump(out, fh)
    check(out["bands"]["us"] < out["shares"]["us"], "D: bands taken as each thread is ready beat equal shares")


def memory(build):
    rule("§6  A LOOP THAT COMPUTES, AND ONE THAT ONLY MOVES MEMORY")
    rows = [[float(x) for x in r[1:]] for r in Program.run(build, "memory") if r[0] == "threads"]
    for t, copy, compute in rows:
        print(f"    {int(t)} thread(s)   copy 256 MB {copy / 1000:7.1f} ms ({rows[0][1] / copy:4.2f} times)    compute {compute / 1000:7.1f} ms ({rows[0][2] / compute:4.2f} times)")
    check(rows[0][1] / rows[-1][1] < rows[0][2] / rows[-1][2], "E: copying gains less than computing, on this machine only a little less")


def sums(build):
    rule("§7  TWO HUNDRED THOUSAND FLOATS, ADDED TWO HUNDRED TIMES")
    r = next(x for x in Program.run(build, "sums") if x[0] == "sums")
    print(f"    each part added when it is ready: {r[1]} different sums, from {r[3]} to {r[4]}")
    print(f"    parallel_reduce:                  {r[2]}, always {r[5]}")
    check(int(r[1]) > 1, "F: adding in the order they finish gives many answers")
    check(int(r[2]) == 1, "F: joining in order gives one")


def pictures(build):
    rule("§7  THE SAME PICTURE ON ANY NUMBER OF THREADS")
    shots = (["--model", "lantern.glb", "--env", "--hdr", "--bloom"], ["--alpha", "--mips", "--aa", "2"], ["--shadow", "1024", "--cascades", "3", "--lights"], ["--bumps", "6"])
    same = True
    with tempfile.TemporaryDirectory(prefix="v94p_") as tmp:
        for s in shots:
            seen = set()
            for t in (1, 2, 3, 4, 7, 16):
                must([f"{build}/demos/gltf_view", *s, "--threads", str(t), "--shot", f"{tmp}/x.ppm"], f"{build}/demos")
                with open(f"{tmp}/x.ppm", "rb") as fh:
                    seen.add(hashlib.sha256(fh.read()).hexdigest()[:12])
            print(f"    gltf_view {' '.join(s):48s} on 1, 2, 3, 4, 7 and 16 threads: {', '.join(sorted(seen))}")
            same = same and len(seen) == 1
    check(same, "G: byte for byte")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parts = (("cost", cost), ("grain", grain), ("frame", frame), ("bands", bands), ("memory", memory), ("sums", sums), ("pictures", pictures))
    for name, _ in parts:
        ap.add_argument(f"--{name}", action="store_true")
    ap.add_argument("--build", default="build")
    args = ap.parse_args()
    build = os.path.abspath(args.build)
    if not os.path.exists(f"{build}/tests/link.txt"):
        sys.exit(f"verify_94: {build} has no tests in it; build the project first")
    for f in [f for name, f in parts if getattr(args, name)] or [f for _, f in parts]:
        f(build)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
