#!/usr/bin/env python3
"""scratch/figs_92.py — Lesson 9.2's diagrams.

Same rules as 5.1-9.1's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. Numbers are transcribed from scratch/verify_92.log
and scratch/verify_92_first.log. The pictures in Figure 4 are the lantern's own shot and
golden (scratch/l92_img_*), embedded as data URIs like 6.19's.

THE COLOUR RULE, as this lesson reads it:
  GREEN = caught, or still true      RED = missed      AMBER = ran, and noticed nothing
  BLUE  = the thing being tested     GREY = everything else
"""
import base64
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


def picture(x, y, w, h, name):
    with open(os.path.join(OUT, f"l92_img_{name}"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    kind = "jpeg" if name.endswith("jpg") else "png"
    return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="data:image/{kind};base64,{data}"/>'


def fig1():
    """The census (§1)."""
    uid, b = "m1", []
    b.append(label(26, 26, "Fifty-three harnesses, printed on fifty-three pages, run today", cls="sm", anchor="start"))
    kinds = [(GREEN, 19, "still true"), (AMBER, 14, "a picture, hashed on another machine"), (AMBER, 4, "“faster than”, on another machine"),
             (AMBER, 3, "the last bits, or a chaotic system"), (RED, 13, "no longer builds")]
    x = 26
    s = 17
    for colour, n, _ in kinds:
        for i in range(n):
            b.append(box(x, 44, s - 3, 34, colour, opacity=0.55))
            x += s
        x += 8
    y = 104
    total = 0
    for colour, n, text in kinds:
        b.append(box(26, y - 10, 12, 12, colour, opacity=0.55))
        b.append(label(62, y, str(n), cls="xs mono", anchor="end"))
        b.append(label(72, y, text, cls="xs", anchor="start"))
        total += n
        y += 21
    assert total == 53
    t, _ = para(430, 104, "About 1,900 checks, in 49 seconds, and not one of the 34 that are not green is a bug in the engine. That is the "
                          "problem. A row of lights that is always partly red is a row nobody looks at.", 74)
    b += t
    return svg(uid, 980, y + 4, "What became of the course's own harnesses",
               "Fifty-three small bars. Nineteen are green: they still pass. Twenty-one are amber: fourteen compare a hash of "
               "a picture made on another machine, four claim that one thing is faster than another, three depend on the last "
               "bits of arithmetic or on chaos. Thirteen are red: they no longer compile.", b)


def fig2():
    """Where right answers come from (§4)."""
    uid, b = "m2", [cmarker("m2", "blue", BLUE), cmarker("m2", "grey", GREY)]
    cols = [("a law", "turn it, turn it back", "x", "inverse(f(x)) = x"), ("a slower twin", "every pair, one by one", "scene", "grid = brute force"),
            ("by hand", "worked out on paper", "a case", "half white is 188"), ("a memory", "somebody looked, once", "a frame", "still the same picture")]
    for k, (name, how, inp, rel) in enumerate(cols):
        x = 26 + k * 238
        b.append(label(x, 26, name, cls="sm", anchor="start"))
        b.append(label(x, 43, how, cls="xs muted", anchor="start"))
        b.append(hollow(x, 62, 66, 26, GREY))
        b.append(label(x + 33, 79, inp, cls="xs mono"))
        b.append(hollow(x + 104, 62, 92, 26, BLUE))
        b.append(label(x + 150, 79, "our code", cls="xs"))
        b.append(carrow(x + 68, 75, x + 101, 75, uid, "blue", BLUE, 1.4))
        b.append(hollow(x + 104, 122, 92, 26, GREEN, dash=None if k < 2 else "4 3"))
        b.append(label(x + 150, 139, ("the inverse", "the twin", "a number", "a picture")[k], cls="xs"))
        if k == 0:
            b.append(carrow(x + 150, 90, x + 150, 119, uid, "grey", GREY, 1.4))
            b.append(cline(x + 104, 135, x + 33, 135, GREY, 1.4))
            b.append(carrow(x + 33, 135, x + 33, 91, uid, "grey", GREY, 1.4))
        elif k == 1:
            b.append(cline(x + 33, 89, x + 33, 135, GREY, 1.4))
            b.append(carrow(x + 33, 135, x + 101, 135, uid, "grey", GREY, 1.4))
        b.append(label(x, 176, rel, cls="xs mono", anchor="start"))
        t, _ = para(x, 196, ("finds a mistake, unless both halves share it", "finds a mistake, unless the twin has it too",
                             "true, and only of that case", "notices a change, and not whether it is wrong")[k], 32)
        b += t
    return svg(uid, 980, 234, "Four places a right answer can come from",
               "Four panels. A law: put the output through the inverse and compare with the input. A slower twin: give the same "
               "input to a simpler program and compare. By hand: a number worked out on paper. A memory: a picture somebody "
               "once approved.", b)


# §5: (file, description, first verdict: caught / untouched / ran)
FIRST = "ccccccrcrcrcrcrc"  # not used; the counts below are
ROWS = [("mathematics", 7, "ccccccr"), ("rasterizer", 9, "crcrcrcrc"), ("core and ECS", 6, "ccccrc"), ("physics", 10, "rcccrcccru"),
        ("loaders", 4, "cccc"), ("audio", 3, "crr"), ("the rest", 11, "uuuuuuuuurr")]


def fig3():
    """Fifty planted bugs, before and after (§5)."""
    uid, b = "m3", []
    groups = [("mathematics", 6, 1, 0), ("the rasterizer", 5, 5, 0), ("core and ECS", 5, 1, 0), ("physics", 6, 3, 1), ("loaders", 4, 0, 0),
              ("audio", 1, 2, 0), ("frustum, tone, order,\u2009…", 0, 1, 9)]
    assert sum(g[1] for g in groups) == 27 and sum(g[2] for g in groups) == 13 and sum(g[3] for g in groups) == 10
    for side, (title, sub) in enumerate((("The first 45 tests", "27 of 50 caught"), ("The same tests, and thirty-one more", "49 of 50 caught"))):
        x0 = 26 + side * 480
        b.append(label(x0, 26, title, cls="sm", anchor="start"))
        b.append(label(x0 + 440, 26, sub, cls="xs mono", anchor="end"))
        y = 44
        for name, c, r, u in groups:
            b.append(label(x0, y + 14, name, cls="xs", anchor="start"))
            marks = "c" * c + "r" * r + "u" * u if side == 0 else "c" * (c + r + u)
            if side == 1 and name == "physics":
                marks = "c" * (c + r + u - 1) + "e"
            for i, m in enumerate(marks):
                x = x0 + 150 + i * 28
                if m == "c":
                    b.append(box(x, y, 22, 18, GREEN, opacity=0.55))
                elif m == "r":
                    b.append(box(x, y, 22, 18, AMBER, opacity=0.65))
                elif m == "u":
                    b.append(box(x, y, 22, 18, RED, opacity=0.55))
                else:
                    b.append(hollow(x, y, 22, 18, GREY, dash="3 3"))
            y += 25
    lx = 26
    for colour, text in ((GREEN, "a test failed"), (AMBER, "the tests ran that code and noticed nothing"), (RED, "no test runs that code")):
        b.append(box(lx, y + 14, 12, 12, colour, opacity=0.55))
        b.append(label(lx + 18, y + 24, text, cls="xs", anchor="start"))
        lx += 118 if colour == GREEN else 282
    b.append(hollow(lx + 6, y + 14, 12, 12, GREY, dash="3 3"))
    b.append(label(lx + 24, y + 24, "makes no difference to any answer", cls="xs", anchor="start"))
    return svg(uid, 980, y + 40, "Fifty planted bugs, before and after",
               "Two charts of fifty squares grouped by subsystem. On the left, with the first suite, twenty-seven are green, "
               "thirteen amber, for bugs in code the tests ran without noticing, and ten red, for code no test ran. On the "
               "right, with thirty-one more tests, forty-nine are green and one is a change that makes no difference.", b)


def fig4():
    """What a golden remembers (§6)."""
    uid, b = "m4", []
    b.append(label(26, 24, "the picture, 480 × 270", cls="sm", anchor="start"))
    b.append(picture(26, 34, 400, 225, "shot.jpg"))
    b.append(label(446, 24, "what the golden keeps, 64 × 36", cls="sm", anchor="start"))
    b.append(picture(446, 34, 400, 225, "golden.png"))
    rows = [("what was done to it", "bytes changed", "a hash says", "furthest average", "this says"),
            ("nothing", "0", "same", "0.500", "same"),
            ("one byte in a hundred, up or down a step", "3,834", "CHANGED", "0.536", "same"),
            ("all of it one step brighter", "370,624", "CHANGED", "1.490", "CHANGED"),
            ("one pixel loses its red", "1", "CHANGED", "3.984", "CHANGED"),
            ("moved one pixel to the right", "33,866", "CHANGED", "24.946", "CHANGED")]
    xs = [26, 420, 540, 686, 806]
    for i, r in enumerate(rows):
        y = 292 + i * 23
        if i:
            b.append(cline(26, y - 16, 846, y - 16, GREY, 0.5))
        for k, (v, x) in enumerate(zip(r, xs)):
            cls = "xs mono muted" if i == 0 else "xs" if k == 0 else "xs mono"
            if i and k in (2, 4):
                wrong = k == 2 and i == 2
                cls = "xs mono t-bad" if wrong else "xs mono"
            b.append(label(x, y, v, cls=cls, anchor="start" if k == 0 else "end"))
    return svg(uid, 872, 292 + 6 * 23 - 4, "A golden picture is a choice about what to remember",
               "Left, a render of the lantern. Right, the same picture as 64 by 36 coloured blocks. Below, five changes to the "
               "picture. A hash calls all but the first a change; comparing block averages forgives scattered rounding and "
               "still notices one wrong pixel.", b)


for i, f in enumerate((fig1, fig2, fig3, fig4), 1):
    write(f"l92_fig{i}.svg", f())
