#!/usr/bin/env python3
"""scratch/verify_911.py — the measurements behind Lesson 9.11.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_911.py --worked    A  the example that is worked by hand                 §4
    python3 scratch/verify_911.py --steep     B  an arrow that points at us                         §4
    python3 scratch/verify_911.py --size      C  handles near and far                               §3
    python3 scratch/verify_911.py --adding    D  from the start, or from the last frame             §5
    python3 scratch/verify_911.py --pick      E  what a click costs                                 §2
    python3 scratch/verify_911.py --digits    F  digits that nobody asked for                       §5
    python3 scratch/verify_911.py --lines     G  what the lines cost the card                       §7

G needs a graphics card, or Mesa's lavapipe, and the compiled shaders.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECKS = FAILURES = 0
QUIET = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
TMP = tempfile.mkdtemp(prefix="verify_911_")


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
        sys.exit(f"verify_911: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout


PROGRAM = r"""
#include <engine/asset/asset_store.hpp>
#include <engine/core/log.hpp>
#include <engine/core/text_tree.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/debug_lines.hpp>
#include <engine/gfx/lens.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/gfx/world_renderer.hpp>
#include <engine/scene/scene_file.hpp>
#include <engine/ui/gizmo.hpp>
#include <engine/ui/pick.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace engine;
using clk = std::chrono::steady_clock;
static double ms(clk::time_point a) { return std::chrono::duration<double, std::milli>(clk::now() - a).count(); }
static lens looking_at(vec3 eye, vec3 at) { return lens_of(ecs::world_transform{parent_from_local(ecs::look_along(eye, at, {0.0f, 1.0f, 0.0f}))}, ecs::camera{.fovy = 40.0f * 3.14159265f / 180.0f}, 1280.0f, 720.0f); }
static vec2 pixel_of(const lens& v, vec3 p) { vec2 o{}; (void)v.project(p, o); return o; }

static void worked()
{
    // An eye at (0, 2, 4), a ray through (1, 1, 3) and an arrow along x through the origin.
    const ray r = ray_between({0.0f, 2.0f, 4.0f}, {1.0f, 1.0f, 3.0f});
    const nearest_on_line n = nearest(r, {}, {1.0f, 0.0f, 0.0f});
    const vec3 p = r.at(n.along_ray);
    std::printf("worked %.4f %.4f %.4f %.4f %.4f\n", (double)n.along_ray, (double)n.along_line, (double)p.x, (double)p.y, (double)p.z);
}

static void steep()
{
    // By how much the thing moves for one pixel of the mouse, for an arrow seen under different angles.
    for (const float degrees : {90.0f, 45.0f, 20.0f, 10.0f, 5.0f, 2.0f})
    {
        const float a = degrees * 3.14159265f / 180.0f;
        const lens v = looking_at({10.0f * std::cos(a), 0.0f, 10.0f * std::sin(a)}, {});
        const vec2 m = pixel_of(v, {});
        const float one = nearest(v.through({m.x + 1.0f, m.y}), {}, {1.0f, 0.0f, 0.0f}).along_line;
        std::printf("steep %.0f %.4f %.1f\n", (double)degrees, (double)std::fabs(one), (double)(std::fabs(one) / v.pixel_at({})));
    }
}

static void size()
{
    for (const float d : {2.0f, 10.0f, 50.0f})
    {
        const lens v = looking_at({0.0f, 0.0f, d}, {});
        const float metres = 95.0f * v.pixel_at({});
        const vec2 a = pixel_of(v, {}), b = pixel_of(v, {0.0f, metres, 0.0f}), c = pixel_of(v, {0.0f, 1.0f, 0.0f});
        std::printf("size %.0f %.2f %.1f %.1f\n", (double)d, (double)metres, (double)(a.y - b.y), (double)(a.y - c.y));
    }
}

static void adding()
{
    // Somebody pulls slowly, for two seconds, with Ctrl held: steps of 25 cm. Once worked out from where they began, and
    // once from the frame before.
    const lens v = looking_at({3.0f, 2.5f, 6.0f}, {});
    const float s = 95.0f * v.pixel_at({});
    const vec2 grip = pixel_of(v, {0.8f * s, 0.0f, 0.0f});
    const vec2 goal = pixel_of(v, {0.8f * s + 1.05f, 0.0f, 0.0f});
    gizmo g;
    transform t;
    (void)g.update(v, {.at = grip}, mat4::identity(), t);
    (void)g.update(v, {.at = grip, .pressed = true, .held = true}, mat4::identity(), t);
    float sum = 0.0f;
    float before = nearest(v.through(grip), {}, {1.0f, 0.0f, 0.0f}).along_line;
    for (int i = 1; i <= 120; ++i)
    {
        const vec2 m = grip + (goal - grip) * (static_cast<float>(i) / 120.0f);
        (void)g.update(v, {.at = m, .held = true, .snap = true}, mat4::identity(), t);
        const float now = nearest(v.through(m), {}, {1.0f, 0.0f, 0.0f}).along_line;
        sum += std::round((now - before) / 0.25f) * 0.25f;
        before = now;
    }
    std::printf("adding %.6g %.6g\n", (double)t.position.x, (double)sum);
}

