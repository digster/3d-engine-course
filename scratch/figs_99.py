#!/usr/bin/env python3
"""scratch/figs_99.py — Lesson 9.9's diagrams.

Same rules as 5.1-9.8's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. The numbers of Figure 4 are read from
scratch/verify_99.log.

THE COLOUR RULE, as this lesson reads it: blue is what is in use, green is new and complete, amber is
waiting, grey is over or idle, and red is broken.
"""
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


def fig1():
    """Quick and patient (§3)."""
    uid, b = "r1", heads("r1")
    x0, k = 150, 4.4   # pixels a millisecond
    b.append(label(x0 - 12, 42, "the file", cls="xs", anchor="end"))
    for i in range(5):
        w = 5 * k
        b.append(box(x0 + i * w, 28 + 22 * (1 - (i + 1) / 5), w - 1, 22 * (i + 1) / 5 + 1, AMBER, opacity=0.35, rx=0, width=0.7))
    b.append(box(x0 + 25 * k, 28, 145 * k, 23, BLUE, opacity=0.25, rx=0, width=0.7))
    b.append(label(x0 + 12.5 * k, 20, "being written", cls="xs"))
    b.append(label(x0 + 90 * k, 44, "whole", cls="xs"))
    b.append(cline(x0, 58, x0 + 170 * k, 58, GREY, 1))
    for t in (0, 25, 50, 75, 100, 125, 150):
        b.append(cline(x0 + t * k, 58, x0 + t * k, 63, GREY, 1))
        b.append(label(x0 + t * k, 75, f"{t} ms", cls="xs muted"))
    # The quick one looks every 8 ms.
    y = 112
    b.append(label(x0 - 12, y + 4, "quick", cls="xs", anchor="end"))
    for t in range(4, 60, 8):
        broken = t < 25
        changed = t in (4, 12, 20, 28)
        b.append(f'<circle cx="{x0 + t * k:.1f}" cy="{y}" r="{5 if changed else 2.5}" fill="{(RED if broken else GREEN) if changed else GREY}" opacity="{0.8 if changed else 0.5}"/>')
    b.append(label(x0 + 12 * k, y + 22, "three readings of half a file", cls="xs"))
    b.append(label(x0 + 40 * k, y - 12, "and one of the whole", cls="xs", anchor="start"))
    # The patient one.
    y = 168
    b.append(label(x0 - 12, y + 4, "patient", cls="xs", anchor="end"))
    b.append(hollow(x0 + 28 * k, y - 9, 100 * k, 18, AMBER, dash="4 3"))
    b.append(label(x0 + 78 * k, y + 4, "nothing has happened for 100 ms", cls="xs"))
    for t in (4, 12, 20, 28):
        b.append(f'<circle cx="{x0 + t * k:.1f}" cy="{y}" r="2.5" fill="{GREY}" opacity="0.7"/>')
    b.append(f'<circle cx="{x0 + 132 * k:.1f}" cy="{y}" r="5" fill="{GREEN}" opacity="0.8"/>')
    b.append(label(x0 + 135 * k, y + 4, "one reading", cls="xs", anchor="start"))
    return svg(uid, 930, 196, "Two ways to wait for a file",
               "A file is written in five steps over 25 milliseconds. A quick reader looks every 8 milliseconds and reads whenever the time of the "
               "file has changed: three times half a file and then the whole. A patient one waits until nothing has happened for a "
               "hundred milliseconds and reads once.", b)


def fig2():
    """New data behind an old handle (§4)."""
    uid, b = "r2", heads("r2")
    for i in range(5):
        b.append(box(30, 20 + i * 34, 130, 26, BLUE, opacity=0.16))
        b.append(label(95, 37 + i * 34, ("a post", "a post", "the floor", "the plinth", "and 70 more")[i], cls="xs"))
        b.append(carrow(162, 33 + i * 34, 276, 101, uid, "blue", BLUE, 1.0))
    b.append(label(218, 26, "a handle", cls="xs"))
    b.append(box(282, 82, 150, 38, BLUE, opacity=0.25))
    b.append(label(357, 98, "place 0, gen. 1", cls="xs mono"))
    b.append(label(357, 113, "in the store", cls="xs muted"))
    b.append(hollow(500, 34, 150, 38, GREY, dash="4 3"))
    b.append(label(575, 57, "the old mesh", cls="xs muted"))
    b.append(box(500, 130, 150, 38, GREEN, opacity=0.28))
    b.append(label(575, 153, "the new mesh", cls="xs"))
    b.append(carrow(434, 96, 497, 62, uid, "grey", GREY, 1.2, dash="4 3"))
    b.append(carrow(434, 108, 497, 142, uid, "green", GREEN, 1.8))
    b.append(box(730, 82, 170, 38, AMBER, opacity=0.25))
    b.append(label(815, 98, "a copy, on the card", cls="xs"))
    b.append(label(815, 113, "of the old one", cls="xs muted"))
    b.append(carrow(652, 53, 727, 92, uid, "grey", GREY, 1.2, dash="4 3"))
    b.append(carrow(652, 149, 727, 112, uid, "amber", AMBER, 1.6))
    b.append(label(700, 160, "changed(h)", cls="xs mono", anchor="start"))
    return svg(uid, 930, 200, "One entry changes, and seventy-four things have a new mesh",
               "Five boxes for the 74 things that draw a cube, each with a handle to one entry of the store. The entry pointed to the old "
               "mesh and now points to the new one. The graphics card has a copy of the old one, and has to be told.", b)


