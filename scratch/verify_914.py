#!/usr/bin/env python3
"""scratch/verify_914.py — the measurements behind Lesson 9.14.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_914.py --door      A  does the game use only what everybody may use?       §2
    python3 scratch/verify_914.py --play      B  a game, played                                       §6
    python3 scratch/verify_914.py --balance   C  how much time is enough?                             §6
    python3 scratch/verify_914.py --level     D  one number in a file, and the level cannot be won    §6
    python3 scratch/verify_914.py --tap       E  taps that nobody hears of                            §5
    python3 scratch/verify_914.py --cost      F  what a step costs, and a picture                     §7
    python3 scratch/verify_914.py --glue      G  what the two new pieces save                         §5

F also draws, if there is a graphics card (or Mesa's lavapipe) and compiled shaders.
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
sys.path.insert(0, os.path.join(ROOT, "tools"))
from cpp_reader import everything, read_header   # noqa: E402
GAME = f"{ROOT}/demos/lamplighter"
CHECKS = FAILURES = 0
TMP = tempfile.mkdtemp(prefix="verify_914_")


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def read(path):
    with open(path, encoding="utf-8") as fh:
        return fh.read()


def code_lines(text):
    return sum(1 for ln in text.split("\n") if ln.strip() and not ln.strip().startswith("//"))


PROGRAM = r"""
#include <game.hpp>
#include <engine/core/input.hpp>
#include <engine/core/log.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/scene/scene_file.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace engine;
using namespace lamplighter;
constexpr float k_h = 1.0f / 60.0f;
using clk = std::chrono::steady_clock;
static double us(clk::time_point a) { return std::chrono::duration<double, std::micro>(clk::now() - a).count(); }

struct result { phase how; float seconds; float lowest; int lit; };
static result run(game& g, bool say, float speed = 1.0f)
{
    pilot p;
    float lowest = 1.0f, before = 1.0f;
    for (float t = 0; t < 200.0f && g.now() != phase::won && g.now() != phase::lost; t += k_h)
    {
        before = g.flame();
        controls c = p.next(g);
        c.wish = c.wish * speed;
        g.step(c, k_h);
        lowest = std::min(lowest, g.flame());
        for (const happening& h : g.heard_now()) { if (say && h.what == heard::lit) { std::printf("lit %.1f %.3f\n", (double)g.seconds(), (double)before); } }
    }
    return {g.now(), g.seconds(), lowest, g.lit()};
}
static const char* word(phase p) { return p == phase::won ? "won" : p == phase::lost ? "lost" : "stuck"; }

