#!/usr/bin/env python3
"""scratch/figs_96.py — Lesson 9.6's diagrams.

Same rules as 5.1-9.5's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. Figures 4 and 6 are drawn from what verify_96.py
wrote (scratch/l96_*.json), and Figure 2 from one such file of an earlier day (l96_before.json); the
numbers of Figure 5 are transcribed from scratch/verify_96.log.

THE COLOUR RULE, as this lesson reads it: blue is work of ours, amber is the graphics card's,
grey is waiting, and red is time that bought nothing.
"""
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


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def noted(name):
    with open(os.path.join(OUT, f"l96_{name}.json"), encoding="utf-8") as fh:
        return json.load(fh)


def heads(uid):
    return [cmarker(uid, "blue", BLUE), cmarker(uid, "red", RED), cmarker(uid, "grey", GREY)]


def fig1():
    """Four witnesses (§2)."""
    uid, b = "p1", heads("p1")
    work = ((0, 90, "A"), (90, 60, "B"), (150, 210, "C"), (360, 50, "A"), (410, 110, "D"), (520, 80, "B"))
    x0 = 150
    b.append(label(140, 52, "what happened", cls="sm", anchor="end"))
    for x, w, n in work:
        b.append(box(x0 + x, 34, w - 2, 28, BLUE, opacity=0.18 + 0.12 * "ABCD".index(n)))
        b.append(label(x0 + x + w / 2, 52, n, cls="xs mono"))
    b.append(label(140, 106, "the stopwatch", cls="sm", anchor="end"))
    for i, (n, ms) in enumerate((("A", 140), ("B", 140), ("C", 210), ("D", 110))):
        b.append(label(x0 + 20 + i * 150, 106, f"{n}: {ms}", cls="xs mono", anchor="start"))
        b.append(box(x0 + 66 + i * 150, 96, ms * 0.36, 12, BLUE, opacity=0.18 + 0.12 * i))
    b.append(label(140, 158, "the diary", cls="sm", anchor="end"))
    for x, w, n in work:
        b.append(cline(x0 + x, 142, x0 + x, 164, BLUE, 1.0))
        b.append(label(x0 + x + 4, 158, f"{n} {x}", cls="xs mono", anchor="start"))
    b.append(cline(x0 + 600, 142, x0 + 600, 164, BLUE, 1.0))
    b.append(label(140, 212, "the passer-by", cls="sm", anchor="end"))
    seen = {}
    for k in range(20):
        x = 15 + k * 30
        n = next(n for a, w, n in work if a <= x < a + w)
        seen[n] = seen.get(n, 0) + 1
        b.append(cline(x0 + x, 64, x0 + x, 72, GREY, 0.8))   # when they looked in
        b.append(cline(x0 + x, 190, x0 + x, 197, GREY, 0.8))
        b.append(label(x0 + x, 212, n, cls="xs mono"))
    for i, (n, t) in enumerate((("the stopwatch", "How much of each, and not when. Always on. (3.10)"), ("the diary", "When, on which thread, inside what. Only what has a name."),
                                ("the passer-by", "Looks in now and then, and notes the instruction. Needs no names."), ("the experiment", "Change one thing. The only one that can say why."))):
        x = 26 + (i % 2) * 470
        y = 254 + (i // 2) * 22
        b.append(label(x, y, n, cls="xs mono", anchor="start"))
        b.append(label(x + 112, y, t, cls="xs muted", anchor="start"))
    return svg(uid, 960, 292, "Four witnesses of the same time",
               "A row of work zones A to D as they happened. Below, what a stopwatch keeps: one sum for each. Then what a diary "
               "keeps: every beginning and end. Then what a passer-by notes: which zone was running at twenty regular moments.", b)


def fig2():
    """A frame on four threads, as recorded (§3)."""
    uid, b = "p2", []
    d = noted("before")   # recorded before `measure` was moved out of every frame: §3 is about the gap it left
    begin, end = d["frame"]
    x0, x1 = 100, 940

    def at(ts):
        return x0 + (x1 - x0) * (ts - begin) / (end - begin)
    b.append(label(92, 37, "stages", cls="xs", anchor="end"))
    for name, ts, dur in d["lanes"]["main"]:
        if name in ("sky", "shadow", "collect", "draw", "post"):
            b.append(box(at(ts), 22, max(at(ts + dur) - at(ts) - 1, 1), 24, BLUE, opacity=0.14))
            if dur > 900:
                b.append(label((at(ts) + at(ts + dur)) / 2, 38, f"{name} {dur / 1000:.1f}", cls="xs mono"))
    for i, lane in enumerate(("main", "worker 1", "worker 2", "worker 3")):
        y = 62 + i * 34
        b.append(label(92, y + 16, lane, cls="xs", anchor="end"))
        b.append(cline(x0, y + 25, x1, y + 25, GREY, 0.4))
        if lane == "main":   # what it did alone
            for name, ts, dur in d["lanes"][lane]:
                if name in ("shadow", "collect"):
                    b.append(box(at(ts), y, max(at(ts + dur) - at(ts) - 0.6, 0.6), 23, RED, opacity=0.35, rx=1.5, width=0.7))
        for name, ts, dur in d["lanes"].get(lane, []):
            if name == "piece":
                b.append(box(at(ts), y, max(at(ts + dur) - at(ts) - 0.5, 0.5), 23, BLUE, opacity=0.45, rx=1.5, width=0.6))
            elif name == "wait for the others" and dur > 60:
                b.append(box(at(ts), y, at(ts + dur) - at(ts), 23, GREY, opacity=0.35, rx=1.5, width=0.6))
    y = 62 + 4 * 34 + 6
    for ms in range(0, int((end - begin) / 1000) + 1, 2):
        x = at(begin + ms * 1000)
        b.append(cline(x, y - 4, x, y, GREY, 0.8))
        b.append(label(x, y + 14, f"{ms}", cls="xs mono muted"))
    b.append(label(x0 - 8, y + 14, "ms", cls="xs mono muted", anchor="end"))
    for i, (c, t, o) in enumerate(((BLUE, "a piece of a loop", 0.45), (RED, "main alone, three processors idle", 0.35), (GREY, "waiting for the others", 0.35))):
        b.append(box(100 + i * 250, y + 26, 14, 12, c, opacity=o))
        b.append(label(120 + i * 250, y + 36, t, cls="xs", anchor="start"))
    return svg(uid, 960, y + 52, "A frame of the viewer, as it was recorded",
               "Four lanes, one for each thread, over the twenty milliseconds of a frame. Pieces of loops fill all four lanes during sky, "
               "draw and post. During shadow and collect only the main thread works.", b)


def fig3():
    """A division of four, for two (§4)."""
    uid, b = "p3", heads("p3")

    def reg(y, name, cells):
        b.append(label(150, y + 21, name, cls="xs", anchor="end"))
        for i, (t, c) in enumerate(cells):
            b.append(box(162 + i * 142, y, 136, 32, c, opacity=0.25 if c != RED else 0.35))
            b.append(label(230 + i * 142, y + 21, t, cls="xs mono"))
    reg(24, "the direction", (("x = 0.932", BLUE), ("y = 0.307", BLUE), ("−1.02 · 10³⁴", GREY), ("4.59 · 10⁻⁴¹", RED)))
    reg(64, "÷ its length", (("0.983", BLUE), ("0.983", BLUE), ("1", GREY), ("1", GREY)))
    b.append(label(302, 118, "what we asked for", cls="xs"))
    b.append(label(586, 118, "what comes along", cls="xs"))
    b.append(cline(164, 104, 440, 104, BLUE, 1.2))
    b.append(cline(448, 104, 724, 104, GREY, 1.2))
    b.append(hollow(446, 148, 138, 30, GREY))
    b.append(hollow(588, 148, 138, 30, RED))
    b.append(label(515, 168, "f7fbc2a0", cls="xs mono"))
    b.append(label(657, 168, "00007fff", cls="xs mono"))
    b.append(carrow(515, 146, 515, 126, uid, "grey", GREY, 1.1))
    b.append(carrow(657, 146, 657, 126, uid, "red", RED, 1.1))
    b.append(label(436, 168, "the pointer 0x00007ffff7fbc2a0, left there by the program loader", cls="xs muted", anchor="end"))
    t, _ = para(748, 40, "One instruction divides four numbers. The compiler needs two of them, and the other two are whatever lay on the "
                         "stack. If one of those is a denormal, the whole instruction takes a hundred cycles more.", 34)
    b += t
    return svg(uid, 960, 192, "Four divisions for the price of one, unless",
               "A register with four lanes: x, y and two lanes of leftovers, divided by the length, the length, one and one. The "
               "leftovers are the two halves of an old pointer, and the upper half, read as a float, is a denormal number.", b)


def fig4():
    """The bill, and what the shadows depend on (§5, §6)."""
    uid, b = "p4", []
    groups = {}
    for ms, name in noted("passes"):
        if name.startswith(("all of", "nothing", "uploads")):
            continue
        k = "bloom" if name.startswith("bloom") else "sparks" if "spark" in name else "lamps' shadows" if name in ("point shadow", "spot shadow") else "sun's shadows" if name == "cascade" else name
        groups[k] = groups.get(k, 0.0) + ms
    total = sum(groups.values())
    b.append(label(26, 26, f"one frame, pass by pass: {total:.0f} ms", cls="sm", anchor="start"))
    x = 26.0
    for i, (k, ms) in enumerate(groups.items()):
        w = 908 * ms / total
        b.append(box(x, 38, max(w - 2, 1), 30, AMBER, opacity=0.2 + 0.1 * (i % 3)))
        if w > 40:
            b.append(label(x + w / 2, 57, k if w > 90 else k.split("'")[0], cls="xs"))
        b.append(label(x + w / 2, 84, f"{ms:.1f}" if w > 20 else "", cls="xs mono muted"))
        x += w
    m = noted("model")
    b.append(label(26, 122, "the sun's shadows: three maps", cls="sm", anchor="start"))
    rows = (("2048 × 2048 texels, 219 draws", m["2048 x 2048"][0]), ("1024 × 1024", m["1024 x 1024"][0]), ("512 × 512", m["512 x 512"][0]),
            ("2048, and 1,000 pebbles", m["2048, and 1000 things more"][0]), ("2048, and 4,000 pebbles", m["2048, and 4000 things more"][0]),
            ("the same, a draw for each mesh", m["batched"][0]))
    for i, (t, ms) in enumerate(rows):
        y = 134 + i * 24
        b.append(label(236, y + 14, t, cls="xs", anchor="end"))
        b.append(box(246, y, 620 * ms / 125, 17, AMBER, opacity=0.25 if i < 5 else 0.5))
        b.append(label(254 + 620 * ms / 125, y + 13, f"{ms:.1f} ms", cls="xs mono", anchor="start"))
    return svg(uid, 960, 290, "The bill, and what the shadows depend on",
               "Above, a bar of one frame's passes: the scene is two thirds of it. Below, bars for the three cascades: halving their size "
               "saves a third, and four thousand more casters multiply their cost by eight, until casters of one mesh are drawn together.", b)


def fig5():
    """Sorted, and grouped (§7)."""
    uid, b = "p5", heads("p5")
    kinds = "CABACBACAB"
    shade = {"A": 0.15, "B": 0.35, "C": 0.6}

    def row(x, y, text, w=30):
        for i, k in enumerate(text):
            b.append(box(x + i * w, y, w - 3, 24, BLUE, opacity=shade[k]))
            b.append(label(x + i * w + (w - 3) / 2, y + 16, k, cls="xs mono"))
    b.append(label(26, 26, "sorted: every thing is compared with others, over and over", cls="sm", anchor="start"))
    row(26, 38, kinds)
    b.append(carrow(346, 50, 420, 50, uid, "blue", BLUE, 1.4))
    b.append(label(383, 42, "n log n", cls="xs mono"))
    row(432, 38, "".join(sorted(kinds)))
    b.append(label(26, 104, "grouped: every thing is asked once what it is", cls="sm", anchor="start"))
    row(26, 116, kinds)
    b.append(carrow(346, 128, 420, 128, uid, "blue", BLUE, 1.4))
    b.append(label(383, 120, "n", cls="xs mono"))
    for i, (k, n) in enumerate((("C", 3), ("A", 4), ("B", 3))):
        b.append(box(432 + i * 72, 116, 64, 24, BLUE, opacity=shade[k]))
        b.append(label(464 + i * 72, 132, f"{k}: {n}", cls="xs mono"))
    b.append(label(654, 132, "then sort these three", cls="xs muted", anchor="start"))
    for i, (n, a, g) in enumerate(((1000, 113, 50), (10000, 1722, 528), (50000, 11571, 2967))):
        x = 792
        y = 34 + i * 40
        b.append(label(x, y + 14, f"{n:,}", cls="xs mono", anchor="end"))
        b.append(box(x + 8, y, 130, 11, BLUE, opacity=0.2))
        b.append(box(x + 8, y + 13, 130 * g / a, 11, BLUE, opacity=0.6))
    b.append(label(800, 20, "time, sorted and grouped", cls="xs muted", anchor="start"))
    return svg(uid, 960, 160, "Sorted, and grouped",
               "Ten things of three kinds. Sorting compares them n log n times to bring equal ones together. Grouping asks each once and "
               "counts, and only the three kinds are sorted. At ten thousand things grouping takes under a third of the time.", b)


def fig6():
    """Smaller steps or more sweeps (§8)."""
    uid, b = "p6", []
    rows = noted("steps")
    x0, x1, y0, y1 = 70, 640, 24, 216

    def px(us):
        return x0 + (x1 - x0) * math.log(us / 40) / math.log(520 / 40)

    def py(n):
        return y1 - (y1 - y0) * n / 16
    for n in range(0, 17, 4):
        b.append(cline(x0, py(n), x1, py(n), GREY, 0.4))
        b.append(label(x0 - 8, py(n) + 4, str(n), cls="xs mono muted", anchor="end"))
    for us in (50, 100, 200, 400):
        b.append(cline(px(us), y1, px(us), y1 + 4, GREY, 0.8))
        b.append(label(px(us), y1 + 18, f"{us} µs", cls="xs mono muted"))
    b.append(label(x0, 14, "crates that stand for ten seconds", cls="xs muted", anchor="start"))
    for want, c in ((lambda s, w: s == 1, BLUE), (lambda s, w: s > 1 or w == 8, AMBER)):
        pts = sorted((t, n, int(s), int(w)) for s, w, n, t in rows if want(s, w))
        for a, z in zip(pts, pts[1:]):
            b.append(cline(px(a[0]), py(a[1]), px(z[0]), py(z[1]), c, 1.4))
        for t, n, s, w in pts:
            b.append(f'<circle cx="{px(t):.1f}" cy="{py(n):.1f}" r="4.5" fill="{c}" fill-opacity="0.8"/>')
            if not (s == 1 and w == 8 and c == AMBER) and w != 64:
                up = c == BLUE
                b.append(label(px(t), py(n) + (-14 if up or s == 16 else 20), f"{s} × {w}", cls="xs mono"))
    b.append(f'<circle cx="676" cy="60" r="4.5" fill="{BLUE}" fill-opacity="0.8"/>')
    b.append(label(688, 64, "one step, more sweeps", cls="xs", anchor="start"))
    b.append(f'<circle cx="676" cy="84" r="4.5" fill="{AMBER}" fill-opacity="0.8"/>')
    b.append(label(688, 88, "more steps, fewer sweeps in each", cls="xs", anchor="start"))
    t, _ = para(668, 120, "Steps × sweeps. The time is for ten crates and one frame. A step has to find all contacts again, a sweep does not, "
                          "so small steps begin by costing more. But sweeps stop helping.", 46)
    b += t
    return svg(uid, 960, 246, "Smaller steps, or more sweeps",
               "Crates that stand against microseconds a frame. More sweeps in one step rise from five crates to seven and then hardly "
               "at all. More and smaller steps do worse up to two hundred microseconds and then reach fourteen.", b)


if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4, fig5, fig6), 1):
        write(f"l96_fig{k}.svg", f())