def fig3():
    """The way of a shader (§5)."""
    uid, b = "r3", heads("r3")

    def step(x, y, w, a, c, col, o=0.22):
        b.append(box(x, y, w, 42, col, opacity=o))
        b.append(label(x + w / 2, y + 18, a, cls="xs mono" if "." in a else "xs"))
        b.append(label(x + w / 2, y + 33, c, cls="xs muted"))
    step(24, 30, 140, "sky.frag.hlsl", "you save it", AMBER)
    step(214, 30, 150, "cmake --build", "another process", AMBER)
    step(414, 30, 150, "the finished mark", "touched at the end", AMBER)
    step(614, 30, 140, "new programs", "made beside the old", GREEN)
    step(804, 30, 110, "swap", "between frames", BLUE)
    for x0, x1, c, h in ((164, 214, AMBER, "amber"), (364, 414, AMBER, "amber"), (564, 614, AMBER, "amber"), (754, 804, GREEN, "green")):
        b.append(carrow(x0 + 3, 51, x1 - 4, 51, uid, h, c, 1.5))
    b.append(label(189, 24, "seen", cls="xs"))
    b.append(label(589, 24, "seen", cls="xs"))
    b.append(box(214, 122, 350, 34, RED, opacity=0.16))
    b.append(label(389, 143, "sky.frag.hlsl:72:1: error: expected …", cls="xs mono"))
    b.append(carrow(289, 74, 289, 118, uid, "red", RED, 1.4))
    b.append(label(298, 100, "it does not compile", cls="xs", anchor="start"))
    b.append(carrow(684, 74, 684, 120, uid, "red", RED, 1.4))
    b.append(label(693, 100, "it does not fit", cls="xs", anchor="start"))
    b.append(carrow(612, 139, 568, 139, uid, "red", RED, 1.4))
    b.append(box(616, 122, 298, 34, BLUE, opacity=0.22))
    b.append(label(765, 143, "the old ones go on drawing", cls="xs"))
    return svg(uid, 938, 172, "What happens to a shader that you save",
               "Five steps: the source is saved, the build runs as another process, its finished mark is touched, new programs are made beside the "
               "old ones, and they are swapped between two frames. If the shader does not compile or does not fit, the message goes to the "
               "screen and the old ones go on drawing.", b)


def fig4():
    """Where the time goes (§8)."""
    b = []
    k = 0.78
    rows = [("a scene", [(125, 0), (100, 1), (16, 3), (LAT["world.scene"], 2)]), ("a model", [(125, 0), (100, 1), (16, 3), (LAT["lantern.glb"], 2)]),
            ("a shader", [(125, 0), (100, 1), (16, 3), (BUILD, 4), (125, 0), (100, 1), (16, 3), (SWAP, 2)])]
    look = {0: (GREY, 0.25), 1: (AMBER, 0.30), 2: (GREEN, 0.35), 3: (GREY, 0.6), 4: (BLUE, 0.28)}
    for i, (name, parts) in enumerate(rows):
        y, x = 16 + i * 38, 100.0
        b.append(label(90, y + 17, name, cls="xs", anchor="end"))
        for ms, what in parts:
            c, o = look[what]
            b.append(box(x, y, max(ms * k - 1, 0.8), 26, c, opacity=o, rx=0, width=0.7))
            if ms * k > 40:
                b.append(label(x + ms * k / 2, y + 17, f"{ms:.0f}", cls="xs mono"))
            x += ms * k
        b.append(label(x + 8, y + 17, f"{sum(p[0] for p in parts):.0f} ms", cls="xs mono", anchor="start"))
    for i, (what, t) in enumerate(((0, "until somebody asks"), (1, "at rest"), (3, "the next frame"), (4, "the build"), (2, "the work itself"))):
        c, o = look[what]
        x = 100 + i * 158
        b.append(box(x, 142, 13, 12, c, opacity=o))
        b.append(label(x + 20, 152, t, cls="xs", anchor="start"))
    return svg("r4", 930, 166, "From saving to seeing",
               "Bars of milliseconds. For a scene and a model almost everything is waiting: 125 until the watcher asks, a hundred at rest, and "
               "one frame. For a shader the same twice, with the build in between, and making the new programs at the end.", b)


with open(os.path.join(OUT, "verify_99.log"), encoding="utf-8") as _fh:
    _t = _fh.read()
LAT = {m.group(1): float(m.group(2)) for m in re.finditer(r"^  (\S+)\s+\d+ ms\s+\d+ ms\s+([\d.]+) ms$", _t, re.M)}
SWAP = float(re.search(r"and swapped: (\d+) ms", _t).group(1))
BUILD = float(re.search(r"in all formats: (\d+) ms", _t).group(1))

if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4), 1):
        write(f"l99_fig{k}.svg", f())
