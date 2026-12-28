#!/usr/bin/env python3
"""scratch/verify_92.py — the measurements behind Lesson 9.2.

Run from the repository root after `cmake --build build` (RelWithDebInfo). Each part is
independent, and none takes much more than a minute on four cores:

    python3 scratch/verify_92.py --suite       A  the suite itself: size, time, order    §3
    python3 scratch/verify_92.py --census      B  the harnesses the pages have printed   §1
    python3 scratch/verify_92.py --mutants     C  fifty planted bugs                     §5
    python3 scratch/verify_92.py --coverage    D  which lines the unit tests run         §5
    python3 scratch/verify_92.py --golden      E  what a golden forgives                 §6
    python3 scratch/verify_92.py --pictures    F  which planted bugs a picture shows     §6
    python3 scratch/verify_92.py --fused       G  the ray that fell through on a Mac     §5
    python3 scratch/verify_92.py --elsewhere   H  the pictures with another sinf         §6

B builds each lesson's harness from its page's own listing (the pins in scratch/) against
today's engine. That is why most of what fails there is not a bug.
"""
import argparse
import gzip
import glob
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECKS = FAILURES = 0
JOBS = os.cpu_count() or 2
HEADLESS = {"SDL_VIDEODRIVER": "dummy", **os.environ, "SDL_AUDIODRIVER": "dummy"}   # B's GPU halves want a real driver


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}")


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def run(cmd, timeout=120, cwd=ROOT, env=None):
    try:
        p = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors="replace", timeout=timeout)
        return p.returncode, p.stdout + p.stderr
    except subprocess.TimeoutExpired:
        return 124, "timed out"


def deps(build):
    """Include flags for SDL and friends, wherever this build found them."""
    with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
        command = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/gfx/gltf.cpp"))
    w = command.split()
    return [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]


def link_line(build):
    with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
        return [x for x in fh.read().split("\n")[1].split(";") if x]


# ---- A ---------------------------------------------------------------------------

def suite(build):
    rule("§3  THE SUITE")
    exe = f"{build}/tests/engine_tests"
    names = run([exe, "--list"])[1].split()
    groups = {}
    for n in names:
        groups.setdefault(n.split(".")[0], []).append(n)
    lines = {g: sum(1 for _ in open(f"{ROOT}/tests/unit/{g}.cpp", encoding="utf-8")) for g in groups}
    for g, tests in sorted(groups.items()):
        t0 = time.time()
        code, out = run([exe, g])
        m = re.search(r"(\d+) checks in ([\d.]+) s", out)
        print(f"    {g:8s} {len(tests):3d} tests {lines[g]:5d} lines {int(m.group(1)):9,d} checks {1000 * (time.time() - t0):7.0f} ms")
        check(code == 0, f"A: {g} passes")
    orders = [run([exe, "--shuffle", str(s)])[0] for s in range(1, 13)]
    check(not any(orders), "A: in twelve other orders as well: no test needs another to have run")
    code, out = run([exe, "math.a_quaternion_and_its_matrix_agree", "--seed", "12345"])
    check(code == 0 and " 2 checks" in out, "A: --seed runs one repetition of a random test")
    framework = sum(1 for f in ("check.hpp", "main.cpp") for line in open(f"{ROOT}/tests/unit/{f}", encoding="utf-8")
                    if line.strip() and not line.strip().startswith("//"))
    print(f"    the framework is {framework} lines that are not comments; the tests are {sum(lines.values())} in all")
    t0 = time.time()
    code, out = run(["ctest", "--test-dir", build, "-j", str(JOBS)])
    print(f"    everything, by ctest: {re.search(r'(\d+) tests? failed out of (\d+)', out).group(0)}, {time.time() - t0:.1f} s")
    check(code == 0, "A: and ctest agrees")


# ---- B ---------------------------------------------------------------------------

