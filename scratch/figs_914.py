#!/usr/bin/env python3
"""scratch/figs_914.py — Lesson 9.14's diagrams, and pictures of the game.

Same rules as 5.1-9.13's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. The pictures are `lamplighter --shot` on lavapipe. The map is drawn from
assets/lamplighter.scene and from the heights that a grid of rays has found (scratch/l914_heights.txt); the numbers of
Figure 6 are read from scratch/verify_914.log.

THE COLOUR RULE, as this lesson reads it: amber is a flame, blue is the engine, green is the game, grey is stone,
and red is what is lost.
"""
import base64
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from figs_510 import svg, box, hollow, label, AMBER, BLUE, GREEN, RED, GREY   # noqa: E402
from figs_610 import cline                                                    # noqa: E402
from figs_71 import cmarker, carrow                                           # noqa: E402

OUT = "scratch"


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def heads(uid):
    return [cmarker(uid, "blue", BLUE), cmarker(uid, "amber", AMBER), cmarker(uid, "grey", GREY), cmarker(uid, "green", GREEN), cmarker(uid, "red", RED)]


def photo(name, x, y, w, h):
    with open(os.path.join(OUT, f"l914_{name}.jpg"), "rb") as fh:
        return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="data:image/jpeg;base64,{base64.b64encode(fh.read()).decode()}"/>'


def hero():
    return svg("g1", 960, 540, "Lamplighter", "A figure with a light in their hand walks between stone columns at night. Beside them stands an iron lantern that has just been lit, with sparks above it. Behind them are dark hills.",
               [photo("columns", 0, 0, 960, 540)])


def parts():
    """Who knows whom (§2)."""
    uid, b = "g2", heads("g2")
    b.append(box(300, 66, 260, 96, GREEN, opacity=0.28))
    b.append(label(430, 94, "game.cpp: the rules", cls="sm"))
    b.append(label(430, 114, "knows no key, no camera, no speaker", cls="xs muted"))
    b.append(label(430, 142, "step(controls, 1/60 s)", cls="xs mono"))
    for x, t, u, v in ((20, "main.cpp", "hands, eyes, ears", "a window"), (640, "tests/game", "the pilot", "no window")):
        b.append(box(x, 66, 200, 96, GREEN, opacity=0.12))
        b.append(label(x + 100, 94, t, cls="sm mono"))
        b.append(label(x + 100, 114, u, cls="xs"))
        b.append(label(x + 100, 142, v, cls="xs muted"))
    b.append(carrow(222, 100, 298, 100, uid, "green", GREEN, 1.6))
    b.append(label(260, 92, "wishes", cls="xs"))
    b.append(carrow(298, 136, 222, 136, uid, "amber", AMBER, 1.6))
    b.append(label(260, 154, "what is heard", cls="xs"))
    b.append(carrow(638, 100, 562, 100, uid, "green", GREEN, 1.6))
    b.append(label(600, 92, "wishes", cls="xs"))
    b.append(box(300, 8, 260, 34, AMBER, opacity=0.2))
    b.append(label(430, 30, "lamplighter.scene", cls="xs mono"))
    b.append(carrow(430, 42, 430, 64, uid, "amber", AMBER, 1.4))
    b.append(cline(20, 194, 840, 194, GREY, 1.4, dash="6 4"))
    b.append(label(452, 187, "above this line the game, below it only what is public", cls="xs muted", anchor="start"))
    for i, (t, w) in enumerate((("physics_scene", 128), ("figure", 84), ("scene_file", 104), ("world_renderer", 134), ("mixer", 80), ("actions", 84), ("overlay", 84))):
        x = 20 + sum((128, 84, 104, 134, 80, 84, 84)[:i]) + i * 20
        new = i < 2
        b.append(box(x, 208, w, 34, BLUE, opacity=0.34 if new else 0.14))
        b.append(label(x + w / 2, 230, t, cls="xs mono"))
    for x in (120, 430, 740):
        b.append(cline(x, 164, x, 206, BLUE, 1.2, dash="3 3"))
    b.append(label(20, 262, "dark: new in this lesson", cls="xs muted", anchor="start"))
    return svg(uid, 860, 272, "Who knows whom",
               "In the middle the rules of the game, which read a level. On the left the window with keys, camera and sound, on the right a test; both send wishes and hear what happens. All three stand on the "
               "engine's public headers: physics_scene and figure, which are new, and scene_file, world_renderer, mixer, actions and overlay.", b)


