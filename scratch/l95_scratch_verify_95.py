#!/usr/bin/env python3
"""scratch/verify_95.py — the measurements behind Lesson 9.5.

Run from the repository root after `cmake --build build` (RelWithDebInfo, with shaders). It needs
a graphics card, or a software one: on Ubuntu, `mesa-vulkan-drivers`. No display.

    python3 scratch/verify_95.py --frame     A  the frame, and the frame without each of its parts   §5
    python3 scratch/verify_95.py --work      B  culling and instancing change work and not pictures  §4
    python3 scratch/verify_95.py --wrong     C  four engines with a bug, and what each picture says  §7, §8
    python3 scratch/verify_95.py --outside   D  what the program that draws all this has to know     §9
    python3 scratch/verify_95.py --tests     E  the renderer's tests, against fourteen bugs          §8
    python3 scratch/verify_95.py --cost      F  what the parts cost, on whatever draws here          §5

A and C also write the pictures that figs_95.py puts into the page: scratch/l95_img_*.jpg, if
Pillow is there.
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
ENV = {**os.environ, "SDL_AUDIODRIVER": "dummy"}
if sys.platform == "linux":
    ENV["SDL_VIDEODRIVER"] = "offscreen"   # a card and no screen
TMP = tempfile.mkdtemp(prefix="verify_95_")
PARTS = ("sky", "shadows", "lamps", "glass", "sparks", "bloom", "aa")

# (what, file, [(as it is, with the bug)...])
WRONG = {
    # The first is what 6.15 did: every face written to, and read from, the start of the buffer.
    "six": ("all six sides of the sky are the last one", "engine/src/gfx/gpu_texture.cpp",
            [("source.offset = offset;", "source.offset = 0;"),
             ("            const hdr_buffer& img = src.face(static_cast<cube_face>(f), level);\n",
              "            const hdr_buffer& img = src.face(static_cast<cube_face>(f), level);\n            out = mapped;\n")]),
    "twice": ("the sun is a light, and is in the baked sky too", "engine/src/gfx/world_renderer.cpp",
              [("    no_sun.sun_radiance = {0.0f, 0.0f, 0.0f};\n", "")]),
    "lantern": ("the lamp cannot shine out of its lantern", "engine/src/gfx/shadow.cpp",
                [("int resolution,\n                           float near_plane)\n{\n    near_plane = std::max(near_plane, light.clear);",
                  "int resolution,\n                           float near_plane)\n{")]),
    "front": ("glass drawn from the front", "engine/src/gfx/world_renderer.cpp",
              [("return a.first > b.first;", "return a.first < b.first;")]),
}


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def run(cmd, cwd=ROOT, timeout=300):
    p = subprocess.run(cmd, cwd=cwd, env=ENV, capture_output=True, text=True, errors="replace", timeout=timeout, stdin=subprocess.DEVNULL)
    return p.returncode, p.stdout + p.stderr


def must(cmd, cwd=ROOT, timeout=300):
    code, out = run(cmd, cwd, timeout)
    if code:
        sys.exit(f"verify_95: {' '.join(map(str, cmd))[:200]}\nexit {code}\n{out[:1500]}")
    return out


def read_ppm(path):
    with open(path, "rb") as fh:
        head, size, most, px = fh.read().split(b"\n", 3)
    assert head == b"P6" and most == b"255"
    w, h = map(int, size.split())
    return w, h, px


def shot(exe, name, *args):
    """A picture and what the program says about it."""
    path = os.path.join(TMP, name + ".ppm")
    out = must([exe, "--shot", path, *args], cwd=os.path.dirname(exe))
    said = re.search(r"world: (\d+) renderables, (\d+) visible, (\d+) draw calls, (\d+) triangles; (\d+) shadow draws, (\d+) lamps; (\d+) passes", out)
    if said is None:
        sys.exit("verify_95: world did not report:\n" + out[:800])
    return path, dict(zip(("things", "visible", "draws", "triangles", "shadow_draws", "lamps", "passes"), map(int, said.groups())))


def differing(a, b, below=40):
    """How many pixels differ, and by how much at most, below the line of text at the top."""
    wa, ha, pa = read_ppm(a)
    wb, hb, pb = read_ppm(b)
    assert (wa, ha) == (wb, hb)
    start = below * wa * 3
    if pa[start:] == pb[start:]:
        return 0, 0, wa * (ha - below)
    n = worst = 0
    for i in range(start, len(pa), 3):
        if pa[i:i + 3] != pb[i:i + 3]:
            n += 1
            worst = max(worst, abs(pa[i] - pb[i]), abs(pa[i + 1] - pb[i + 1]), abs(pa[i + 2] - pb[i + 2]))
    return n, worst, wa * (ha - below)


def furthest(build, a):
    """Lesson 9.2's measure: the furthest that any of 64 x 36 averages is from the golden."""
    _, out = run([f"{build}/tests/golden_compare", a, f"{ROOT}/tests/golden/world.ppm", "--allow", "3"])
    return float(re.search(r"furthest average: ([\d.]+)", out).group(1))


