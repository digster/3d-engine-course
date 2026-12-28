#!/usr/bin/env python3
"""scratch/verify_98.py — the measurements behind Lesson 9.8.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_98.py --bytes     A  what becomes of a world that is saved as it lies in memory   §1
    python3 scratch/verify_98.py --picture   B  the courtyard from the file, and one bit of its camera       §4
    python3 scratch/verify_98.py --digits    C  how many digits a float needs                                §4
    python3 scratch/verify_98.py --country   D  numbers in Germany (needs `localedef`)                       §4
    python3 scratch/verify_98.py --diff      E  what version control shows                                   §3
    python3 scratch/verify_98.py --damage    F  ten thousand files with one wrong character                  §7
    python3 scratch/verify_98.py --full      G  a disk that is full in the middle of saving (Linux, macOS)   §8
    python3 scratch/verify_98.py --speed     H  twenty thousand things, written and read                     §9

B needs a graphics card, or Mesa's lavapipe, and the compiled shaders beside the programs.
"""
import argparse
import difflib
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
TMP = tempfile.mkdtemp(prefix="verify_98_")
SCENE = os.path.join(ROOT, "assets", "world.scene")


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
        sys.exit(f"verify_98: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout


PROGRAM = r"""
#include <engine/asset/asset_store.hpp>
#include <engine/core/arena.hpp>
#include <engine/core/log.hpp>
#include <engine/core/text_tree.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/obj.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/scene/scene_file.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <clocale>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
using namespace engine;
using clk = std::chrono::steady_clock;
static double ms(clk::time_point a) { return std::chrono::duration<double, std::milli>(clk::now() - a).count(); }
struct spin { vec3 axis{0.0f, 1.0f, 0.0f}; float speed = 0.5f; };

struct level
{
    ecs::registry world;
    asset_store store{search_path{}};
    component_types types;
    level()
    {
        store.paths().add_root("assets");
        add_engine_components(types);
        types.add<spin>("spin", {field<&spin::axis>("axis"), field<&spin::speed>("speed")});
        (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        (void)store.insert_mesh("torus", make_torus(8, 4, 0.55f, 0.16f));
        (void)store.insert_mesh("pane", with_normals(quad_mesh(), normal_style::flat));
    }
    std::string text() { scene_report r; return write_scene(world, store, types, r); }
};
static std::string whole(const char* path) { std::ifstream f(path, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }

// A world written as its bytes lie in memory, and read by the same program after somebody has
// changed the order in which it makes its shapes.
static void bytes()
{
    asset_store first{search_path{}};
    const mesh_handle cube = first.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
    (void)first.insert_mesh("torus", make_torus(8, 4, 0.55f, 0.16f));
    renderable r;
    r.mesh = cube;
    unsigned char file[sizeof(renderable)];
    std::memcpy(file, &r, sizeof r);

    asset_store second{search_path{}};
    (void)second.insert_mesh("torus", make_torus(8, 4, 0.55f, 0.16f));
    (void)second.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
    renderable back;
    std::memcpy(&back, file, sizeof back);
    std::printf("bytes %zu %u %s\n", sizeof r, cube.bits, std::string(second.name_of(back.mesh)).c_str());
}

static void digits()
{
    unsigned s = 1;
    long n = 0, good[10]{};
    double shortest = 0.0, nine = 0.0;
    for (int i = 0; i < 300000; ++i)
    {
        s = s * 1664525u + 1013904223u;
        const float v = static_cast<float>(static_cast<int>(s >> 8) - (1 << 23)) * (10.0f / 8388608.0f);   // -10 to 10, as in a level
        ++n;
        for (int d = 6; d <= 9; ++d)
        {
            char b[40];
            const int len = std::snprintf(b, sizeof b, "%.*g", d, static_cast<double>(v));
            good[d] += std::strtof(b, nullptr) == v;
            if (d == 9) { nine += len; }
        }
        if (i < 50000) { text_writer w; shortest += static_cast<double>(w.node("x").number(v).take().size()) - 3.0; }
    }
    std::printf("digits %.2f %.2f %.2f %.2f %.2f %.2f\n", 100.0 * good[6] / n, 100.0 * good[7] / n, 100.0 * good[8] / n, 100.0 * good[9] / n, shortest / 50000, nine / n);
}

static void country()
{
    const char* const got = std::setlocale(LC_ALL, "de_DE.UTF-8");
    if (got == nullptr) { std::printf("country none\n"); return; }
    char b[40];
    std::snprintf(b, sizeof b, "%.6g", 1.5);
    mesh_data torus;
    const obj_report o = load_obj("assets/torus.obj", torus);
    level l;
    const scene_report r = read_scene(whole("assets/world.scene"), l.world, l.store, l.types);
    std::printf("country %s %g %d %d %d %d\n", b, std::strtod("1.5", nullptr) * 10.0, o.ok() ? 1 : 0, static_cast<int>(torus.vertices.size()), static_cast<int>(r.problems.size()), l.text() == whole("assets/world.scene") ? 1 : 0);
}

static void damage()
{
    const std::string good = whole("assets/world.scene");
    unsigned s = 11;
    const auto roll = [&](unsigned n) { s = s * 1664525u + 1013904223u; return (s >> 8) % n; };
    int refused = 0, reported = 0, silent = 0, same = 0;
    for (int i = 0; i < 10000; ++i)
    {
        std::string bad = good;
        const std::size_t at = roll(static_cast<unsigned>(bad.size()));
        const char was = bad[at];
        while (bad[at] == was) { bad[at] = "abcdefghijklmnopqrstuvwxyz0123456789 .-\n{}\""[roll(43)]; }
        ecs::registry w;
        static level l;
        const scene_report r = read_scene(bad, w, l.store, l.types);
        if (r.entities == 0) { ++refused; }
        else if (!r.ok()) { ++reported; }
        else { scene_report q; (write_scene(w, l.store, l.types, q) == good ? same : silent)++; }
    }
    std::printf("damage %d %d %d %d\n", refused, reported, silent, same);
}

static void full(const char* how, const char* path)
{
#ifdef SIGXFSZ
    std::signal(SIGXFSZ, SIG_IGN);   // with it ignored, writing too much is an error like that of a full disk
#endif
    level l;
    (void)read_scene(whole("assets/world.scene"), l.world, l.store, l.types);
    bool ok = false;
    if (std::string(how) == "over") { const std::string t = l.text(); ok = SDL_SaveFile(path, t.data(), t.size()); }
    else { ok = save_scene(path, l.world, l.store, l.types); }
    std::printf("full %d\n", ok ? 1 : 0);
}

static void speed()
{
    constexpr int n = 20000;
    level l;
    const mesh_handle cube = l.store.find_mesh("cube");
    double best[4] = {1e9, 1e9, 1e9, 1e9};
    std::size_t size = 0;
    for (int k = 0; k < 7; ++k)
    {
        ecs::registry w;
        auto a = clk::now();
        for (int i = 0; i < n; ++i)
        {
            const ecs::entity e = w.create();
            const float x = 2.39996f * static_cast<float>(i), r = 0.1f * std::sqrt(static_cast<float>(i));
            ecs::add_hierarchy_components(w, e, {.position = {r * std::cos(x), 0.02f, r * std::sin(x)}, .scale = {0.04f, 0.04f, 0.04f}});
            renderable q;
            q.mesh = cube;
            q.mat.tint = 0xff123456u;
            w.add(e, q);
        }
        best[0] = std::min(best[0], ms(a));
        scene_report rep;
        a = clk::now();
        const std::string text = write_scene(w, l.store, l.types, rep);
        best[1] = std::min(best[1], ms(a));
        arena m;
        a = clk::now();
        (void)parse_text(text, m);
        best[2] = std::min(best[2], ms(a));
        ecs::registry w2;
        a = clk::now();
        (void)read_scene(text, w2, l.store, l.types);
        best[3] = std::min(best[3], ms(a));
        size = text.size();
    }
    double yard = 1e9;
    const std::string t = whole("assets/world.scene");
    for (int k = 0; k < 20; ++k) { ecs::registry w; const auto a = clk::now(); (void)read_scene(t, w, l.store, l.types); yard = std::min(yard, ms(a)); }
    std::printf("speed %.2f %.1f %.1f %.1f %.1f %.2f\n", static_cast<double>(size) / 1.0e6, best[0], best[1], best[2], best[3], yard);
}

int main(int argc, char** argv)
{
    (void)set_log_levels("error");
    const std::string what = argv[1];
    if (what == "bytes") { bytes(); }
    if (what == "digits") { digits(); }
    if (what == "country") { country(); }
    if (what == "damage") { damage(); }
    if (what == "full" && argc > 3) { full(argv[2], argv[3]); }
    if (what == "speed") { speed(); }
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
            must(["c++", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include", *system, f"{TMP}/p.cpp", *libraries, "-o", cls.exe])
        return cls.exe

    @classmethod
    def run(cls, build, *args, env=None):
        out = must([cls.path(build), *args], env={**QUIET, **(env or {})})
        return next(ln for ln in out.split("\n") if ln.startswith(args[0])).split()[1:]


def bytes_(build):
    rule("A. SAVED AS IT LIES IN MEMORY")
    size, bits, name = Program.run(build, "bytes")
    print(f"  a renderable is {size} bytes, and the four of its mesh are the number {bits}, which means 'cube'")
    print(f"  read by a program that makes its torus first, the same number means '{name}'")
    check(name == "torus", "every box in the level has become a ring")


def picture(build):
    rule("B. THE COURTYARD FROM ITS FILE")
    demos = f"{build}/demos"
    if not os.path.exists(f"{demos}/shaders/scene.frag.json"):
        print("  skipped: no compiled shaders")
        return
    env = {**QUIET, "SDL_VIDEODRIVER": "offscreen"}

    def shot(scene, name):
        must([f"{demos}/world", "--scene", scene, "--shot", f"{TMP}/{name}.ppm", "--save", f"{TMP}/{name}.scene"], demos, env)
        with open(f"{TMP}/{name}.ppm", "rb") as fh:
            return fh.read()
    one = shot("world.scene", "one")
    with open(SCENE, encoding="utf-8") as fh:
        text = fh.read()
    with open(f"{TMP}/one.scene", encoding="utf-8") as fh:
        check(fh.read() == text, f"read and written again, {len(text)} bytes are the same")
    # One unit in the last place of the camera's angle: 40.000002 degrees, or 40.
    changed = f"{demos}/assets/verify_98.scene"
    try:
        with open(changed, "w", encoding="utf-8") as fh:
            fh.write(text.replace("fovy 40.000002", "fovy 40"))
        two = shot("verify_98.scene", "two")
    finally:
        os.remove(changed)
    d = [abs(a - b) for a, b in zip(one, two)]
    print(f"  the camera's angle a millionth of a degree smaller: {sum(x > 0 for x in d)} bytes of the picture change, one of them by {max(d)}")
    check(any(d), "the last digit of a number can be seen")


def digits(build):
    rule("C. HOW MANY DIGITS A FLOAT NEEDS")
    six, seven, eight, nine, shortest, always = map(float, Program.run(build, "digits"))
    print(f"  numbers that come back as they were, with 6 digits: {six:.1f} %, 7: {seven:.1f}, 8: {eight:.1f}, 9: {nine:.1f}")
    print(f"  characters for a number, on average: {always:.1f} with nine digits always, {shortest:.1f} with as many as it needs")
    check(six < 50 and nine == 100, "six are not enough, and nine always are")


def country(build):
    rule("D. NUMBERS IN GERMANY")
    if shutil.which("localedef") is None:
        print("  skipped: no localedef")
        return
    os.makedirs(f"{TMP}/locale")
    subprocess.run(["localedef", "-i", "de_DE", "-f", "UTF-8", f"{TMP}/locale/de_DE.UTF-8"], capture_output=True, check=False)
    got = Program.run(build, "country", env={"LOCPATH": f"{TMP}/locale"})
    if got[0] == "none":
        print("  skipped: the German locale could not be made")
        return
    shown, times, ok, vertices, problems, same = got
    print(f"  printf writes 1.5 as {shown}, and strtod reads '1.5' as {float(times) / 10:g}")
    print(f"  our OBJ loader in that country: {'loads' if ok == '1' else 'refuses'} the torus ({vertices} vertices)")
    check(shown == "1,5" and float(times) == 10, "both of them follow the country")
    check(problems == "0" and same == "1", "the scene is read and written as everywhere else")


def diff(build):
    rule("E. WHAT VERSION CONTROL SHOWS")
    with open(SCENE, encoding="utf-8") as fh:
        text = fh.read()

    def changed(a, b):
        return sum(ln[0] in "+-" and ln[:3] not in ("+++", "---") for ln in difflib.unified_diff(a.split("\n"), b.split("\n"), lineterm="", n=0))
    moved = text.replace("position 1.5 0.6 1.2", "position 1.5 0.6 1.4")
    print(f"  the lantern moved by 20 cm: {changed(text, moved)} lines, the old one and the new")
    check(changed(text, moved) == 2, "one fact, one line")

    def numbered(t):   # as if every entity had a number instead of a name
        n = iter(range(10**6))
        return re.sub(r"^( *)entity.*$", lambda m: f"{m.group(1)}entity {next(n)} {{", t, flags=re.M)
    more = text.replace("entity floor {", "entity {\n    transform\n}\n\nentity floor {")
    a, b = changed(text, more), changed(numbered(text), numbered(more))
    print(f"  something new at the beginning: {a} lines with names, and {b} if the entities were numbered")
    check(b > 10 * a, "numbers move when something is put before them")


def damage(build):
    rule("F. ONE WRONG CHARACTER")
    refused, reported, silent, same = map(int, Program.run(build, "damage"))
    print(f"  of 10000 files: {refused} cannot be read, {reported} are read with a complaint and its line,")
    print(f"  {same} mean what they meant, and {silent} mean something else and nobody can tell")
    check(refused + reported + silent + same == 10000, "and no file brought the program down")


def full(build):
    rule("G. THE DISK IS FULL")
    if os.name == "nt":
        print("  skipped: ulimit")
        return
    exe = Program.path(build)
    left = {}
    for how in ("over", "beside"):
        path = f"{TMP}/{how}.scene"
        shutil.copy(SCENE, path)
        p = subprocess.run(["bash", "-c", f"ulimit -f 8; exec '{exe}' full {how} '{path}'"], cwd=ROOT, env=QUIET, capture_output=True, text=True, check=False)
        left[how] = os.path.getsize(path)
        print(f"  {'written over the old one' if how == 'over' else 'written beside it, then moved'}: {'reports a failure' if 'full 0' in p.stdout else 'NO FAILURE'}, and {left[how]} bytes of the level are left")
    size = os.path.getsize(SCENE)
    check(left["over"] < size, "written over the old one, half a level is left and no whole one")
    check(left["beside"] == size and not os.path.exists(f"{TMP}/beside.scene.new"), "written beside it, the old one is as it was, and nothing lies about")


def speed(build):
    rule("H. TWENTY THOUSAND THINGS")
    size, code, wrote, parsed, read, yard = map(float, Program.run(build, "speed"))
    print(f"  made by code {code:.1f} ms; written {wrote:.1f} ms, {size:.1f} MB; read {read:.1f} ms, of which the text into a tree {parsed:.1f}")
    print(f"  the courtyard itself: {1000 * yard:.0f} us")
    check(read < 500, "a level is read faster than its first texture")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"bytes": bytes_, "picture": picture, "digits": digits, "country": country, "diff": diff, "damage": damage, "full": full, "speed": speed}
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