def census(build):
    rule("§1  THE HARNESSES THE PAGES HAVE PRINTED")
    pins = sorted(p for p in run(["git", "ls-files", "scratch"])[1].split() if re.search(r"/l\d+b?_.*verify_\d+b?\.cpp$", p))
    inc, tmp = deps(build), tempfile.mkdtemp(prefix="v92_")
    os.symlink(f"{ROOT}/assets", f"{tmp}/assets")
    if os.path.isdir(f"{build}/demos/shaders"):
        os.symlink(f"{build}/demos/shaders", f"{tmp}/shaders")

    def trial(pin):
        n = re.search(r"verify_(\d+b?)", pin).group(1)
        code, out = run(["c++", "-std=c++20", "-O1", "-w", "-Iengine/include", "-Idemos/common", "-Iscratch", *inc, pin,
                         f"{build}/demos/libdemo_common.a", *link_line(build), "-o", f"{tmp}/{n}"], 200)
        if code != 0:
            m = re.search(r"error: (.*)", out)
            return n, "does not build", 0, (m.group(1) if m else out)[:80]
        t0 = time.time()
        code, out = run([f"{tmp}/{n}"], 60, env=HEADLESS)
        m = re.search(r"(\d+)(?:/| of )(\d+) checks", out) or re.search(r"(\d+) checks", out)
        count = int(m.group(m.lastindex)) if m else len(re.findall(r"\[ *(?:PASS|ok) *\]", out))
        bad = [b for b in re.findall(r"(?:\[ *FAIL *\]|^ *FAIL ) *(.*)", out, re.M) if not re.match(r"\d+ checks", b)]
        gold = [b for b in bad if re.search(r"same size|BYTE-IDENTICAL|byte-identical|write_reference_shot|bytes . and it GREW", b)]
        size = [b for b in bad if re.search(r"exactly 32 bytes|whole material is", b)]
        why = ("a picture hashed on another machine" if gold and len(gold) + len(size) == len(bad) and not size
               else "a struct that has grown since, and that picture" if size and len(gold) + len(size) == len(bad) else "; ".join(b[:70] for b in bad[:2]))
        return n, "passes" if code == 0 else "fails", count, f"{why}   {time.time() - t0:.1f} s" if bad else f"{time.time() - t0:.1f} s"

    with ThreadPoolExecutor(JOBS) as pool:
        rows = list(pool.map(trial, pins))
    shutil.rmtree(tmp, ignore_errors=True)
    for verdict in ("does not build", "fails"):
        for n, v, count, why in sorted(rows, key=lambda r: (int(r[0].rstrip("b")[0]), int(r[0].rstrip("b")[1:]))):
            if v == verdict:
                print(f"    {n[0]}.{n[1:]:4s} {v:15s} {why}")
    tally = {v: sum(r[1] == v for r in rows) for v in ("passes", "fails", "does not build")}
    print(f"    {len(rows)} harnesses: {tally['passes']} pass, {tally['fails']} fail, {tally['does not build']} no longer build; "
          f"about {sum(r[2] for r in rows):,d} checks among those that run")
    check(tally["does not build"] > 0 and tally["passes"] > 10, "B: a program nobody runs stops being true")


# ---- C, D ------------------------------------------------------------------------

def mutants(build):
    rule("§5  FIFTY PLANTED BUGS")
    code, out = run([sys.executable, "tests/mutate.py", "--build", build], 600)
    print("\n".join("    " + line for line in out.strip().split("\n")))
    check(code == 0, "C: nothing survives that is not explained")


def coverage(build):
    rule("§5  THE LINES THE UNIT TESTS RUN")
    tmp, inc = tempfile.mkdtemp(prefix="v92c_"), deps(build)
    files = glob.glob(f"{ROOT}/engine/src/**/*.cpp", recursive=True) + glob.glob(f"{ROOT}/tests/unit/*.cpp")
    flags = ["-std=c++20", "-O1", "-fno-exceptions", "-fno-rtti", "--coverage", f"-I{ROOT}/engine/include", *inc]
    with ThreadPoolExecutor(JOBS) as pool:
        list(pool.map(lambda f: run(["g++", *flags, "-c", f, "-o", f"{tmp}/{os.path.relpath(f, ROOT).replace('/', '_')}.o"], 200), files))
    code, out = run(["g++", "--coverage", *glob.glob(f"{tmp}/*.o"), *link_line(build)[1:], "-o", f"{tmp}/t"])   # [0] is libengine.a
    if code:
        sys.exit(f"verify_92: the instrumented tests do not link:\n{out[-1500:]}")
    run([f"{tmp}/t"], env=HEADLESS)
    run(["sh", "-c", "gcov -j *engine_src*.gcda"], cwd=tmp)
    hit = {}
    for f in glob.glob(f"{tmp}/*.gcov.json.gz"):
        with gzip.open(f) as fh:
            for x in json.load(fh)["files"]:
                if "engine/src/" in x["file"]:
                    seen = hit.setdefault(x["file"].split("engine/src/")[1], {})
                    for line in x["lines"]:
                        seen[line["line_number"]] = seen.get(line["line_number"], 0) + line["count"]
    shutil.rmtree(tmp, ignore_errors=True)

    def share(names):
        a = sum(sum(c > 0 for c in hit[n].values()) for n in names)
        b = sum(len(hit[n]) for n in names)
        return a, b, 100.0 * a / max(b, 1)
    everything = share(hit)
    pure = share([n for n in hit if not n.startswith(("gfx/gpu", "platform", "ui"))])
    print(f"    all of engine/src                {everything[0]:6,d} of {everything[1]:6,d} lines  {everything[2]:5.1f} %")
    print(f"    without GPU, window and UI       {pure[0]:6,d} of {pure[1]:6,d} lines  {pure[2]:5.1f} %")
    names = ["gfx/draw_order.cpp", "core/fixed_step.cpp", "phys/gjk.cpp", "phys/solver.cpp", "gfx/raster.cpp", "gfx/clip.cpp", "gfx/font.cpp",
             "anim/import.cpp", "gfx/shadow.cpp"]
    for n in names:
        print(f"      {n:30s} {share([n])[2]:5.0f} %")
    check(20 < everything[2] < 60, "D: most lines are not run by any unit test")


