#!/usr/bin/env python3
"""scratch/verify_912.py — the measurements behind Lesson 9.12. Linux.

Run from the repository root after

    cmake --build build                                                                     (RelWithDebInfo)
    cmake -S . -B build-ship -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENGINE_SHIP=ON
    cmake --build build-ship --target package_world

    python3 scratch/verify_912.py --just      A  what the program in the build directory needs, and tells        §1
    python3 scratch/verify_912.py --room      B  the same program, and the package, on clean systems             §1, §4
    python3 scratch/verify_912.py --size      C  where the bytes are                                             §5
    python3 scratch/verify_912.py --lines     D  from an address to a line, with the symbols that we kept        §5
    python3 scratch/verify_912.py --crash     E  what is in the log when a program crashes, and what a line costs  §6
    python3 scratch/verify_912.py --outside   F  a program that was compiled by other rules                      §7

B needs Docker, and is skipped without it. It also looks at a package that was built on Debian 12, if there is
one: --old build-old (the lesson says how to make it).
"""
import argparse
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
TMP = tempfile.mkdtemp(prefix="verify_912_")
ROOMS = ["debian:11", "ubuntu:22.04", "debian:12", "ubuntu:24.04", "debian:13"]


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def run(cmd, **kw):
    kw.setdefault("timeout", 300)
    return subprocess.run(cmd, capture_output=True, text=True, errors="replace", **kw)


