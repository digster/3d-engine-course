#!/usr/bin/env python3
"""scratch/verify_910.py — the measurements behind Lesson 9.10.

Run from the repository root after `cmake --build build` (RelWithDebInfo):

    python3 scratch/verify_910.py --kinds     A  what the inspector has to know                          §4
    python3 scratch/verify_910.py --undo      B  what a step costs                                       §5
    python3 scratch/verify_910.py --angles    C  three angles and a rotation                             §4
    python3 scratch/verify_910.py --hang      D  hanging a thing on another                              §6
    python3 scratch/verify_910.py --tree      E  twenty thousand things in a list                        §3
    python3 scratch/verify_910.py --play      F  saving while it plays                                   §7
    python3 scratch/verify_910.py --monkey    G  the monkey                                              §8

No window and no graphics card: ImGui is told how large the screen is, and what the mouse does.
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
TMP = tempfile.mkdtemp(prefix="verify_910_")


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
        sys.exit(f"verify_910: {' '.join(map(str, cmd))[:200]}\nexit {p.returncode}\n{(p.stdout + p.stderr)[:1500]}")
    return p.stdout


PROGRAM = r"""
#include <engine/asset/asset_store.hpp>
#include <engine/core/log.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/euler.hpp>
#include <engine/scene/scene_file.hpp>
#include <engine/ui/edit_session.hpp>
#include <engine/ui/world_editor.hpp>
#include <imgui.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace engine;
using clk = std::chrono::steady_clock;
static double ms(clk::time_point a) { return std::chrono::duration<double, std::milli>(clk::now() - a).count(); }
static std::string whole(const char* path) { std::ifstream f(path, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
struct spin { vec3 axis{0.0f, 1.0f, 0.0f}; float speed = 0.5f; };

struct desk
{
    ecs::registry world;
    asset_store store{search_path{}};
    component_types types;
    edit_session session{world, store, types};
    explicit desk(const std::string& text)
    {
        store.paths().add_root("assets");
        add_engine_components(types);
        types.add<spin>("spin", {field<&spin::axis>("axis"), field<&spin::speed>("speed")});
        (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        (void)store.insert_mesh("torus", make_torus(8, 4, 0.55f, 0.16f));
        (void)store.insert_mesh("pane", with_normals(quad_mesh(), normal_style::flat));
        (void)read_scene(text, world, store, types);
        session.begin();
    }
};

static std::string crowd(int n)
{
    std::string t = "scene 1\n";
    for (int i = 0; i < n; ++i)
    {
        t += "entity \"thing " + std::to_string(i) + "\" { transform { position " + std::to_string(i % 97) + " 0 " + std::to_string(i / 97) + " }; renderable { mesh cube; tint #808080 }";
        t += i % 10 == 0 ? "\n" : " }\n";                 // every tenth has nine below it
        if (i % 10 == 9 || i == n - 1) { t += "}\n"; }
    }
    return t;
}

static void kinds()
{
    component_types t;
    add_engine_components(t);
    std::size_t fields = 0;
    bool seen[14]{};
    for (const component_type& c : t.all()) { fields += c.fields.size(); for (const field_type& f : c.fields) { seen[static_cast<int>(f.kind)] = true; } }
    std::printf("kinds %zu %zu %d\n", t.all().size(), fields, static_cast<int>(field_kind::data_map) + 1);
}

static void undo(const char* name, const std::string& text)
{
    desk d(text);
    const std::size_t one = d.session.memory();
    double commit = 1e18, back = 1e18;
    ecs::entity e;
    d.world.view<transform>().each([&](ecs::entity x, const transform&) { if (!d.world.has<generated>(x)) { e = x; } });
    d.session.select(e);
    for (int i = 0; i < 7; ++i)
    {
        d.world.get<transform>(d.session.selected())->position.y += 1.0f;
        auto a = clk::now();
        d.session.commit("move");
        commit = std::min(commit, ms(a));
    }
    for (int i = 0; i < 7; ++i)
    {
        const auto a = clk::now();
        d.session.undo();
        back = std::min(back, ms(a));
    }
    std::printf("undo %s %zu %zu %.2f %.2f\n", name, d.world.size(), one, commit, back);
}

static void angles()
{
    // Somebody types 90 for x, 30 for y and 10 for z, and the editor works the angles out again.
    const float k = 3.14159265f / 180.0f;
    for (const float x : {40.0f, 90.0f})
    {
        const quat q = quat_from_euler({.yaw = 30.0f * k, .pitch = x * k, .roll = 10.0f * k});
        const euler_angles a = euler_from_rotation(mat3_from_quat(q)).angles;
        std::printf("angles %.0f %.1f %.1f %.1f\n", static_cast<double>(x), static_cast<double>(a.pitch / k), static_cast<double>(a.yaw / k), static_cast<double>(a.roll / k));
    }
}

static void hang()
{
    desk d("scene 1\nentity table { transform { position 1 0 0; scale 2 2 2 }; entity cup { transform { position 0 1 0 } } }\nentity lamp { transform { position 4 1.5 0 } }\n");
    ecs::hierarchy tree;
    const auto where = [&] { (void)tree.rebuild_and_resolve(d.world); return translation_of(d.world.get<ecs::world_transform>(ecs::find_named(d.world, "cup"))->matrix); };
    const vec3 before = where();
    const ecs::entity cup = ecs::find_named(d.world, "cup"), lamp = ecs::find_named(d.world, "lamp");
    const transform kept = *d.world.get<transform>(cup);
    (void)ecs::set_parent(d.world, cup, lamp);
    const vec3 naive = where();
    (void)ecs::set_parent(d.world, cup, ecs::find_named(d.world, "table"));
    *d.world.get<transform>(cup) = kept;
    (void)d.session.hang(cup, lamp);
    const vec3 ours = where();
    const vec3 local = d.world.get<transform>(cup)->position;
    const auto p = [](vec3 v) { return std::to_string(v.x) + " " + std::to_string(v.y) + " " + std::to_string(v.z); };
    std::printf("hang %s | %s | %s | %s\n", p(before).c_str(), p(naive).c_str(), p(ours).c_str(), p(local).c_str());
}

static void tree(int n)
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280.0f, 720.0f};
    unsigned char* pixels = nullptr;
    int w = 0, h = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    {
        desk d(crowd(n));
        world_editor editor(d.world, d.store, d.types, d.session);
        double best = 1e18;
        int vertices = 0;
        for (int i = 0; i < 30; ++i)
        {
            io.DeltaTime = 1.0f / 60.0f;
            ImGui::NewFrame();
            const auto a = clk::now();
            editor.draw("");
            best = std::min(best, ms(a));
            ImGui::Render();
            vertices = ImGui::GetDrawData()->TotalVtxCount;
        }
        std::printf("tree %d %.3f %d\n", n, best, vertices);
    }
    ImGui::DestroyContext();
}

static void play(const std::string& text, const char* file)
{
    desk d(text);
    d.session.play();
    d.world.view<transform, spin>().each([&](transform& t, const spin& s) { t.rotation = normalised(quat_from_axis_angle(s.axis, 1.0f) * t.rotation); });
    scene_report r;
    const std::string running = write_scene(d.world, d.store, d.types, r);
    const bool saved = d.session.save(file);
    int lines = 0;
    for (std::size_t i = 0, at = 0; i < running.size(); ++i) { (void)at; lines += running[i] == '\n'; }
    std::printf("play %d %d %d\n", saved && whole(file) == text ? 1 : 0, running == text ? 1 : 0, lines);
}

int main(int argc, char** argv)
{
    (void)set_log_levels("error");
    const std::string what = argv[1];
    if (what == "kinds") { kinds(); }
    if (what == "undo") { undo("courtyard", whole("assets/world.scene")); undo("crowd", crowd(20000)); }
    if (what == "angles") { angles(); }
    if (what == "hang") { hang(); }
    if (what == "tree") { tree(100); tree(20000); }
    if (what == "play" && argc > 2) { play(whole("assets/world.scene"), argv[2]); }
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
        return cls.exe

    @classmethod
    def run(cls, build, *args):
        out = must([cls.path(build), *args])
        return [ln.split(" ", 1)[1] for ln in out.split("\n") if ln.startswith(args[0] + " ")]


def kinds(build):
    rule("A. WHAT THE INSPECTOR HAS TO KNOW")
    types, fields, n = map(int, Program.run(build, "kinds")[0].split())
    print(f"  the engine's components: {types}, with {fields} fields. The inspector has widgets for {n} kinds of field, and knows no component")
    check(fields > 3 * n, "so it is written once, and not once for each component")


def undo(build):
    rule("B. A STEP OF UNDO")
    for row in Program.run(build, "undo"):
        name, things, size, commit, back = row.split()
        print(f"  {name:10s} {int(things):6d} things, {int(size) / 1024:7.0f} KB a step: {float(commit):6.2f} ms to remember it, {float(back):6.2f} ms to go back")
        check(float(commit) < 100, "that is one frame, when the hand lets go" if name == "crowd" else "nobody will notice")


def angles(build):
    rule("C. THREE ANGLES")
    rows = [list(map(float, r.split())) for r in Program.run(build, "angles")]
    for x, a, b, c in rows:
        print(f"  typed {x:.0f} 30 10, worked out again from the rotation: {a:.1f} {b:.1f} {c:.1f}")
    check(abs(rows[0][2] - 30) < 0.1 and abs(rows[1][2] - 30) > 5, "at 90 degrees the numbers under the hand would change")


def hang(build):
    rule("D. HANGING A THING ON ANOTHER")
    before, naive, ours, local = ([float(x) for x in p.split()] for p in Program.run(build, "hang")[0].split("|"))
    def p(v):
        return "(" + ", ".join(f"{x + 0.0:.2f}" for x in v) + ")"
    print(f"  the cup stands at {p(before)}. Hung on the lamp with its transform as it was, at {p(naive)}")
    print(f"  hung on the lamp by the editor, at {p(ours)}, and its transform says {p(local)} now")
    check(max(abs(a - b) for a, b in zip(before, ours)) < 1e-5, "it has not moved")
    check(max(abs(a - b) for a, b in zip(before, naive)) > 1, "and it would have")


def tree(build):
    rule("E. TWENTY THOUSAND THINGS IN A LIST")
    for row in Program.run(build, "tree"):
        n, t, v = row.split()
        print(f"  {int(n):6d} things: {float(t):.2f} ms a frame, {v} vertices")
    check(float(row.split()[1]) < 4, "what is not on the screen costs next to nothing")


def play(build):
    rule("F. SAVING WHILE IT PLAYS")
    level, running, _ = map(int, Program.run(build, "play", f"{TMP}/l.scene")[0].split())
    check(level == 1 and running == 0, "the rings have turned, and the file has the level as it was")


def monkey(build):
    rule("G. THE MONKEY")
    out = must([f"{build}/tests/engine_tests", "editor"])
    m = re.search(r"(\d+) tests, (\d+) failed; \d+ checks in ([\d.]+) s", out)
    print(f"  {m.group(1)} tests of the editor, one of them 120,000 frames with a monkey at the mouse and the keyboard: {m.group(3)} s")
    check(m.group(2) == "0", "whatever it leaves behind can be saved and read")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"kinds": kinds, "undo": undo, "angles": angles, "hang": hang, "tree": tree, "play": play, "monkey": monkey}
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
