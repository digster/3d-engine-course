#!/usr/bin/env python3
"""scratch/verify_97.py — the measurements behind Lesson 9.7.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_97.py --frames    A  who asks for memory in a frame (Linux)           §1
    python3 scratch/verify_97.py --heap      B  what malloc costs, alone and between threads     §3
    python3 scratch/verify_97.py --tree      C  a hundred thousand nodes, heap and arena         §4
    python3 scratch/verify_97.py --jobs      D  a job that captures more than two pointers       §5
    python3 scratch/verify_97.py --loaders   E  reading files with fewer requests                §6
    python3 scratch/verify_97.py --kept      F  what the heap cannot give back (Linux, glibc)    §7
    python3 scratch/verify_97.py --frames2   G  an arena's first frames                          §4
    python3 scratch/verify_97.py --torn      H  a pointer kept too long, with the sanitizer      §8

Times are from the machine this ran on. A needs LD_PRELOAD and F asks glibc, so both are for Linux.
"""
import argparse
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
TMP = tempfile.mkdtemp(prefix="verify_97_")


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
        sys.exit(f"verify_97: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout + p.stderr


COUNTER = r"""
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <unistd.h>
static std::atomic<long> n{0}, bytes{0};
void* operator new(std::size_t s) { n.fetch_add(1); bytes.fetch_add(static_cast<long>(s)); return std::malloc(s); }
void* operator new(std::size_t s, std::align_val_t a) { n.fetch_add(1); bytes.fetch_add(static_cast<long>(s)); return std::aligned_alloc(static_cast<std::size_t>(a), (s + static_cast<std::size_t>(a) - 1) / static_cast<std::size_t>(a) * static_cast<std::size_t>(a)); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, std::align_val_t) noexcept { std::free(p); }
__attribute__((destructor)) static void bye() { char b[96]; const int k = std::snprintf(b, sizeof b, "\nnews %ld %ld\n", n.load(), bytes.load()); if (write(2, b, static_cast<std::size_t>(k))) {} }
"""

PROGRAM = r"""
#include <engine/anim/import.hpp>
#include <engine/core/arena.hpp>
#include <engine/core/block_pool.hpp>
#include <engine/core/jobs.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/obj.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#ifdef __GLIBC__
#include <malloc.h>
#endif
using namespace engine;
using clk = std::chrono::steady_clock;
static double ns(clk::time_point a) { return std::chrono::duration<double, std::nano>(clk::now() - a).count(); }
static std::atomic<long> g_news{0};
void* operator new(std::size_t s) { g_news.fetch_add(1, std::memory_order_relaxed); return std::malloc(s); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
static void* volatile g_sink;
template <class F> static double best(int reps, F&& f) { double b = 1e18; for (int i = 0; i < reps; ++i) { b = std::min(b, f()); } return b; }

static void heap()
{
    for (const std::size_t s : {std::size_t{16}, std::size_t{64}, std::size_t{1024}, std::size_t{65536}})
    {
        std::printf("pair %zu %.1f\n", s, best(9, [&] { const auto a = clk::now(); for (int i = 0; i < 5000; ++i) { void* const p = std::malloc(s); g_sink = p; std::free(p); } return ns(a) / 5000; }));
    }
    // A thousand at once and then all of them back, so that nothing can be left out.
    constexpr int k = 1000;
    std::vector<void*> all(k);
    struct thing { double x[7]; };
    arena mem(std::size_t{1} << 20);
    block_pool<thing> pool;
    const double heap_ns = best(200, [&] { const auto a = clk::now(); for (void*& p : all) { p = std::malloc(56); } g_sink = &all; for (void* p : all) { std::free(p); } return ns(a) / k; });
    const double pool_ns = best(200, [&] { const auto a = clk::now(); for (void*& p : all) { p = pool.create(); } g_sink = &all; for (void* p : all) { pool.destroy(static_cast<thing*>(p)); } return ns(a) / k; });
    const double arena_ns = best(200, [&] { const auto a = clk::now(); for (void*& p : all) { p = mem.allocate(56, 8); } g_sink = &all; mem.reset(); return ns(a) / k; });
    std::printf("thousand %.1f %.1f %.1f\n", heap_ns, pool_ns, arena_ns);

    // One thread asks and another gives back, through a ring of a thousand places.
    std::vector<std::atomic<void*>> box(1024);
    for (auto& b : box) { b = nullptr; }
    constexpr int n = 200000;
    const auto hand_over = [&](auto&& make, auto&& drop) {
        const auto a = clk::now();
        std::thread other([&] { for (int i = 0; i < n; ++i) { void* p; while ((p = box[static_cast<std::size_t>(i & 1023)].exchange(nullptr, std::memory_order_acquire)) == nullptr) {} drop(p); } });
        for (int i = 0; i < n; ++i) { void* const p = make(); auto& b = box[static_cast<std::size_t>(i & 1023)]; while (b.load(std::memory_order_relaxed) != nullptr) {} b.store(p, std::memory_order_release); }
        other.join();
        return ns(a) / n;
    };
    static char dummy;
    std::vector<double> with, without;   // the middle of many, because the best is when the two hardly meet
    for (int r = 0; r < 31; ++r)
    {
        with.push_back(hand_over([] { return std::malloc(56); }, [](void* p) { std::free(p); }));
        without.push_back(hand_over([]() -> void* { return &dummy; }, [](void*) {}));
    }
    std::sort(with.begin(), with.end());
    std::sort(without.begin(), without.end());
    std::printf("handed %.0f %.0f %.0f %.0f\n", with[15], without[15], with[3], with[27]);
}

// What a file full of nested things becomes: 9.8 will read one.
struct node { const char* name; double value; node* first; node* next; };
static void tree()
{
    constexpr int n = 100000;
    unsigned s = 1;
    std::vector<int> parent(n);
    for (int i = 1; i < n; ++i) { s = s * 1664525u + 1013904223u; parent[static_cast<std::size_t>(i)] = static_cast<int>((s >> 8) % static_cast<unsigned>(i)); }
    const auto once = [&](auto&& make, auto&& end, double out[3]) {
        std::vector<node*> all(n);
        auto a = clk::now();
        for (int i = 0; i < n; ++i)
        {
            node* const x = make();
            *x = {"node", static_cast<double>(i), nullptr, nullptr};
            all[static_cast<std::size_t>(i)] = x;
            if (i > 0) { node* const p = all[static_cast<std::size_t>(parent[static_cast<std::size_t>(i)])]; x->next = p->first; p->first = x; }
        }
        out[0] = std::min(out[0], ns(a) / 1000);
        a = clk::now();
        double sum = 0.0;
        std::vector<node*> open{all[0]};
        while (!open.empty()) { node* const x = open.back(); open.pop_back(); sum += x->value; for (node* c = x->first; c != nullptr; c = c->next) { open.push_back(c); } }
        out[1] = std::min(out[1], ns(a) / 1000);
        g_sink = &sum;
        a = clk::now();
        end(all);
        out[2] = std::min(out[2], ns(a) / 1000);
    };
    double h[3] = {1e18, 1e18, 1e18}, m[3] = {1e18, 1e18, 1e18};
    arena mem(std::size_t{4} << 20);
    for (int k = 0; k < 9; ++k)
    {
        once([] { return new node; }, [](std::vector<node*>& all) { for (node* x : all) { delete x; } }, h);
        once([&] { return mem.make<node>(); }, [&](std::vector<node*>&) { mem.reset(); }, m);
    }
    std::printf("tree heap %.0f %.0f %.0f\ntree arena %.0f %.0f %.2f\n", h[0], h[1], h[2], m[0], m[1], m[2]);
}

static void jobs()
{
    const auto middle = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    for (const int threads : {2, 4})
    {
        job_system j(threads);
        const std::array<int, 10> more{};
        std::vector<double> with, without, nothing;
        long news = 0;
        for (int r = 0; r < 300; ++r)
        {
            for (int k = 0; k < 3; ++k)
            {
                const long before = g_news;
                const auto a = clk::now();
                job_group g;
                for (int i = 0; i < 1000; ++i)
                {
                    if (k == 0) { j.submit(g, std::function<void()>([more] { volatile int x = more[0]; (void)x; })); }   // as it was
                    if (k == 1) { j.submit(g, [more] { volatile int x = more[0]; (void)x; }); }
                    if (k == 2) { j.submit(g, [i] { volatile int x = i; (void)x; }); }
                }
                j.wait(g);
                (k == 0 ? with : k == 1 ? without : nothing).push_back(ns(a) / 1e6);
                if (k == 1) { news = g_news - before; }
            }
        }
        std::printf("jobs %d %.2f %.2f %.2f %ld\n", threads, middle(with), middle(without), middle(nothing), news);
    }
}

static void loaders()
{
    const auto count = [](auto&& f) { double b = 1e18; long n = 0; for (int i = 0; i < 15; ++i) { const long before = g_news; const auto a = clk::now(); f(); b = std::min(b, ns(a) / 1000); n = g_news - before; } return std::pair{n, b}; };
    gltf_scene_data file;
    (void)load_gltf("assets/mannequin.glb", file);
    const auto rig = count([&] { anim::imported_rig out; (void)anim::import_rig(file, 0, {}, out); });
    const auto obj = count([] { mesh_data m; (void)load_obj("assets/torus.obj", m); });
    const auto glb = count([] { gltf_scene_data d; (void)load_gltf("assets/lantern.glb", d); });
    std::printf("load rig %ld %.0f\nload obj %ld %.0f\nload glb %ld %.0f\n", rig.first, rig.second, obj.first, obj.second, glb.first, glb.second);
}

static void kept()
{
#ifdef __GLIBC__
    // Pages of ours that are really in memory, in MB.
    const auto held = [] {
        long pages = 0, resident = 0;
        if (std::FILE* const f = std::fopen("/proc/self/statm", "r")) { (void)!std::fscanf(f, "%ld %ld", &pages, &resident); std::fclose(f); }
        return static_cast<double>(resident) * 4096.0 / 1048576.0;
    };
    // A level: two hundred thousand small things of many sizes. And one in a hundred that outlives it.
    unsigned s = 7;
    const auto size = [&] { s = s * 1664525u + 1013904223u; return static_cast<std::size_t>(32 + (s >> 16) % 400); };
    std::vector<void*> level(200000), survivors(2000);
    const double start = held();
    for (std::size_t i = 0; i < level.size(); ++i)
    {
        const std::size_t n = size();
        level[i] = std::malloc(n);
        std::memset(level[i], 1, n);
        if (i % 100 == 0) { survivors[i / 100] = std::malloc(48); std::memset(survivors[i / 100], 1, 48); }
    }
    const double full = held() - start;
    for (void* p : level) { std::free(p); }
    const double after = held() - start;
    malloc_trim(0);
    const double trimmed = held() - start;
    std::printf("kept %.1f %.1f %.1f\n", full, after, trimmed);
    for (void* p : survivors) { std::free(p); }
    malloc_trim(0);
    const double again = held();
    double with = 0.0;
    {
        arena mem(std::size_t{1} << 20);
        for (std::size_t i = 0; i < level.size(); ++i)
        {
            const std::size_t n = size();
            std::memset(mem.allocate(n, 16), 1, n);
            if (i % 100 == 0) { survivors[i / 100] = std::malloc(48); std::memset(survivors[i / 100], 1, 48); }
        }
        with = held() - again;
    }
    std::printf("arena %.1f %.1f\n", with, held() - again);
    for (void* p : survivors) { std::free(p); }
#endif
}

static void first_frames()
{
    arena a(4096);
    for (int f = 0; f < 4; ++f)
    {
        const long before = g_news;
        for (int i = 0; i < 200; ++i) { (void)a.make_array<float>(static_cast<std::size_t>(20 + 7 * (i % 13))); }
        std::printf("frame %d %zu %zu %zu %ld\n", f, a.block_count(), a.used(), a.capacity(), static_cast<long>(g_news - before));
        a.reset();
    }
}

int main(int, char** argv)
{
    const std::string what = argv[1];
    if (what == "heap") { heap(); }
    if (what == "tree") { tree(); }
    if (what == "jobs") { jobs(); }
    if (what == "loaders") { loaders(); }
    if (what == "kept") { kept(); }
    if (what == "frames") { first_frames(); }
}
"""

TORN = r"""
#include <engine/core/arena.hpp>
#include <cstdio>
int main(int argc, char**)
{
    engine::arena frame;
    const auto names = frame.make_array<float>(8);
    names[3] = 1.5f;
    float* const kept = &names[3];
    frame.reset();                                       // the next frame
    if (argc > 1) { (void)frame.make_array<float>(8); }   // and somebody else's numbers
    std::printf("still %g\n", static_cast<double>(*kept));
}
"""


class Program:
    exe = None

    @classmethod
    def flags(cls, build):
        with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
            w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/gfx/gltf.cpp")).split()
        return ["-std=c++20", "-O2", "-g", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include",
                *[a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]]

    @classmethod
    def path(cls, build):
        if cls.exe is None:
            with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
                libraries = [x for x in fh.read().split("\n")[1].split(";") if x]
            with open(f"{TMP}/p.cpp", "w", encoding="utf-8") as fh:
                fh.write(PROGRAM)
            cls.exe = f"{TMP}/p"
            must(["c++", *cls.flags(build), f"{TMP}/p.cpp", *libraries, "-o", cls.exe])
        return cls.exe

    @classmethod
    def run(cls, build, what):
        return [ln.split() for ln in must([cls.path(build), what]).strip().split("\n") if ln.strip()]


def frames(build):
    rule("A. WHO ASKS FOR MEMORY IN A FRAME")
    if sys.platform != "linux":
        print("  skipped: this uses LD_PRELOAD")
        return
    with open(f"{TMP}/new.cpp", "w", encoding="utf-8") as fh:
        fh.write(COUNTER)
    must(["c++", "-shared", "-fPIC", "-O2", "-w", f"{TMP}/new.cpp", "-o", f"{TMP}/new.so"])
    demos = f"{build}/demos"

    def news(env, *cmd):
        out = must([f"{demos}/{cmd[0]}", *cmd[1:]], demos, {**QUIET, "LD_PRELOAD": f"{TMP}/new.so", **env})
        return tuple(map(int, re.search(r"\nnews (\d+) (\d+)", out).groups()))
    shot = ("--shot", f"{TMP}/x.ppm")
    rows = [("gltf_view", {}, ("--model", "lantern.glb", "--env", "--hdr", "--bloom", "--bench"), 10, 40, 1)]
    if os.path.exists(f"{demos}/shaders/scene.frag.json"):
        rows.append(("world", {"SDL_VIDEODRIVER": "offscreen"}, ("--many", "4000", "--bench"), 10, 40, 1))
    rows += [("collector", {}, (*shot, "--shot-steps"), 60, 600, 1)]
    rows += [(d, {}, (*shot, "--t"), 1, 3, 60) for d in ("bodies", "stack", "ragdoll", "character", "queries", "audio")]
    worst = 0.0
    print("  program       requests a frame     bytes a frame")
    for name, env, args, a, b, per in rows:
        x, y = news(env, name, *args, str(a)), news(env, name, *args, str(b))
        n, size = ((y[i] - x[i]) / ((b - a) * per) for i in (0, 1))
        worst = max(worst, n)
        print(f"  {name:12s} {n:12.1f} {size:20.0f}")
    check(worst < 5, f"no frame of ours asks more than {worst:.1f} times")


def heap(build):
    rule("B. WHAT MALLOC COSTS")
    rows = Program.run(build, "heap")
    for r in rows:
        if r[0] == "pair":
            print(f"  malloc and free, {int(r[1]):6d} bytes     {float(r[2]):6.1f} ns")
    print("  a thousand of 56 bytes, and then all of them back, for each:")
    a, p, m = map(float, next(r for r in rows if r[0] == "thousand")[1:])
    print(f"    malloc and free {a:.1f} ns, the pool {p:.1f}, the arena {m:.1f}")
    h, bare, low, high = map(float, next(r for r in rows if r[0] == "handed")[1:])
    print(f"  asked for here and given back on another thread: {h:.0f} ns ({low:.0f} to {high:.0f}), of which {bare:.0f} are the handing over")
    check(float(rows[1][2]) < 40, "asking and giving back on one thread is a matter of nanoseconds")
    check(p < a and m < a, "the pool and the arena are quicker, by nanoseconds")
    check(h - bare > 2.5 * float(rows[1][2]), "between two threads it costs several times that")


def tree(build):
    rule("C. A HUNDRED THOUSAND NODES")
    (_, _, *h), (_, _, *m) = Program.run(build, "tree")
    h, m = ([float(x) for x in v] for v in (h, m))
    print("              build      walk    give back      all")
    for name, v in (("heap", h), ("arena", m)):
        print(f"  {name:6s} {v[0]:9.0f} {v[1]:9.0f} {v[2]:12.1f} {sum(v):8.0f}   us")
    check(sum(m) < 0.75 * sum(h), f"with the arena all of it takes {100 * sum(m) / sum(h):.0f} % of the time")
    check(m[2] < 0.05 * h[2], "giving back is where it goes: one number, instead of a hundred thousand calls")


def jobs(build):
    rule("D. A JOB THAT CAPTURES FORTY BYTES")
    print("  threads    std::function    in the job    capturing 4 bytes    (us a job, of a thousand empty ones)")
    for _, t, a, b, c, news in Program.run(build, "jobs"):
        print(f"  {t:>7s} {a:>16s} {b:>13s} {c:>20s}    {news} requests")
        check(news == "0", f"on {t} threads a thousand jobs ask the heap for nothing")


def loaders(build):
    rule("E. READING FILES WITH FEWER REQUESTS")
    was = {"rig": (3757, 550), "obj": (1320, 1088)}   # measured with the engine before this lesson
    for _, what, n, us in Program.run(build, "loaders"):
        old = f"   (before: {was[what][0]} and {was[what][1]} us)" if what in was else ""
        print(f"  {what}: {int(n):5d} requests, {us} us{old}")
        if what == "rig":
            check(int(n) < 1000, "the importer asks a tenth as often")


def kept(build):
    rule("F. WHAT THE HEAP CANNOT GIVE BACK")
    rows = Program.run(build, "kept")
    if not rows:
        print("  skipped: this asks glibc")
        return
    full, after, trimmed = map(float, rows[0][1:])
    with_arena, left = map(float, rows[1][1:])
    print(f"  heap:  a level of {full:.1f} MB. Freed, but for one small thing in a hundred, the process still has {after:.1f};")
    print(f"         asked to tidy up (malloc_trim), {trimmed:.1f}")
    print(f"  arena: {with_arena:.1f} MB, and freed, {left:.1f}, with as many survivors elsewhere")
    check(after > 0.8 * full, f"one survivor in a hundred, and {100 * after / full:.0f} % of the level's memory stays with the process")
    check(left < 0.05 * with_arena, "the arena gives all of it back")


def first_frames(build):
    rule("G. AN ARENA'S FIRST FRAMES")
    rows = [tuple(map(int, r[1:])) for r in Program.run(build, "frames")]
    for f, blocks, used, capacity, news in rows:
        print(f"  frame {f}: {blocks} block(s), {used} bytes used of {capacity}")
    check(rows[0][1] > 1 and all(r[1] == 1 for r in rows[1:]), "several blocks in the first frame, and one in every other")


def torn(build):
    rule("H. A POINTER KEPT TOO LONG")
    with open(f"{TMP}/torn.cpp", "w", encoding="utf-8") as fh:
        fh.write(TORN)
    libraries = [x for x in open(f"{build}/tests/link.txt", encoding="utf-8").read().split("\n")[1].split(";") if x and "libengine" not in x and "libimgui" not in x]
    source = [f"{TMP}/torn.cpp", f"{ROOT}/engine/src/core/arena.cpp"]
    must(["c++", *Program.flags(build), *source, *libraries, "-o", f"{TMP}/torn"])
    quiet = must([f"{TMP}/torn"]).strip(), must([f"{TMP}/torn", "x"]).strip()
    print(f"  without a sanitizer: “{quiet[0]}”, as if nothing were wrong; and when the memory is used again: “{quiet[1]}”")
    p = subprocess.run(["c++", *Program.flags(build), "-fsanitize=address", *source, *libraries, "-o", f"{TMP}/torn_asan"], capture_output=True, text=True, check=False)
    if p.returncode:
        print("  skipped: no AddressSanitizer here")
        return
    p = subprocess.run([f"{TMP}/torn_asan"], capture_output=True, text=True, env=QUIET, check=False)
    said = next((ln for ln in p.stderr.split("\n") if "ERROR: AddressSanitizer" in ln), "")
    where = next((ln.strip() for ln in p.stderr.split("\n") if re.match(r"\s+#0 ", ln)), "")
    print("  with it:", re.sub(r"0x[0-9a-f]+", "0x…", said.split("on address")[0].split("==")[-1]).strip(), "at", re.sub(r".*/", "", where))
    check("use-after-poison" in said and "torn.cpp" in where, "AddressSanitizer stops at the line that reads the old page")
    check(quiet[0] == "still 1.5", "and without it nobody notices")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"frames": frames, "heap": heap, "tree": tree, "jobs": jobs, "loaders": loaders, "kept": kept, "frames2": first_frames, "torn": torn}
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