def out(cmd, **kw):
    p = run(cmd, **kw)
    if p.returncode:
        sys.exit(f"verify_912: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout


def glibc(path):
    return ".".join(map(str, max(tuple(map(int, v.split("."))) for v in re.findall(r"GLIBC_([\d.]+)", out(["objdump", "-p", path])))))


def box(build):
    found = [d for d in glob.glob(f"{build}/packages/World-*") if os.path.isdir(d) and not d.endswith("-symbols")]
    return found[0] if found else None


def just(a):
    rule("A. THE PROGRAM IN THE BUILD DIRECTORY")
    exe = f"{a.build}/demos/world"
    said = out(["objdump", "-p", exe])
    runpath = re.search(r"R(?:UN)?PATH\s+(\S+)", said).group(1)
    data = open(exe, "rb").read()
    words = {w.decode("latin1") for w in re.findall(rb"[\x20-\x7e]{6,}", data)}
    ours = sorted(w for w in words if ROOT in w or os.path.abspath(a.build) in w)
    print(f"  it looks for SDL in one directory, and that is on this machine: {len(runpath)} characters, begins with {runpath[:5]}")
    print(f"  it needs glibc {glibc(exe)}; it is {len(data) / 1e6:.1f} MB; and {len(ours)} different texts in it say where it was built")
    check(runpath.startswith("/") and len(ours) > 10, "it is not a program that one could send to anybody")


def in_room(image, folder, command):
    return run(["docker", "run", "--rm", "--network", "none", "-v", f"{folder}:/given:ro", image, "bash", "-c", command])


def room(a):
    rule("B. ON CLEAN SYSTEMS")
    rooms = [r for r in ROOMS if shutil.which("docker") and run(["docker", "image", "inspect", r]).returncode == 0]
    if "ubuntu:22.04" not in rooms:
        print("  skipped: needs Docker, and `docker pull ubuntu:22.04`. The others that I know: " + ", ".join(ROOMS))
        return
    first = in_room("ubuntu:22.04", f"{a.build}/demos", "/given/world --shot /tmp/x.ppm")
    print("  the program from the build directory, on Ubuntu 22.04:")
    print("    " + (first.stdout + first.stderr).strip().splitlines()[0])
    check(first.returncode != 0, "without a package it does not start")

    boxes = [("built here", box(a.ship))] + ([("built on Debian 12", box(a.old))] if a.old and box(a.old) else [])
    started = {}
    for name, b in boxes:
        print(f"  the package, {name}: needs glibc {glibc(b + '/world')}")
        for r in rooms:
            has = in_room(r, b, "ldd --version").stdout.splitlines()[0].split()[-1]
            p = in_room(r, b, "/given/world --shot /tmp/x.ppm; cat ~/.local/share/World/log.txt")
            text = p.stdout + p.stderr
            started[name, r] = "[info] platform: World" in text
            wants = re.search(r"GLIBC_[\d.]+' not found", text)
            print(f"    {r:13} glibc {has:5} {'starts' if started[name, r] else wants.group(0).replace("'", "") if wants else text.strip().splitlines()[0]}")
    if len(boxes) == 2:
        p = in_room("ubuntu:22.04", boxes[1][1], "/given/world --shot /tmp/x.ppm; cat ~/.local/share/World/log.txt").stdout
        for ln in [x for x in p.splitlines() if x.startswith("[")][:3]:
            print("    " + ln)
        check(not started["built here", "ubuntu:22.04"] and started["built on Debian 12", "ubuntu:22.04"], "the older the system that builds, the more systems it runs on")
        check("no graphics driver" in p, "these rooms have no graphics driver, and the program says so")


def tree(path, *endings):
    return sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(path) for f in fs if not endings or f.endswith(endings))


def size(a):
    rule("C. WHERE THE BYTES ARE")
    b = box(a.ship)
    built = os.path.getsize(f"{a.ship}/demos/world")
    sdl = os.path.getsize(os.path.realpath(f"{a.ship}/_deps/sdl3-build/libSDL3.so.0"))
    shaders = f"{a.ship}/shaders"
    rows = [("world, as it was built", built), ("world, in the package", os.path.getsize(b + "/world")), ("SDL, as it was built", sdl), ("SDL, in the package", os.path.getsize(b + "/libSDL3.so.0")),
            ("assets", tree(b + "/assets")), ("shaders of all systems", tree(shaders)), ("shaders of this one", tree(b + "/shaders")),
            ("the archive", os.path.getsize(b + ".tar.gz")), ("the archive with the symbols", os.path.getsize(b + "-symbols.tar.gz"))]
    for name, n in rows:
        print(f"  {name:30} {n / 1e6:7.2f} MB")
    check(rows[1][1] < built / 5, "most of a program is a map for the debugger")


def lines(a):
    rule("D. FROM AN ADDRESS TO A LINE")
    b = box(a.ship)
    symbols = b + "-symbols/world.debug"
    row = next(r for r in out(["nm", "-C", symbols]).splitlines() if " t " in r.lower() and "engine::pick(" in r)
    address = hex(int(row.split()[0], 16) + 24)
    without = out(["addr2line", "-e", b + "/world", address]).strip()
    function, line = out(["addr2line", "-Cfe", symbols, address]).strip().splitlines()[:2]
    line = os.path.relpath(line.split(" ")[0], ROOT)
    print(f"  somebody writes: it crashed at {address}")
    print(f"  asked the program that they have: {without}")
    print(f"  asked the file that we have kept: {function.split('(')[0]}, {line}")
    note = out(["readelf", "-p", ".gnu_debuglink", b + "/world"])
    check(without.startswith("??") and "pick.cpp:" in line and "world.debug" in note, "nothing in one, the line in the other, and the first names the second")


PROGRAM = r"""
#include <engine/core/log.hpp>
#include <engine/platform/app.hpp>
#include <SDL3/SDL.h>
#include <chrono>
#include <cstdio>
#include <cstring>
using namespace engine;
static double us(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - a).count(); }
int main(int argc, char** argv)
{
    if (std::strcmp(argv[1], "crash") == 0)
    {
        SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority, const char*) {}, nullptr);
        (void)set_log_file(argv[2]);
        for (int i = 0; i < 20; ++i) { ENGINE_LOG_ERROR(log_core, "line %d", i); }
        volatile int* volatile nowhere = nullptr;
        *nowhere = 1;
    }
    if (std::strcmp(argv[1], "buffered") == 0)
    {
        SDL_IOStream* const io = SDL_IOFromFile(argv[2], "w");   // what 5.3 did
        for (int i = 0; i < 20; ++i) { SDL_IOprintf(io, "[error] core: line %d\n", i); }
        volatile int* volatile nowhere = nullptr;
        *nowhere = 1;
    }
    if (std::strcmp(argv[1], "cost") == 0)
    {
        char line[] = "[info] gpu: a line of a log is about as long as this one is\n";
        for (int kind = 0; kind < 3; ++kind)
        {
            SDL_IOStream* const io = SDL_IOFromFile(argv[2], "w");
            if (kind == 1) { std::setvbuf(static_cast<std::FILE*>(SDL_GetPointerProperty(SDL_GetIOProperties(io), SDL_PROP_IOSTREAM_STDIO_FILE_POINTER, nullptr)), nullptr, _IONBF, 0); }
            const int n = kind == 2 ? 300 : 30000;
            const auto a = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i) { SDL_WriteIO(io, line, sizeof line - 1); if (kind == 2) { SDL_FlushIO(io); } }
            std::printf("cost %.3f\n", us(a) / n);
            SDL_CloseIO(io);
        }
    }
}
"""

OUTSIDE = """
#include <engine/platform/main.hpp>
struct mine : engine::app { void on_frame(float) override {} };
ENGINE_MAIN(mine)
"""


def compile_one(build, text, name, *flags):
    with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
        w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/ui/world_editor.cpp")).split()
    system = [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]
    with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
        libraries = [x for x in fh.read().split("\n")[1].split(";") if x]
    with open(f"{TMP}/{name}.cpp", "w", encoding="utf-8") as fh:
        fh.write(text)
    return run(["c++", "-std=c++20", "-O2", *flags, "-w", f"-I{ROOT}/engine/include", *system, f"{TMP}/{name}.cpp", *libraries, "-o", f"{TMP}/{name}"])


def crash(a):
    rule("E. A CRASH AND ITS LOG")
    p = compile_one(a.build, PROGRAM, "crash", "-fno-exceptions", "-fno-rtti")
    if p.returncode:
        sys.exit(p.stderr[:1500])
    kept = {}
    for how in ("buffered", "crash"):
        r = run([f"{TMP}/crash", how, f"{TMP}/{how}.log"])
        with open(f"{TMP}/{how}.log", encoding="utf-8") as fh:
            kept[how] = (len(fh.readlines()), r.returncode)
    print(f"  twenty lines, and then a crash (signal {-kept['crash'][1]}). In the file: {kept['buffered'][0]} as in 5.3, and {kept['crash'][0]} now")
    cost = [float(x.split()[1]) for x in out([f"{TMP}/crash", "cost", f"{TMP}/cost.log"]).splitlines()]
    print(f"  a line costs {cost[0]:.2f} us in a buffer, {cost[1]:.2f} given to the system at once, and {cost[2]:.0f} if one waits for the disk")
    check(kept["buffered"][0] == 0 and kept["crash"][0] == 20 and cost[1] < 20, "everything is there, for a microsecond or so a line")


def outside(a):
    rule("F. BY OTHER RULES")
    bad = compile_one(a.build, OUTSIDE, "outside", "-frtti")
    good = compile_one(a.build, OUTSIDE, "outside", "-fno-rtti")
    line = next((ln for ln in bad.stderr.splitlines() if "undefined reference" in ln), "").split(": ")[-1]
    print(f"  a class made from engine::app, compiled as compilers do it when nobody says anything: {line}")
    check(bad.returncode != 0 and "typeinfo for engine::app" in line and good.returncode == 0, "with -fno-rtti, like the engine, it links")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--ship", default=os.path.join(ROOT, "build-ship"))
    ap.add_argument("--old")
    parts = {"just": just, "room": room, "size": size, "lines": lines, "crash": crash, "outside": outside}
    for name in parts:
        ap.add_argument("--" + name, action="store_true")
    a = ap.parse_args()
    a.build, a.ship = os.path.abspath(a.build), os.path.abspath(a.ship)
    a.old = a.old and os.path.abspath(a.old)
    for name, body in parts.items():
        if getattr(a, name) or not any(getattr(a, n) for n in parts):
            body(a)
    shutil.rmtree(TMP, ignore_errors=True)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return FAILURES != 0


if __name__ == "__main__":
    sys.exit(main())