# ---- E, F ------------------------------------------------------------------------

def read_ppm(path):
    with open(path, "rb") as fh:
        data = fh.read()
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
    return int(m.group(1)), int(m.group(2)), bytearray(data[m.end():])


def write_ppm(path, w, h, px):
    with open(path, "wb") as fh:
        fh.write(b"P6\n%d %d\n255\n" % (w, h) + bytes(px))


def golden(build):
    rule("§6  WHAT A GOLDEN FORGIVES")
    exe, gold = f"{build}/tests/golden_compare", f"{ROOT}/tests/golden/lantern.ppm"
    shot = f"{build}/tests/lantern.ppm"
    w, h, px = read_ppm(shot)
    tmp = tempfile.mkdtemp(prefix="v92g_")

    def judge(name, change, want):
        q = bytearray(px)
        change(q)
        write_ppm(f"{tmp}/x.ppm", w, h, q)
        code, out = run([exe, f"{tmp}/x.ppm", gold])
        off = float(re.search(r"average: ([\d.]+)", out).group(1))
        touched = sum(1 for a, b in zip(px, q) if a != b)
        print(f"    {name:46s} {touched:8,d} bytes differ   furthest average {off:6.3f}   {'same picture' if code == 0 else 'CHANGED'}")
        check((code == 0) == want, f"E: {name}: {'forgiven' if want else 'noticed'}")

    seed = [12345]

    def rnd():
        seed[0] = (seed[0] * 1103515245 + 12345) & 0x7FFFFFFF
        return seed[0] >> 8

    def noise(q):      # what another processor's rounding looks like
        for i in range(0, len(q)):
            if rnd() % 100 == 0:
                q[i] = min(255, max(0, q[i] + (1 if rnd() & 1 else -1)))

    def shift(q):      # everything one pixel to the right
        for y in range(h):
            a = y * w * 3
            q[a + 3:a + w * 3] = q[a:a + w * 3 - 3]

    def patch(size):
        def f(q):      # a square of wrong colour, on the plinth
            for y in range(200, 200 + size):
                for x in range(300, 300 + size):
                    q[(y * w + x) * 3] = 0
        return f

    judge("nothing", lambda q: None, True)
    judge("one byte in a hundred, up or down by a step", noise, True)
    judge("all of it one step brighter", lambda q: q.__setitem__(slice(None), bytes(min(255, v + 1) for v in q)), False)
    judge("all of it one pixel to the right", shift, False)
    judge("one pixel missing its red", patch(1), False)
    shutil.rmtree(tmp, ignore_errors=True)
    size = sum(os.path.getsize(f) for f in glob.glob(f"{ROOT}/tests/golden/*.ppm"))
    print(f"    twelve goldens are {size:,d} bytes in the repository")