def pictures():
    """Three moments (§4)."""
    b = []
    for i, (n, t) in enumerate((("door", "at the door: the crates are in the way"), ("house", "inside: the camera does not go through the wall"), ("morning", "seven of seven"))):
        x = 10 + i * 312
        b.append(photo(n, x, 10, 300, 169))
        b.append(label(x + 150, 198, t, cls="xs"))
    return svg("g3", 944, 210, "Three moments", "Three pictures: the figure pushes crates away from the door of a house; the figure in the house beside a burning lantern, seen from near the wall; the same hills in the light of the morning.", b)


def level_map():
    """The level from above (§3)."""
    uid, b = "g4", heads("g4")
    k = 17.0
    ox, oz = 15.0, 14.0

    def at(x, z):
        return 14 + (x + ox) * k, 14 + (z + oz) * k
    with open(os.path.join(OUT, "l914_heights.txt"), encoding="utf-8") as fh:
        rows = [[float(v) for v in ln.split()] for ln in fh if ln.strip()]
    for r, row in enumerate(rows):
        for c, h in enumerate(row):
            x, z = at(-15 + c, -14 + r)
            if h > 0.18:
                b.append(f'<rect x="{x:.1f}" y="{z:.1f}" width="{k + 0.4}" height="{k + 0.4}" fill="{GREY}" opacity="{min(h, 3.7) / 3.7 * 0.62 + 0.05:.2f}"/>')
    x0, z0 = at(-8, -8)
    b.append(f'<rect x="{x0}" y="{z0}" width="{16 * k}" height="{16 * k}" fill="none" stroke="{GREY}" stroke-dasharray="4 3"/>')
    for name, x, z in (("house", -4, -5.0), ("stairs", 3.6, -7.3), ("landing", 7, -7.3), ("ramp", 8.9, -2.6), ("fountain", 2, 2.1), ("columns", 1.0, 5.6)):
        px, pz = at(x, z)
        b.append(label(px, pz + 4, name, cls="xs"))
    fx, fz = at(2, 2)
    b.append(f'<circle cx="{fx}" cy="{fz}" r="{1.45 * k:.1f}" fill="none" stroke="{GREY}" stroke-width="2"/>')
    dx, dz = at(-4.6, -2.5)
    b.append(cline(dx, dz, dx + 1.2 * k, dz, BLUE, 3))
    with open("assets/lamplighter.scene", encoding="utf-8") as fh:
        text = fh.read()
    way = [tuple(map(float, m.groups())) for m in re.finditer(r'entity "way \d+" \{ transform \{ position (\S+) 0 (\S+) \}', text)]
    pts = [at(0, 3)] + [at(*w) for w in way]
    b.append('<polyline points="' + " ".join(f"{x:.1f},{z:.1f}" for x, z in pts) + f'" fill="none" stroke="{GREEN}" stroke-width="1.8" stroke-dasharray="5 3"/>')
    b.append(f'<circle cx="{pts[0][0]}" cy="{pts[0][1]}" r="5" fill="{GREEN}"/>')
    lit = []
    for m in re.finditer(r'entity ("?[\w ]+"?) \{\s+transform \{ position (\S+) (\S+) (\S+);[^}]*\}\s+model \{ file lantern', text):
        lit.append((float(m.group(2)), float(m.group(4))))
    order = [0, 3, 5, 6, 1, 2, 4]
    for n, i in enumerate(order, 1):
        x, z = at(*lit[i])
        b.append(f'<circle cx="{x:.1f}" cy="{z:.1f}" r="{1.7 * k:.1f}" fill="{AMBER}" opacity="0.16"/>')
        b.append(f'<circle cx="{x:.1f}" cy="{z:.1f}" r="8" fill="{AMBER}"/>')
        b.append(f'<text x="{x:.1f}" y="{z + 4:.1f}" text-anchor="middle" class="xs mono t-inv">{n}</text>')
    for m in re.finditer(r'entity "crate \d" \{\s+transform \{ position (\S+) \S+ (\S+);', text):
        x, z = at(float(m.group(1)), float(m.group(2)))
        b.append(box(x - 5, z - 5, 10, 10, BLUE, opacity=0.5, rx=1))
    lx = 14 + 31 * k + 24
    for i, (c, t) in enumerate(((AMBER, "a lantern, and from where it can be lit"), (GREEN, "the pilot's way, by the author's marks"), (BLUE, "crates; the line is the door"), (GREY, "the darker, the higher"))):
        y = 40 + 30 * i
        b.append(box(lx, y - 10, 14, 12, c, opacity=0.5))
        b.append(label(lx + 22, y, t, cls="xs", anchor="start"))
    b.append(cline(lx, 190, lx + 5 * k, 190, GREY, 2))
    b.append(label(lx + 5 * k / 2, 208, "5 metres", cls="xs"))
    return svg(uid, int(lx + 260), int(28 + 31 * k), "The level from above",
               "A map of the courtyard and the hills round it with seven numbered lanterns: at the fountain, between the columns, in the hills south and west, in the house, on the landing above the stairs, and in the eastern hills. "
               "A dashed line joins them in this order.", b)