def keep(path, name, width=640, quality=80):
    try:
        from PIL import Image
    except ImportError:
        return
    im = Image.open(path).convert("RGB")
    im.resize((width, im.height * width // im.width), Image.LANCZOS).save(f"{ROOT}/scratch/l95_img_{name}.jpg", quality=quality, optimize=True)


def frame(build):
    rule("A. THE FRAME, AND THE FRAME WITHOUT EACH OF ITS PARTS")
    exe = f"{build}/demos/world"
    whole, said = shot(exe, "all")
    again, _ = shot(exe, "again")
    keep(whole, "all", 1280, 84)
    print("  " + ", ".join(f"{v} {k.replace('_', ' ')}" for k, v in said.items()))
    check(differing(whole, again)[0] == 0, "drawn twice, it is the same picture to the bit")
    check(furthest(build, whole) <= 0.6, f"and it is the golden's ({furthest(build, whole):.2f} of a step away)")
    least = 1e9
    print("  without    pixels that change    at most    furthest average    passes")
    for part in PARTS:
        path, s = shot(exe, "no_" + part, "--without", part)
        keep(path, "no_" + part, 480, 76)
        n, worst, of = differing(whole, path)
        far = furthest(build, path)
        least = min(least, far)
        print(f"  {part:8s}   {100 * n / of:13.1f} %   {worst:9d}   {far:16.1f}   {s['passes']:8d}")
    check(least > 20, f"each of the seven is really in the picture: without it an average moves by {least:.0f} steps or more (3 are allowed)")


def work(build):
    rule("B. CULLING AND INSTANCING CHANGE THE WORK AND NOT THE PICTURE")
    exe = f"{build}/demos/world"
    whole, said = shot(exe, "all")
    rows = [("both", said, (0, 0, 1))]
    for off in ("culling", "instancing"):
        path, s = shot(exe, off, "--without", off)
        rows.append(("no " + off, s, differing(whole, path)))
    print("                    drawn   draw calls   triangles   shadow draws   pixels that change")
    for name, s, d in rows:
        print(f"  {name:14s}   {s['visible']:6d}   {s['draws']:10d}   {s['triangles']:9d}   {s['shadow_draws']:12d}   {d[0]:6d}")
    check(rows[1][2][0] == 0, "without culling every pixel is the same")
    check(rows[2][2][0] <= 10, f"without instancing {rows[2][2][0]} pixels of {rows[2][2][2]} differ: two surfaces at one depth, drawn in another order")
    check(rows[2][1]["draws"] > 3 * said["draws"], f"instancing: {rows[2][1]['draws']} draw calls become {said['draws']}")
    check(rows[1][1]["shadow_draws"] > 3 * said["shadow_draws"], f"culling: {rows[1][1]['shadow_draws']} shadow draws become {said['shadow_draws']}")


def commands(build):
    with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
        return json.load(fh)


def variant(build, name):
    """The world demo, with one file of the engine as it was when it was wrong."""
    _, path, edits = WRONG[name]
    with open(os.path.join(ROOT, path), encoding="utf-8") as fh:
        text = fh.read()
    for right, bug in edits:
        if text.count(right) != 1:
            sys.exit(f"verify_95: the text of '{name}' is not in {path}")
        text = text.replace(right, bug)
    here = os.path.join(TMP, name)
    os.makedirs(here)
    source = os.path.join(here, os.path.basename(path))
    with open(source, "w", encoding="utf-8") as fh:
        fh.write(text)
    entry = next(e for e in commands(build) if e["file"].endswith(path))
    words = entry["command"].split()
    flags = [w for w in words[:words.index("-o")] if w != "-Werror" and not w.startswith("-M")]
    must([*flags, "-c", source, "-o", source + ".o"], entry["directory"])
    app = next(e for e in commands(build) if e["file"].endswith("demos/world/main.cpp"))
    aw = app["command"].split()
    main_object = os.path.join(app["directory"], aw[aw.index("-o") + 1])
    with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
        libraries = [x for x in fh.read().split("\n")[1].split(";") if x]
    exe = os.path.join(here, "world")
    must([words[0], main_object, source + ".o", *libraries, "-o", exe], entry["directory"])
    for d in ("shaders", "assets"):
        os.symlink(f"{build}/demos/{d}", os.path.join(here, d))
    return exe


def wrong(build):
    rule("C. FOUR ENGINES WITH A BUG, AND WHAT EACH PICTURE SAYS")
    whole, _ = shot(f"{build}/demos/world", "all")
    print("  the bug                                              pixels    furthest average")
    noticed = 0
    for name, (what, *_) in WRONG.items():
        path, _ = shot(variant(build, name), name)
        keep(path, name, 640, 80)
        n, _, of = differing(whole, path)
        far = furthest(build, path)
        noticed += far > 3
        print(f"  {what:50s} {100 * n / of:6.1f} %   {far:10.1f}")
    check(noticed == len(WRONG), f"the golden notices {noticed} of {len(WRONG)}, now that somebody has said which picture is right")


def outside(_build):
    rule("D. WHAT THE PROGRAM THAT DRAWS ALL THIS HAS TO KNOW")
    def facts(path):
        with open(os.path.join(ROOT, path), encoding="utf-8") as fh:
            text = fh.read()
        code = [ln for ln in re.sub(r"//.*", "", text).split("\n") if ln.strip()]
        return len(code), len(set(re.findall(r"\bSDL_\w*GPU\w*", "\n".join(code)))), re.findall(r"#include [<\"]([^>\"]+)", text)
    rows = {p: facts(f"demos/{p}/main.cpp") for p in ("particles", "world")}
    for name, (lines, names, _) in rows.items():
        print(f"  demos/{name:10s} {lines:4d} lines of code, {names:3d} different SDL_GPU names")
    check(rows["world"][1] == 0, "the world demo names nothing of SDL_GPU's")
    ours = [i for i in rows["world"][2] if i.startswith("engine/")]
    check(all(os.path.exists(f"{ROOT}/engine/include/{i}") for i in ours) and not any("gpu_" in i for i in ours),
          f"and its {len(ours)} engine headers are public ones, none of them a gpu_ header")
    lines = facts("engine/src/gfx/world_renderer.cpp")[0]
    print(f"  world_renderer.cpp is {lines} lines of code")


def tests(build):
    rule("E. THE RENDERER'S TESTS, AGAINST FOURTEEN BUGS")
    out = must([f"{build}/tests/gpu_tests"], timeout=200)
    print("  " + out.strip().split("\n")[-1])
    check("SKIPPED" not in out and ", 0 failed" in out, "they pass, and were not skipped")
    code, out = run([sys.executable, "tests/mutate.py", "--gpu", "--build", build], timeout=900)
    print("\n".join("  " + ln[:150] for ln in out.strip().split("\n")))
    check(code == 0, out.strip().split("\n")[-1])


def cost(build):
    rule("F. WHAT THE PARTS COST, ON WHATEVER DRAWS HERE")
    exe = f"{build}/demos/world"
    best = {}
    for _ in range(3):
        for off in ("nothing", "shadows,lamps", "aa", "bloom", "sparks", "glass", "culling,instancing"):
            ms = float(re.search(r"([\d.]+) ms each", must([exe, "--bench", "20", "--without", off], cwd=os.path.dirname(exe))).group(1))
            best[off] = min(ms, best.get(off, 1e9))
    for off, ms in best.items():
        print(f"  without {off:20s} {ms:7.1f} ms   {ms - best['nothing']:+6.1f}")
    check(best["shadows,lamps"] < best["nothing"], "shadows and lamps are not free")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    parts = {"frame": frame, "work": work, "wrong": wrong, "outside": outside, "tests": tests, "cost": cost}
    for name in parts:
        ap.add_argument("--" + name, action="store_true")
    args = ap.parse_args()
    build = os.path.abspath(args.build)
    if not os.path.exists(f"{build}/demos/shaders/scene.frag.json"):
        sys.exit("verify_95: no compiled shaders in the build (Lesson 4.3)")
    for name, body in parts.items():
        if getattr(args, name) or not any(getattr(args, n) for n in parts):
            body(build)
    shutil.rmtree(TMP, ignore_errors=True)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return FAILURES != 0


if __name__ == "__main__":
    sys.exit(main())