def pictures(build):
    rule("§6  WHICH PLANTED BUGS A PICTURE SHOWS")
    sys.path.insert(0, f"{ROOT}/tests")
    import mutate
    with open(f"{ROOT}/tests/CMakeLists.txt", encoding="utf-8") as fh:
        shots = re.findall(r'^engine_golden\((\w+)\s+(\w+)\s+"([^"]*)"\)', fh.read(), re.M)
    demos = sorted({d for _, d, _ in shots})
    tmp = tempfile.mkdtemp(prefix="v92p_")
    os.symlink(f"{ROOT}/assets", f"{tmp}/assets")
    libs = [f"{build}/demos/libdemo_common.a", *link_line(build)]
    objects = {d: f"{build}/demos/CMakeFiles/{d}.dir/{d}/main.cpp.o" for d in demos}
    todo = [m for m in mutate.MUTANTS if m[0].startswith(mutate.SRC) and "audio" not in m[0]]
    shown = 0
    for path, old, new, what, _ in todo:
        flags, where = mutate.flags_of(build, path)
        src = f"{tmp}/{os.path.basename(path)}"
        with open(f"{ROOT}/{path}", encoding="utf-8") as fh:
            text = fh.read().replace(old, new, 1)
        with open(src, "w", encoding="utf-8") as fh:
            fh.write(text)
        code, out = run([*flags, "-I", f"{ROOT}/{os.path.dirname(path)}", "-c", src, "-o", f"{src}.o"], cwd=where)
        if code:
            sys.exit(out[:500])

        def one(demo):
            exe, seen = f"{tmp}/{demo}", []
            run(["c++", objects[demo], f"{src}.o", *libs, "-o", exe])                      # noqa: B023
            for name, d, args in shots:
                if d == demo:
                    code, _ = run([exe, *args.split(), "--shot", f"{tmp}/{name}.ppm"], 30, tmp, HEADLESS)
                    same = 1 if code else run([f"{build}/tests/golden_compare", f"{tmp}/{name}.ppm", f"{ROOT}/tests/golden/{name}.ppm"])[0]
                    seen += [name] if same else []
            return seen
        with ThreadPoolExecutor(JOBS) as pool:
            seen = [n for s in pool.map(one, demos) for n in s]
        shown += bool(seen)
        print(f"    {what[:60]:60s} {', '.join(seen[:4]) + (' and ' + str(len(seen) - 4) + ' more' if len(seen) > 4 else '') or '-'}", flush=True)
    shutil.rmtree(tmp, ignore_errors=True)
    print(f"    {shown} of {len(todo)} show in one of the twelve pictures")
    check(0 < shown < len(todo), "F: pictures catch some of them, and not most")


# Two million rays, each aimed at the edge two triangles share. How many hit neither?
LEAKS = r"""
#include <engine/phys/raycast.hpp>
#include <cstdint>
#include <cstdio>
using namespace engine;
using namespace engine::phys;
static std::uint32_t s = 2463534242u;
static float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s >> 8) / 16777216.0f * 2.0f - 1.0f; }
static vec3 vec(float k) { const float x = next(), y = next(), z = next(); return {k * x, k * y, k * z}; }
int main()
{
    int shots = 0, neither = 0, both = 0;
    float first = 0, second = 0;
    while (shots < 2000000)
    {
        const vec3 p = vec(3), q = vec(3), left = vec(3), right = p + q - left, across = cross(q - p, left - p);
        const vec3 aim = p + (q - p) * (0.5f + 0.45f * next()), from = aim + (across + vec(0.3f));
        if (length(across) < 0.5f) { continue; }
        ++shots;
        const triangle_ray r(ray_between(from, aim + (aim - from)));
        const bool a = raycast(r, triangle{p, q, left}).hit, b = raycast(r, triangle{q, p, right}).hit;
        neither += !a && !b;
        both += a && b;
    }
    const float a = 1.23f, b = 4.56f;
    volatile float x = a, y = b;
    first = x * y - y * x;
    second = y * x - x * y;
    std::printf("%d %d %d %g %g\n", shots, neither, both, static_cast<double>(first), static_cast<double>(second));
}
"""


