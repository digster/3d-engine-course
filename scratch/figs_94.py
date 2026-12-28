#!/usr/bin/env python3
"""scratch/figs_94.py — Lesson 9.4's diagrams.

Same rules as 5.1-9.3's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. Figure 1 is drawn from scratch/l94_bands.json, which
verify_94.py --bands writes; the other numbers are transcribed from scratch/verify_94.log. The
pictures of Figure 2 are gltf_view's own (scratch/l94_img_*).

THE COLOUR RULE, as this lesson reads it: a colour is a THREAD, everywhere, and the same four as
in `gltf_view --show-threads`: blue the main one, amber, green and red the workers. Grey is work
that one thread does while the others wait.
"""
import base64
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from figs_510 import svg, box, hollow, label, AMBER, BLUE, GREEN, RED, GREY   # noqa: E402
from figs_610 import cline                                                    # noqa: E402
from figs_71 import cmarker, carrow                                           # noqa: E402
from figs_813 import para                                                     # noqa: E402

OUT = "scratch"
THREAD = (BLUE, AMBER, GREEN, RED)
NAMES = ("main", "worker 1", "worker 2", "worker 3")


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def picture(x, y, w, h, name):
    with open(os.path.join(OUT, f"l94_img_{name}.jpg"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="data:image/jpeg;base64,{data}"/>'


def fig1():
    """Equal shares, or bands on demand (§4)."""
    uid, b = "j1", []
    with open(os.path.join(OUT, "l94_bands.json"), encoding="utf-8") as fh:
        runs = json.load(fh)
    x0, x1, most = 110, 930, 9000.0

    def at(us):
        return x0 + (x1 - x0) * us / most
    y = 30
    for how, title in (("shares", "four equal shares"), ("bands", "thirty-four bands, each taken by whoever is ready")):
        r = runs[how]
        b.append(label(26, y, title, cls="sm", anchor="start"))
        b.append(label(x1, y, f"{r['us'] / 1000:.2f} ms", cls="xs mono", anchor="end"))
        for t in range(4):
            yy = y + 14 + t * 24
            b.append(label(26, yy + 14, NAMES[t], cls="xs", anchor="start"))
            b.append(cline(x0, yy + 19, x1, yy + 19, GREY, 0.4))
            for w in r["work"]:
                if int(w["thread"]) == t:
                    b.append(box(at(w["start"]), yy, max(at(w["end"]) - at(w["start"]) - 0.6, 0.6), 17, THREAD[t], opacity=0.5, rx=1.5, width=0.7))
        b.append(cline(at(r["us"]), y + 8, at(r["us"]), y + 14 + 4 * 24, GREY, 1.2, dash="4 3"))
        y += 14 + 4 * 24 + 32
    for ms in range(0, 9, 2):
        b.append(label(at(ms * 1000), y - 12, f"{ms} ms", cls="xs mono muted"))
    return svg(uid, 960, y, "Who drew what, when",
               "Two timelines of four threads. With four equal shares the threads finish at different times, and the frame waits for "
               "the last. With thirty-four bands taken on demand, all four finish within a fraction of a millisecond of each other.", b)


def fig2():
    """The same picture (§7)."""
    uid, b = "j2", []
    for k, (name, text) in enumerate((("who1", "one run"), ("who2", "the next"), ("plain", "both, without the tint"))):
        x = 26 + k * 304
        b.append(label(x, 24, text, cls="sm", anchor="start"))
        b.append(picture(x, 34, 292, 195, name))
    for t in range(4):
        b.append(box(26 + t * 110, 244, 12, 12, THREAD[t], opacity=0.6))
        b.append(label(44 + t * 110, 254, NAMES[t], cls="xs", anchor="start"))
    return svg(uid, 952, 270, "The picture does not say who drew it",
               "Three renders of the lantern. In the first two every band of sixteen rows is tinted by the thread that drew it, "
               "and the bands are shared out differently in the two runs. The third is the picture without the tint.", b)


def fig3():
    """The life of a loop (§3)."""
    uid, b = "j3", [cmarker("j3", "blue", BLUE), cmarker("j3", "grey", GREY)]
    lanes = [("main", BLUE), ("worker 1", AMBER), ("worker 2", GREEN)]
    for i, (n, _) in enumerate(lanes):
        y = 74 + i * 58
        b.append(label(26, y + 4, n, cls="xs", anchor="start"))
        for a, z in (((100, 104), (148, 152), (218, 222), (236, 240)), ((100, 290), ), ((100, 300), (592, 634)))[i]:
            b.append(cline(a, y, z, y, GREY, 0.5))

    def piece(lane, x, w, n):
        b.append(box(x, 74 + lane * 58 - 12, w, 24, lanes[lane][1], opacity=0.4))
        b.append(label(x + w / 2, 74 + lane * 58 + 4, str(n), cls="xs mono"))
    b.append(hollow(104, 62, 44, 24, GREY))
    b.append(label(126, 78, "publish", cls="xs"))
    for x, w, n in ((152, 66, 0), (240, 70, 1), (314, 88, 4), (406, 60, 7), (470, 80, 9)):
        piece(0, x, w, n)
    b.append(box(222, 62, 14, 24, GREY, opacity=0.4))
    b.append(label(229, 48, "ring", cls="xs"))
    for x, w, n in ((290, 74, 2), (368, 90, 5), (462, 70, 8), (536, 96, 11)):
        piece(1, x, w, n)
    for x, w, n in ((300, 100, 3), (404, 76, 6), (484, 108, 10)):
        piece(2, x, w, n)
    b.append(carrow(232, 88, 286, 122, uid, "grey", GREY, 1.2, dash="4 3"))
    b.append(carrow(230, 88, 296, 180, uid, "grey", GREY, 1.2, dash="4 3"))
    b.append(hollow(554, 62, 76, 24, GREY, dash="4 3"))
    b.append(label(592, 78, "waits", cls="xs"))
    b.append(cline(554, 40, 554, 214, GREY, 0.8, dash="3 3"))
    b.append(label(554, 34, "no pieces left", cls="xs"))
    b.append(cline(634, 40, 634, 214, BLUE, 1.2))
    b.append(label(640, 34, "the last has left: parallel_for returns", cls="xs", anchor="start"))
    t, _ = para(666, 84, "A piece is a number, taken by adding one to a counter. Between ‘no pieces left’ and ‘the last has left’ the loop "
                         "is still being looked at, and it lives on the main thread's stack.", 44)
    b += t
    return svg(uid, 960, 226, "The life of a loop",
               "A timeline of three threads. Main publishes the loop, does piece 0, sees what it cost and rings for the others. "
               "Worker 1 and worker 2 arrive and take pieces by number. When none are left main waits until the last worker has "
               "left, and then returns.", b)


def fig4():
    """How fine to cut (§5)."""
    uid, b = "j4", []
    rows = GRAIN
    x0, x1, y0, y1 = 90, 640, 40, 236

    def px(us):
        return x0 + (x1 - x0) * (math.log10(us) + 3) / (math.log10(2000) + 3)

    def py(f):
        return y1 - (y1 - y0) * f / 4.4
    for f in range(0, 5):
        b.append(cline(x0, py(f), x1, py(f), GREY, 0.4 if f != 1 else 1.2, dash=None if f != 1 else "4 3"))
        b.append(label(x0 - 10, py(f) + 4, str(f), cls="xs mono muted", anchor="end"))
    for us, t in ((0.001, "1 ns"), (0.01, "10 ns"), (0.1, "100 ns"), (1, "1 µs"), (10, "10 µs"), (100, "100 µs"), (1000, "1 ms")):
        b.append(label(px(us), y1 + 18, t, cls="xs mono muted"))
    b.append(label((x0 + x1) / 2, y1 + 38, "how long a piece takes", cls="xs"))
    b.append(label(26, 26, "times faster than one thread", cls="sm", anchor="start"))
    pts = " ".join(f"{px(us):.1f},{py(f):.1f}" for us, f in rows)
    b.append(f'<polyline points="{pts}" fill="none" stroke="{BLUE}" stroke-width="2"/>')
    for us, f in rows:
        b.append(f'<circle cx="{px(us):.1f}" cy="{py(f):.1f}" r="4" fill="{RED if f < 1 else BLUE}"/>')
    for y, title, text in ((54, "too fine", "Handing out a piece costs 22 ns, and here the piece itself takes 2. Four threads are forty-six times slower than one."),
                           (130, "right", "A few microseconds to a few hundred. The curve is flat there, so there is no need to be exact."),
                           (200, "too coarse", "Four pieces for four threads: the first is done alone, to see what it costs, and nobody can help with the last.")):
        b.append(label(672, y, title, cls="sm", anchor="start"))
        t, _ = para(672, y + 17, text, 46)
        b += t
    return svg(uid, 960, 286, "How fine to cut",
               "A curve of speed-up against the length of a piece, on a logarithmic scale from two nanoseconds to two milliseconds. It "
               "starts near zero, crosses one at a tenth of a microsecond, is flat near four from a few microseconds to about a "
               "hundred, and falls to two when there are only four pieces.", b)


def fig5():
    """Amdahl (§6)."""
    uid, b = "j5", []
    stages = [("sky", BLUE, 0.45), ("draw", GREEN, 0.45), ("post", AMBER, 0.45), ("shadow", GREY, 0.45), ("collect", GREY, 0.8)]
    x0, scale = 150, 13.2
    b.append(label(26, 26, "one frame of the lantern, in milliseconds", cls="sm", anchor="start"))
    y = 44
    for name, cells, total in FRAME:
        b.append(label(26, y + 17, name, cls="xs", anchor="start"))
        x = x0
        for (s, colour, op), ms in zip(stages, cells):
            w = ms * scale
            b.append(box(x, y, w, 24, colour, opacity=op, rx=1.5, width=0.7))
            if w > 44:
                b.append(label(x + w / 2, y + 16, f"{ms:.1f}", cls="xs mono"))
            x += w
        b.append(label(x + 8, y + 17, f"{total:.1f}", cls="xs mono", anchor="start"))
        y += 32
    xe = x0 + 5.62 * scale
    b.append(box(x0, y + 6, xe - x0, 14, GREY, opacity=0.6, rx=1.5, width=0.7))
    b.append(label(xe + 8, y + 17, "5.6: what no number of threads can shorten, until somebody shares that out too", cls="xs", anchor="start"))
    y += 40
    x = 26
    for s, colour, op in stages:
        b.append(box(x, y, 12, 12, colour, opacity=op))
        b.append(label(x + 18, y + 10, s if s not in ("shadow", "collect") else f"{s} (one thread)", cls="xs", anchor="start"))
        x += 90 if s in ("sky", "draw", "post") else 150
    return svg(uid, 960, y + 24, "A frame, shared out one stage at a time",
               "Stacked bars. On one thread the frame takes 53.5 milliseconds: sky 16.8, draw 18.2, post 12.9, shadow 5.0, collect "
               "0.7. With the sky and the drawing on four threads, 28.4. With post as well, 20.2. The shadow map and collect, 5.6 "
               "together, are the same in all three.", b)


GRAIN = [(0.002, 0.02), (0.013, 0.26), (0.101, 1.21), (0.805, 3.36), (6.44, 3.80), (51.5, 3.70), (412, 3.11), (1649, 1.93)]
FRAME = [("one thread", (16.81, 18.16, 12.88, 4.95, 0.67), 53.47),
         ("four, sky and draw", (4.74, 5.66, 12.88, 4.52, 0.64), 28.44),
         ("four, and post", (4.74, 5.66, 4.60, 4.52, 0.64), 20.16)]

for i, f in enumerate((fig1, fig2, fig3, fig4, fig5), 1):
    write(f"l94_fig{i}.svg", f())