def flame():
    """How much is left (§6)."""
    b = []
    with open(os.path.join(OUT, "verify_914.log"), encoding="utf-8") as fh:
        log = fh.read()
    lit = [(float(m.group(1)), float(m.group(2)) / 100) for m in re.finditer(r"([\d.]+) s\s+lantern \d, with (\d+) % of a flame left", log)]
    x0, y0, w, h = 60, 16, 780, 150
    def at(t, f):
        return x0 + t / 28 * w, y0 + (1 - f) * h
    for f in (0, 0.5, 1):
        x, y = at(0, f)
        b.append(cline(x0, y, x0 + w, y, GREY, 0.7, dash="2 4"))
        b.append(label(x0 - 8, y + 4, f"{int(100 * f)} %", cls="xs mono", anchor="end"))
    pts, before = [at(0, 1)], 0.0
    for t, f in lit:
        pts += [at(t, f), at(t, 1)]
        x, _ = at(t, 0)
        b.append(f'<circle cx="{x:.1f}" cy="{at(t, 1)[1]:.1f}" r="4" fill="{AMBER}"/>')
        before = t
    b.append('<polyline points="' + " ".join(f"{x:.1f},{y:.1f}" for x, y in pts) + f'" fill="none" stroke="{AMBER}" stroke-width="2.4"/>')
    # and with the shortest flame that is enough: the same way, a steeper line
    pts, before = [at(0, 1)], 0.0
    for t, _ in lit:
        pts += [at(t, max(0.0, 1 - (t - before) / 5.0)), at(t, 1)]
        before = t
    b.append('<polyline points="' + " ".join(f"{x:.1f},{y:.1f}" for x, y in pts) + f'" fill="none" stroke="{RED}" stroke-width="1.3" stroke-dasharray="4 3"/>')
    for t in range(0, 26, 5):
        b.append(label(at(t, 0)[0], y0 + h + 16, f"{t} s", cls="xs mono"))
    b.append(box(300, 198, 14, 12, AMBER, opacity=0.6))
    b.append(label(320, 208, "a flame burns 22 seconds, as in the game", cls="xs", anchor="start"))
    b.append(box(590, 198, 14, 12, RED, opacity=0.4))
    b.append(label(610, 208, "5 seconds: only just enough", cls="xs", anchor="start"))
    return svg("g5", 880, 222, "How much of the flame is left", "A line that falls and jumps back to one hundred percent seven times, once for each lantern. It never falls below 78 percent. A second line, for a flame of five seconds, falls nearly to zero each time.", b)


def tap():
    """A key between two frames (§5)."""
    uid, b = "g6", heads("g6")
    x0, k, T = 60, 1.9, 100
    for i in range(5):
        x = x0 + i * T * k
        b.append(cline(x, 20, x, 134, GREY, 1.2))
        if i:
            b.append(label(x, 150, "“is it down?”", cls="xs"))
    b.append(label(x0, 150, "a frame", cls="xs muted"))
    for start, name, seen, tx in ((20, "60 ms", False, 30), (270, "60 ms", True, 45)):
        x = x0 + start * k
        c = GREEN if seen else RED
        b.append(box(x, 56, 60 * k, 26, c, opacity=0.3, rx=2))
        b.append(label(x + tx * k, 74, name, cls="xs mono"))
        b.append(label(x + 32 * k if seen else x + 30 * k, 48, "it is down when we ask" if seen else "down and up between two questions", cls="xs", anchor="start" if seen else "middle"))
    for i, t in ((1, "no"), (2, "no"), (3, "yes"), (4, "no")):
        b.append(label(x0 + i * T * k + 8, 118, t, cls="xs mono", anchor="start"))
    b.append(label(x0 + 4 * T * k + 20, 74, "100 ms a frame", cls="xs", anchor="start"))
    return svg(uid, 960, 162, "A key between two frames", "A line of time with five moments, a hundred milliseconds apart, at which the program asks whether a key is down. A tap of 60 milliseconds lies wholly between two of them and is never seen. Another "
               "lies across one of them and is seen.", b)


if __name__ == "__main__":
    for k, f in enumerate((hero, parts, pictures, level_map, tap, flame), 1):
        write(f"l914_fig{k}.svg", f())