static component_types all_types()
{
    struct spin { vec3 axis{}; float speed = 0.0f; };
    component_types t;
    add_engine_components(t);
    t.add<spin>("spin", {field<&spin::axis>("axis"), field<&spin::speed>("speed")});
    return t;
}
struct level
{
    ecs::registry world;
    asset_store store{search_path{}};
    level()
    {
        store.paths().add_root("assets");
        (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        (void)store.insert_mesh("torus", make_torus(64, 32, 0.55f, 0.16f));
        (void)store.insert_mesh("pane", with_normals(quad_mesh(), normal_style::flat));
        (void)load_scene("world.scene", world, store, all_types());
    }
};

static void picking()
{
    level l;
    ecs::hierarchy tree;
    (void)tree.rebuild_and_resolve(l.world);
    std::size_t triangles = 0;
    l.world.view<renderable>().each([&](const renderable& r) { triangles += l.store.mesh_at(r.mesh)->triangle_count(); });
    const lens v = looking_at({2.0f, 2.7f, 8.5f}, {0.2f, 0.9f, 0.0f});
    double worst = 0.0, sum = 0.0;
    int hits = 0, n = 0;
    std::string names;
    for (int y = 40; y < 720; y += 80)
    {
        for (int x = 40; x < 1280; x += 80)
        {
            const auto a = clk::now();
            const pick_hit h = pick(l.world, l.store, v.through({static_cast<float>(x), static_cast<float>(y)}));
            const double t = ms(a);
            worst = std::max(worst, t);
            sum += t;
            hits += h.hit();
            ++n;
        }
    }
    std::printf("pick %zu %d %d %.3f %.3f\n", triangles, n, hits, sum / n, worst);
}

static std::string shown(float x) { text_writer w; const std::string s = w.node("x").number(x).take(); return s.substr(2, s.size() - 3); }
static void digits()
{
    const lens v = looking_at({2.0f, 2.7f, 8.5f}, {0.2f, 0.9f, 0.0f});
    std::size_t long_ones = 0, short_ones = 0;
    std::string a, b;
    float off = 0.0f;
    for (int i = 1; i <= 50; ++i)
    {
        transform t{.position = {1.5f, 0.6f, 1.2f}};
        const float s = 95.0f * v.pixel_at(t.position);
        const vec2 from = pixel_of(v, t.position + vec3{0.8f * s, 0.0f, 0.0f});
        const vec2 to{from.x + 3.0f * static_cast<float>(i), from.y + 1.0f};
        const float raw = 1.5f + nearest(v.through(to), t.position, {1.0f, 0.0f, 0.0f}).along_line - nearest(v.through(from), t.position, {1.0f, 0.0f, 0.0f}).along_line;
        gizmo g;
        (void)g.update(v, {.at = from}, mat4::identity(), t);
        (void)g.update(v, {.at = from, .pressed = true, .held = true}, mat4::identity(), t);
        (void)g.update(v, {.at = to, .held = true}, mat4::identity(), t);
        a = shown(raw);
        b = shown(t.position.x);
        long_ones += a.size();
        short_ones += b.size();
        off = std::max(off, std::fabs(t.position.x - raw));
    }
    std::printf("digits %s %s %.1f %.1f %.4f %.4f\n", a.c_str(), b.c_str(), (double)long_ones / 50.0, (double)short_ones / 50.0, (double)off, (double)v.pixel_at({1.5f, 0.6f, 1.2f}));
}

static void lines()
{
    level l;
    ecs::hierarchy tree;
    (void)tree.rebuild_and_resolve(l.world);
    world_renderer view;
    if (!SDL_Init(SDL_INIT_VIDEO) || !view.create(nullptr)) { std::printf("lines none\n"); return; }
    frame_settings how;
    debug_lines q(8000);
    const auto cost = [&] {
        float best = 1e9f;
        for (int i = 0; i < 9; ++i)
        {
            view.time_next_frame();
            (void)view.draw(l.world, l.store, how, nullptr, {}, &q);
            best = std::min(best, view.pass_costs().back().ms);
        }
        return best;
    };
    const float none = cost();
    const lens v = looking_at({2.0f, 2.7f, 8.5f}, {0.2f, 0.9f, 0.0f});
    gizmo g;
    g.draw(q, v, mat4::identity(), {.position = {1.5f, 0.6f, 1.2f}});
    const std::size_t few = q.size();
    const float one = cost();
    q.clear();
    for (int i = 0; i < 7000; ++i) { const float a = 0.01f * static_cast<float>(i); q.line({std::cos(a) * 3.0f, 0.0004f * static_cast<float>(i), std::sin(a) * 3.0f}, {std::cos(a + 0.05f) * 3.0f, 0.0004f * static_cast<float>(i), std::sin(a + 0.05f) * 3.0f}, 0xFFFFFFFFu); }
    std::printf("lines %.2f %zu %.2f %.2f\n", (double)none, few, (double)one, (double)cost());
}

int main(int, char** argv)
{
    (void)set_log_levels("error");
    const std::string what = argv[1];
    if (what == "worked") { worked(); }
    if (what == "steep") { steep(); }
    if (what == "size") { size(); }
    if (what == "adding") { adding(); }
    if (what == "pick") { picking(); }
    if (what == "digits") { digits(); }
    if (what == "lines") { lines(); }
}
"""


class Program:
    exe = None

    @classmethod
    def path(cls, build):
        if cls.exe is None:
            with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
                w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/ui/world_editor.cpp")).split()
            system = [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]
            with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
                libraries = [x for x in fh.read().split("\n")[1].split(";") if x]
            with open(f"{TMP}/p.cpp", "w", encoding="utf-8") as fh:
                fh.write(PROGRAM)
            cls.exe = f"{TMP}/p"
            must(["c++", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-w", f"-I{ROOT}/engine/include", *system, f"{TMP}/p.cpp", *libraries, "-o", cls.exe])
            if os.path.isdir(f"{build}/demos/shaders"):
                shutil.copytree(f"{build}/demos/shaders", f"{TMP}/shaders")
        return cls.exe

    @classmethod
    def run(cls, build, what, env=None):
        out = must([cls.path(build), what], env={**QUIET, **(env or {})})
        return [ln.split()[1:] for ln in out.split("\n") if ln.startswith(what + " ")]


def worked(build):
    rule("A. BY HAND, AND BY THE MACHINE")
    s, t, x, y, z = map(float, Program.run(build, "worked")[0])
    print(f"  along the ray {s:g}, along the arrow {t:g}; the point on the ray is ({x:g}, {y:g}, {z:g})")
    check(abs(s - 3) < 1e-5 and abs(t - 3) < 1e-5, "3 and 3, as worked out in the lesson")


def steep(build):
    rule("B. AN ARROW THAT POINTS AT US")
    rows = [list(map(float, r)) for r in Program.run(build, "steep")]
    for a, metres, pixels in rows:
        print(f"  seen under {a:3.0f} degrees: one pixel of the mouse moves the thing by {100 * metres:7.1f} cm, that is {pixels:5.1f} pixels' worth")
    check(rows[-1][2] > 20 * rows[0][2], "the steeper, the wilder; at 0 degrees there is no answer")


def size(build):
    rule("C. HANDLES NEAR AND FAR")
    rows = [list(map(float, r)) for r in Program.run(build, "size")]
    for d, metres, pixels, fixed in rows:
        print(f"  {d:3.0f} m away: an arrow of {metres:5.2f} m is {pixels:.0f} pixels long; one of 1 m would be {fixed:.0f}")
    check(all(abs(r[2] - 95) < 0.5 for r in rows), "always the same for the hand")


def adding(build):
    rule("D. FROM THE START, OR FROM THE LAST FRAME")
    ours, added = map(float, Program.run(build, "adding")[0])
    print(f"  pulled by 1.05 m in two seconds, in steps of 25 cm. Worked out from the start: {ours:g} m")
    print(f"  worked out from frame to frame: {added:g} m, because in no frame it was half a step")
    check(ours == 1.0 and added == 0, "whoever rounds each frame never leaves")


def pick(build):
    rule("E. A CLICK")
    triangles, n, hits, mean, worst = Program.run(build, "pick")[0]
    print(f"  the courtyard: {triangles} triangles. {n} clicks all over the picture, {hits} of them on something: {float(mean):.3f} ms each, {float(worst):.3f} at the worst")
    check(float(worst) < 5, "nobody will build a tree for this")


def digits(build):
    rule("F. DIGITS THAT NOBODY ASKED FOR")
    raw, tidy, long_ones, short_ones, off, pixel = Program.run(build, "digits")[0]
    print(f"  one pixel is {100 * float(pixel):.2f} cm there. x could be {raw}, and is {tidy}")
    print(f"  on average of 50 pulls {long_ones} characters, and {short_ones}; never more than {1000 * float(off):.1f} mm away")
    check(float(short_ones) < float(long_ones) - 2 and float(off) < float(pixel), "less than a pixel, and one can read it")


def lines(build):
    rule("G. LINES ON THE CARD")
    row = Program.run(build, "lines", {"SDL_VIDEODRIVER": "offscreen"})[0]
    if row[0] == "none":
        print("  skipped: no graphics card or no shaders")
        return
    none, few, one, many = float(row[0]), int(row[1]), float(row[2]), float(row[3])
    print(f"  the last pass: {none:.2f} ms without lines, {one:.2f} with the {few} of a gizmo, {many:.2f} with 7000")
    check(one < none + 2, "one call for all of them")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"worked": worked, "steep": steep, "size": size, "adding": adding, "pick": pick, "digits": digits, "lines": lines}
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