def fused(build):
    rule("§5  ONE ROUNDING OR TWO")
    x86 = platform.machine() in ("x86_64", "AMD64")
    if x86 and "fma" not in open("/proc/cpuinfo", encoding="utf-8").read().split():
        print("    this processor has no fused multiply-add")
        return
    tmp, inc = tempfile.mkdtemp(prefix="v92f_"), deps(build)
    with open(f"{tmp}/leaks.cpp", "w", encoding="utf-8") as fh:
        fh.write(LEAKS)
    counts = {}
    for how in ("fast", "off"):
        flags = ["c++", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", f"-I{ROOT}/engine/include", *inc, *(["-mfma"] if x86 else []), f"-ffp-contract={how}"]
        code, out = run([*flags, f"{tmp}/leaks.cpp", f"{ROOT}/engine/src/phys/raycast.cpp", *link_line(build), "-o", f"{tmp}/{how}"])
        if code:
            sys.exit(out[:800])
        counts[how] = run([f"{tmp}/{how}"])[1].split()
        n, neither, both, a, b = counts[how]
        print(f"    {'fused' if how == 'fast' else 'as written':11s} {int(n):,d} rays at a shared edge: {int(neither):6,d} hit neither triangle, "
              f"{int(both):4,d} hit both;   xy - yx = {a}, yx - xy = {b}")
    shutil.rmtree(tmp, ignore_errors=True)
    check(int(counts["fast"][1]) > 0, "G: with one product fused, rays fall between two triangles")
    check(int(counts["off"][1]) == 0, "G: computed as written, none does")


# Another platform's mathematics library: the right answer, or, one time in four, its neighbour.
SHIM = r"""
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#define ELSEWHERE(name) \
    extern "C" float name(float x) { \
        static auto real = reinterpret_cast<float (*)(float)>(dlsym(RTLD_NEXT, #name)); \
        float y = real(x); std::uint32_t in, out; \
        std::memcpy(&in, &x, 4); std::memcpy(&out, &y, 4); \
        if ((in * 2654435761u) >> 30 == 0 && y != 0.0f) { ++out; std::memcpy(&y, &out, 4); } \
        return y; }
ELSEWHERE(sinf) ELSEWHERE(cosf) ELSEWHERE(tanf) ELSEWHERE(acosf) ELSEWHERE(expf) ELSEWHERE(logf)
extern "C" void sincosf(float x, float* s, float* c) { *s = sinf(x); *c = cosf(x); }
"""


def elsewhere(build):
    rule("§6  THE SAME PICTURES, WITH ANOTHER PLATFORM'S SINE")
    if not sys.platform.startswith("linux"):
        print("    only on Linux: it loads a library in front of the real one")
        return
    tmp = tempfile.mkdtemp(prefix="v92e_")
    with open(f"{tmp}/libm.cpp", "w", encoding="utf-8") as fh:
        fh.write(SHIM)
    code, out = run(["c++", "-std=c++20", "-shared", "-fPIC", "-O1", "-fno-builtin", f"{tmp}/libm.cpp", "-o", f"{tmp}/libm.so", "-ldl"])
    if code:
        sys.exit(out[:500])
    with open(f"{ROOT}/tests/CMakeLists.txt", encoding="utf-8") as fh:
        shots = re.findall(r'^engine_golden\((\w+)\s+(\w+)\s+"([^"]*)"\)', fh.read(), re.M)
    shots.append(("(ragdoll, --t 2)", "ragdoll", "--t 2"))

    def one(shot):
        name, demo, args = shot
        files = [f"{tmp}/{name.strip('()').replace(', --t ', '')}{k}.ppm" for k in "abg"]
        exe = [f"{build}/demos/{demo}", *args.split(), "--shot"]
        run([*exe, files[0]], 60, f"{build}/demos", HEADLESS)
        run([*exe, files[1]], 60, f"{build}/demos", {**HEADLESS, "LD_PRELOAD": f"{tmp}/libm.so"})
        run([f"{build}/tests/golden_compare", files[0], files[2], "--write"])
        code, said = run([f"{build}/tests/golden_compare", files[1], files[2]])
        return name, float(re.search(r"average: ([\d.]+)", said).group(1)), code
    with ThreadPoolExecutor(JOBS) as pool:
        rows = list(pool.map(one, shots))
    shutil.rmtree(tmp, ignore_errors=True)
    for name, off, code in rows:
        print(f"    {name:18s} furthest average {off:7.3f}   {'same picture' if code == 0 else 'CHANGED'}")
    check(all(code == 0 for _, _, code in rows[:-1]), "H: every golden holds still when sinf, cosf and four others are out by one")
    check(rows[-1][2] != 0, "H: and the ragdoll a second later does not")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parts = (("suite", suite), ("census", census), ("mutants", mutants), ("coverage", coverage), ("golden", golden), ("pictures", pictures), ("fused", fused), ("elsewhere", elsewhere))
    for name, _ in parts:
        ap.add_argument(f"--{name}", action="store_true")
    ap.add_argument("--build", default="build")
    args = ap.parse_args()
    chosen = [f for name, f in parts if getattr(args, name)] or [suite, golden]
    build = os.path.abspath(args.build)
    if not os.path.exists(f"{build}/tests/link.txt"):
        sys.exit(f"verify_92: {build} has no tests in it; build the project first, with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON")
    for f in chosen:
        f(build)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