int main(int, char** argv)
{
    (void)set_log_levels("error");
    const std::string what = argv[1];
    asset_store a{search_path{}};
    a.paths().add_root(argv[2]);
    a.paths().add_root("assets");
    if (what == "play" || what == "level")
    {
        game g(a);
        if (!g.load("lamplighter.scene")) { return 1; }
        const result r = run(g, what == "play");
        std::printf("end %s %.1f %.3f %d\n", word(r.how), (double)r.seconds, (double)r.lowest, r.lit);
    }
    if (what == "balance")
    {
        for (const float speed : {1.0f, 1.548f})
        {
            for (const float flame : {3.0f, 4.0f, 5.0f, 6.0f, 8.0f, 12.0f, 22.0f})
            {
                game g(a, {.flame_seconds = flame});
                (void)g.load("lamplighter.scene");
                const result r = run(g, false, speed);
                std::printf("balance %.1f %.0f %s %.1f %d\n", (double)(speed * g.rules().walk_speed), (double)flame, word(r.how), (double)r.seconds, r.lit);
            }
        }
    }
    if (what == "tap")
    {
        // A tap of `d` milliseconds that begins anywhere in a frame of `T`. What do the two snapshots see?
        for (const int T : {17, 33, 100, 150})
        {
            int polled = 0, ours = 0, n = 0;
            const int d = 60;
            for (int start = 0; start < T; ++start)
            {
                ++n;
                input in;
                in.update();
                bool seen = false, state = false;
                for (int frame = 1; frame <= 1 + (d + T) / T + 1; ++frame)
                {
                    const int from = (frame - 1) * T, to = frame * T;    // the events of this frame are read at its end
                    SDL_Event e{};
                    if (start >= from && start < to) { e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = SDL_SCANCODE_R; in.feed_event(e); state = true; }
                    if (start + d >= from && start + d < to) { state = false; }
                    polled += state && !seen;      // what asking for the state alone would have found
                    seen = seen || state;
                    in.update();
                    ours += in.key_pressed(SDL_SCANCODE_R);
                }
            }
            std::printf("tap %d %d %.3f %.3f\n", T, d, 1.0 - (double)polled / n, 1.0 - (double)ours / n);
        }
    }
    if (what == "cost")
    {
        game g(a);
        (void)g.load("lamplighter.scene");
        pilot p;
        std::vector<double> step, place;
        const auto a0 = clk::now();
        (void)g.again();
        const double load = us(a0);
        while (g.now() != phase::won && step.size() < 6000)
        {
            const controls c = p.next(g);
            auto t = clk::now();
            g.step(c, k_h);
            step.push_back(us(t));
            t = clk::now();
            g.place(1.0f, nullptr);
            place.push_back(us(t));
        }
        const auto mid = [](std::vector<double> v, double q) { std::sort(v.begin(), v.end()); return v[static_cast<std::size_t>(q * (double)(v.size() - 1))]; };
        std::printf("cost %.0f %.1f %.1f %.1f %zu %zu\n", load / 1000.0, mid(step, 0.5), mid(step, 0.99), mid(place, 0.5), g.physics().triangles(), g.physics().bodies());
        world_renderer view;
        if (!SDL_Init(SDL_INIT_VIDEO) || !view.create(nullptr)) { std::printf("draw none\n"); return 0; }
        frame_settings how;
        frame_report r;
        double best = 1e9;
        for (int i = 0; i < 6; ++i) { const auto t = clk::now(); r = view.draw(g.world(), a, how); framebuffer f(1280, 720); (void)view.read_back(f); best = std::min(best, us(t)); }
        std::printf("draw %.0f %d %d %d %u %d\n", best / 1000.0, r.visible, r.draw_calls, r.shadow_calls, r.triangles, r.passes);
    }
}
"""


class Program:
    exe = None

    @classmethod
    def run(cls, build, what, assets=TMP, env=None):
        if cls.exe is None:
            with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
                w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/ui/world_editor.cpp")).split()
            system = [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]
            libraries = [x for x in read(f"{build}/tests/link.txt").split("\n")[1].split(";") if x]
            with open(f"{TMP}/p.cpp", "w", encoding="utf-8") as fh:
                fh.write(PROGRAM)
            cls.exe = f"{TMP}/p"
            p = subprocess.run(["c++", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include", f"-I{GAME}", *system,
                                f"{TMP}/p.cpp", f"{GAME}/game.cpp", *libraries, "-o", cls.exe], capture_output=True, text=True)
            if p.returncode:
                sys.exit(p.stderr[:1500])
            if os.path.isdir(f"{build}/demos/shaders"):
                shutil.copytree(f"{build}/demos/shaders", f"{TMP}/shaders", dirs_exist_ok=True)
        p = subprocess.run([cls.exe, what, assets], cwd=ROOT, capture_output=True, text=True, errors="replace", timeout=300,
                           env={**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy", **(env or {})})
        if p.returncode:
            sys.exit(f"verify_914: {what}: exit {p.returncode}\n{(p.stdout + p.stderr)[:1000]}")
        return [ln.split() for ln in p.stdout.split("\n") if ln.strip()]


def door(build):
    rule("A. THROUGH THE FRONT DOOR")
    files = {f: read(f"{GAME}/{f}") for f in ("game.hpp", "game.cpp", "main.cpp")}
    level = read(f"{ROOT}/assets/lamplighter.scene")
    includes = {i for t in files.values() for i in re.findall(r"#include ([<\"].+?[>\"])", t)}
    engine = {i for i in includes if i.startswith("<engine/")}
    strange = {i for i in includes - engine if i != '"game.hpp"' and not re.fullmatch(r"<[a-z_]+>", i)}
    public = set()
    used = {}
    for path in (os.path.join(d, f) for d, _, fs in os.walk(f"{ROOT}/engine/include/engine") for f in fs if f.endswith(".hpp")):
        for full, i in everything(read_header(path).items):
            if i.kind in ("struct", "class", "function", "enum", "type") and "operator" not in full:
                public.add(full.split("::")[-1])
    words = set(re.findall(r"[A-Za-z_]\w*", re.sub(r"//[^\n]*|\"[^\"\n]*\"", "", "\n".join(files.values()))))
    used = words & public
    print(f"  rules {code_lines(files['game.hpp']) + code_lines(files['game.cpp'])} lines of code, window {code_lines(files['main.cpp'])}, level {code_lines(level)} lines, of which one word is the game's own: `wick`")
    print(f"  it includes {len(engine)} headers of the engine, and besides them only the standard library; and it uses {len(used)} public names")
    target = read(f"{ROOT}/demos/CMakeLists.txt")
    check(not strange and "engine/src" not in "".join(files.values()) + target, "nothing of the engine's inside is in it")
    check(all(os.path.exists(f"{ROOT}/engine/include/{i[1:-1]}") for i in engine), "and every header is a public one")


def play(build):
    rule("B. A GAME")
    rows = Program.run(build, "play")
    for i, r in enumerate([r for r in rows if r[0] == "lit"], 1):
        print(f"  {float(r[1]):5.1f} s  lantern {i}, with {100 * float(r[2]):.0f} % of a flame left")
    end = rows[-1]
    print(f"  {end[1]} after {end[2]} s; the flame was never below {100 * float(end[3]):.0f} %")
    check(end[1] == "won" and end[4] == "7", "it can be won, by somebody who walks and knows the way")


def balance(build):
    rule("C. HOW MUCH TIME IS ENOUGH?")
    rows = [r for r in Program.run(build, "balance") if r[0] == "balance"]
    for speed in dict.fromkeys(r[1] for r in rows):
        some = [r for r in rows if r[1] == speed]
        print(f"  at {speed} m/s:  " + "  ".join(f"{r[2]} s {r[3]}" + (f" ({r[5]})" if r[3] == "lost" else "") for r in some))
    walk = [r for r in rows if r[1] == rows[0][1]]
    least = min(int(r[2]) for r in walk if r[3] == "won")
    print(f"  who knows the way and walks needs a flame of {least} s. Ours burns 22: {22 / least:.1f} times as long, for looking round")
    check(least < 12 and any(r[3] == "lost" for r in walk), "it can be lost, and it can be won")


def level(build):
    rule("D. ONE NUMBER IN A FILE")
    text = read(f"{ROOT}/assets/lamplighter.scene")
    changes = [("as it is", None, None),
               ("the crates before the door weigh 90 kg", "mass 9;", "mass 90;"),
               ("the lantern in the house stands 1.3 m further into the corner", "position -6.3 0.12 -6.3", "position -7.2 0.12 -7.2"),
               ("the stairs' lantern hangs 1.5 m higher", "position 7.6 2.26 -6.4", "position 7.6 3.76 -6.4"),
               ("a lantern can be lit from 1.0 m, and not from 1.7", "    wick\n", "    wick { reach 1.0 }\n")]
    results = []
    for what, old, new in changes:
        folder = tempfile.mkdtemp(dir=TMP)
        if old is not None:
            assert old in text, old
        with open(f"{folder}/lamplighter.scene", "w", encoding="utf-8") as fh:
            fh.write(text if old is None else text.replace(old, new))
        end = Program.run(build, "level", folder)[-1]
        results.append(end)
        print(f"  {what}: {end[1]}, {end[4]} of 7 after {end[2]} s")
    check(results[0][1] == "won" and all(r[1] != "won" for r in results[1:]), "each of them would have been a complaint, and is a red test")


def tap(build):
    rule("E. A TAP OF 60 MS")
    ok = True
    for r in (r for r in Program.run(build, "tap") if r[0] == "tap"):
        T, d, polled, now = int(r[1]), int(r[2]), float(r[3]), float(r[4])
        said = max(0.0, 1 - d / T)
        ok = ok and now == 0.0 and abs(polled - said) < 0.02
        print(f"  frames of {T:3d} ms: {100 * polled:3.0f} % of the taps are lost if one only asks for the state (1 - d/T = {100 * said:.0f} %), and {100 * now:.0f} % now")
    check(ok, "the formula holds, and no tap is lost any more")


def cost(build):
    rule("F. WHAT IT COSTS")
    rows = Program.run(build, "cost", env={"SDL_VIDEODRIVER": "offscreen"})
    c = next(r for r in rows if r[0] == "cost")
    print(f"  reading the level again: {c[1]} ms. In it {int(c[5]):,} solid triangles and {int(c[6]) - 2} things that fall")
    print(f"  one step of everything: {float(c[2]):.0f} us, and {float(c[3]):.0f} at the 99th percentile; the figure's skin and everybody's place: {float(c[4]):.0f} us")
    check(float(c[3]) < 4000, "one step in 16.7 ms: there is room")
    d = next(r for r in rows if r[0] == "draw")
    if d[1] == "none":
        print("  no graphics card here: no picture")
        return
    text = read(f"{ROOT}/assets/lamplighter.scene")
    folder = tempfile.mkdtemp(dir=TMP)
    with open(f"{folder}/lamplighter.scene", "w", encoding="utf-8") as fh:
        fh.write(text.replace("casts_shadow yes", "casts_shadow no"))
    without = next(r for r in Program.run(build, "cost", folder, env={"SDL_VIDEODRIVER": "offscreen"}) if r[0] == "draw")
    print(f"  without the player's shadows: {without[4]} draw calls for shadows, so {int(d[4]) - int(without[4])} are for that one lamp")
    print(f"  a picture: {d[2]} things visible, {d[3]} draw calls and {d[4]} for shadows, {int(d[5]):,} triangles, {d[6]} passes ({d[1]} ms on a card made of software)")


def body_of(text, name):
    i = text.index(name)
    i = text.index("{", i)
    depth, k = 0, i
    while True:
        depth += {"{": 1, "}": -1}.get(text[k], 0)
        k += 1
        if depth == 0:
            return text[i:k]


def glue(build):
    rule("G. WHAT THE TWO PIECES SAVE")
    q = read(f"{ROOT}/demos/queries/main.cpp")
    before = sum(code_lines(body_of(q, n)) for n in ("bool load_level()", "void index_bodies()", "void physics_step(", "void step_courtyard(", "std::uint32_t add("))
    main = read(f"{GAME}/game.cpp")
    calls = len(re.findall(r"physics_\.\w+", main))
    commit = subprocess.run(["git", "log", "--format=%H", "-S", "walker_.dress", "--", "demos/world/main.cpp"], cwd=ROOT, capture_output=True, text=True).stdout.split()[-1]
    came, went = subprocess.run(["git", "show", "--numstat", "--format=", commit, "--", "demos/world/main.cpp"], cwd=ROOT, capture_output=True, text=True).stdout.split()[:2]
    print(f"  the courtyard in 8.14's demo: {before} lines from the file to the end of a step. In the game: {calls} calls, and two words in the level")
    figure = len(re.findall(r"body_\.\w+", main))
    print(f"  the figure: {figure} calls. When `world` (9.5) began to use it, {went} lines went out and {came} came in")
    new = code_lines(read(f"{ROOT}/engine/src/scene/physics_scene.cpp")) + code_lines(read(f"{ROOT}/engine/include/engine/scene/physics_scene.hpp"))
    print(f"  the engine has grown by {new} lines for physics_scene")
    check(before > 100 and calls < 25, "written once, and tested once")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"door": door, "play": play, "balance": balance, "level": level, "tap": tap, "cost": cost, "glue": glue}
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
