#!/usr/bin/env python3
"""scratch/figs_91.py — Lesson 9.1's diagrams.

Same rules as 5.1-8.14's: computed coordinates, no fill on <text>, filenames in page
order, legends outside the plot, literal Unicode. Every number is transcribed from
scratch/verify_91.log.

THE COLOUR RULE, as this lesson reads it:
  GREEN = caught, or the way it should go      RED = missed, or the way it should not
  BLUE  = the engine's own code      AMBER = the exception      GREY = everything else
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from figs_510 import svg, box, hollow, label, AMBER, BLUE, GREEN, RED, GREY   # noqa: E402
from figs_610 import cline                                                    # noqa: E402
from figs_71 import cmarker, carrow                                           # noqa: E402
from figs_813 import para                                                     # noqa: E402

OUT = "scratch"

# §B, row by row: -Wall -Wextra, strict, checked library, sanitizers, a test
NETS = [("a frame counter in a float", "1.3", "01001"), ("an inner variable hides the answer", "2.2", "01001"),
        ("“not found” is −1, used as an index", "5.4", "01111"), ("one past the end", "2.12", "00110"),
        ("past the end, inside the capacity", "5.6", "00100"), ("a span kept across a push_back", "5.8", "00011"),
        ("an enumerator the switch forgot", "3.7", "11001"), ("one over zero, in a slab test", "8.14", "00010"),
        ("delete through the wrong base", "5.2", "11001"), ("65,536 stored in sixteen bits", "6.19", "00001")]
# §D: calls deep, works throwing, works code, fails throwing, fails code (ns)
COST = [(1, 1.1, 1.8, 932, 1.3), (4, 6.7, 6.7, 1375, 6.9), (16, 19.0, 28.2, 3015, 19.5)]


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def fig1():
    """The nets (§2)."""
    uid, b = "k1", []
    x0, y0, w, h = 320, 86, 112, 25
    heads = [("-Wall", "-Wextra"), ("the strict", "flags"), ("a checked", "library"), ("ASan and", "UBSan"), ("a test", "of the answer")]
    b.append(label(26, 26, "Ten bugs, and the lesson each one belongs to", cls="sm", anchor="start"))
    b.append(label(x0 + w, 26, "before the program runs", cls="xs muted"))
    b.append(label(x0 + 3.5 * w, 26, "while it runs", cls="xs muted"))
    b.append(cline(x0 + 6, 34, x0 + 2 * w - 6, 34, GREY, 0.8))
    b.append(cline(x0 + 2 * w + 6, 34, x0 + 5 * w - 6, 34, GREY, 0.8))
    for k, (p, q) in enumerate(heads):
        b.append(label(x0 + (k + 0.5) * w, 54, p, cls="xs mono" if k == 0 else "xs"))
        b.append(label(x0 + (k + 0.5) * w, 69, q, cls="xs mono" if k == 0 else "xs"))
    for i, (what, lesson, hit) in enumerate(NETS):
        y = y0 + i * h
        b.append(label(26, y + 16, what, cls="xs", anchor="start"))
        b.append(label(x0 - 14, y + 16, lesson, cls="xs mono muted", anchor="end"))
        for k, c in enumerate(hit):
            if c == "1":
                b.append(box(x0 + k * w + 6, y + 3, w - 12, h - 6, GREEN, opacity=0.55))
            else:
                b.append(hollow(x0 + k * w + 6, y + 3, w - 12, h - 6, GREY, dash="3 4", width=0.7))
    y = y0 + len(NETS) * h
    b.append(cline(26, y + 6, x0 + 5 * w, y + 6, GREY, 0.8))
    b.append(label(26, y + 24, "caught, of ten", cls="xs", anchor="start"))
    for k in range(5):
        b.append(label(x0 + (k + 0.5) * w, y + 24, str(sum(int(r[2][k]) for r in NETS)), cls="xs mono"))
    return svg(uid, 900, y + 40, "Which net catches which bug",
               "A grid of ten bugs against five ways of catching them. The default warnings catch two, the strict flags "
               "five, the checked standard library three, the sanitizers four and a test seven. No column is full, and "
               "one bug, an index wrapped at sixteen bits, is caught only by a test.", b)


def fig2():
    """A throw through the engine (§3)."""
    uid, b = "k2", [cmarker("k2", "amber", AMBER), cmarker("k2", "grey", GREY)]
    cols = [("the engine has exceptions", "main has a catch", "stops", "the guard is released, then main catches it"),
            ("-fno-exceptions", "main has a catch", "leaks", "main catches it; the guard never ran"),
            ("-fno-exceptions, everywhere", "no catch in the program", "ends", "the program ends here, with the stack standing")]
    for k, (head, sub, kind, end) in enumerate(cols):
        x = 26 + k * 322
        b.append(label(x, 26, head, cls="sm" + (" mono" if k else ""), anchor="start"))
        b.append(label(x, 43, sub, cls="xs muted", anchor="start"))
        frames = [("game_callback()", "throw", GREY), ("engine_frame()", "guard g;", BLUE), ("SDL, in C", "", GREY), ("main()", "try … catch" if k < 2 else "", GREY)]
        for i, (name, note, c) in enumerate(frames):
            y = 60 + i * 52
            b.append(hollow(x, y, 210, 40, c, width=1.3))
            b.append(label(x + 10, y + 17, name, cls="xs mono", anchor="start"))
            b.append(label(x + 10, y + 32, note, cls="xs mono muted", anchor="start"))
        top = 60 + 20
        if kind != "ends":
            b.append(carrow(x + 236, top, x + 236, 60 + 3 * 52 + 20, uid, "amber", AMBER, 2.2))
            b.append(cline(x + 212, top, x + 236, top, AMBER, 2.2))
            b.append(cline(x + 236, 60 + 3 * 52 + 20, x + 212, 60 + 3 * 52 + 20, AMBER, 2.2))
            ok = kind == "stops"
            b.append(box(x + 150, 60 + 52 + 9, 52, 22, GREEN, opacity=0.5) if ok
                     else hollow(x + 150, 60 + 52 + 9, 52, 22, RED, dash="3 3"))
            b.append(label(x + 176, 60 + 52 + 24, "~guard", cls="xs mono" if ok else "xs mono t-bad"))
        else:
            b.append(cline(x + 212, top, x + 232, top, AMBER, 2.2))
            b.append(cline(x + 232, top - 9, x + 232, top + 9, RED, 3.0))
            b.append(label(x + 240, top + 4, "abort", cls="xs mono t-bad", anchor="start"))
        t, _ = para(x, 290, end, 44)
        b += t
    return svg(uid, 990, 316, "Where an exception goes when the code in the middle was compiled without them",
               "Three call stacks. In the first the exception leaves the game's callback, the engine's guard is destroyed, and "
               "main catches it. In the second it passes the engine without destroying the guard and main still catches "
               "it. In the third nothing in the program can catch, and it stops at the throw.", b)


def fig3():
    """The cost (§4)."""
    uid, b = "k3", []
    b.append(label(26, 26, "A failure, in nanoseconds: thrown, or returned", cls="sm", anchor="start"))
    x0, w = 150, 300
    lo, hi = 0.0, math.log10(4000)

    def X(v):
        return x0 + (math.log10(max(v, 1.0)) - lo) / (hi - lo) * w
    y = 52
    for d, a, c, ta, tc in COST:
        b.append(label(26, y + 14, f"{d} call{'s' if d > 1 else ''} deep", cls="xs", anchor="start"))
        for i, (name, v1, colour) in enumerate((("works, throwing", a, GREEN), ("works, code", c, GREY), ("fails, throwing", ta, RED), ("fails, code", tc, GREY))):
            yy = y + i * 17
            b.append(box(x0, yy, max(2.0, X(v1) - x0), 12, colour, opacity=0.55))
            b.append(label(max(X(v1), x0 + 2) + 8, yy + 10, f"{v1:,.0f}" if v1 >= 100 else f"{v1:.1f}", cls="xs mono", anchor="start"))
            b.append(label(x0 - 6, yy + 10, name if d == 1 and False else "", cls="xs muted", anchor="end"))
        y += 84
    lx = 26
    for name, colour in (("works, throwing", GREEN), ("fails, throwing", RED), ("the same with a returned code", GREY)):
        b.append(box(lx, y + 4, 12, 12, colour, opacity=0.55))
        b.append(label(lx + 18, y + 14, name, cls="xs", anchor="start"))
        lx += 130 if colour != RED else 124

    x = 540
    b.append(label(x, 26, "The engine, built four ways", cls="sm", anchor="start"))
    rows = [("", "bytes", "raster", "tree"), ("exceptions and RTTI", "1,002,825", "10.98", "4.67"), ("no exceptions", "−3.0 %", "−1.2 %", "−0.7 %"),
            ("and no RTTI", "−3.0 %", "+1.5 %", "−0.6 %"), ("and a checked library", "+7.3 %", "+2.7 %", "+3.3 %")]
    for i, r in enumerate(rows):
        yy = 56 + i * 25
        if i:
            b.append(cline(x, yy - 17, x + 392, yy - 17, GREY, 0.5))
        b.append(label(x, yy, r[0], cls="xs", anchor="start"))
        for v, dx in zip(r[1:], (236, 316, 392)):
            b.append(label(x + dx, yy, v, cls="xs mono" + (" muted" if i == 0 else ""), anchor="end"))
    t, _ = para(x, 200, "The first row is in bytes and milliseconds, and the others are against it. Two identical programs differ by "
                        "a per cent or so on this machine, so the speeds in rows two and three say: nothing.", 64)
    b += t
    return svg(uid, 960, y + 30, "What exceptions cost, and what switching them off is worth",
               "Left, bars on a log scale: when nothing fails, throwing code is as fast as returning a code; when "
               "something does, a throw costs about a thousand to three thousand nanoseconds against one to twenty. "
               "Right, a table: without exceptions the engine is three per cent smaller and no faster.", b)


def fig4():
    """The warning nobody counted (§5.2)."""
    uid, b = "k4", [cmarker("k4", "grey", GREY), cmarker("k4", "red", RED)]
    b.append(hollow(26, 44, 276, 66, BLUE))
    b.append(label(26, 30, "ours", cls="sm", anchor="start"))
    b.append(label(38, 66, "engine/src/core/actions.cpp, four lines", cls="xs mono", anchor="start"))
    b.append(label(38, 88, "std::fill(held_.begin(), held_.end(), 0u)", cls="xs mono muted", anchor="start"))
    b.append(hollow(356, 44, 276, 66, GREY))
    b.append(label(356, 30, "the standard library's", cls="sm", anchor="start"))
    b.append(label(368, 66, "MSVC\\include\\xutility(5310)", cls="xs mono", anchor="start"))
    b.append(label(368, 88, "*first = value;   // unsigned → uint8", cls="xs mono muted", anchor="start"))
    b.append(carrow(304, 77, 352, 77, uid, "grey", GREY, 1.4))
    b.append(label(328, 68, "calls", cls="xs muted"))
    b.append(hollow(686, 44, 276, 66, RED))
    b.append(label(686, 30, "the counter", cls="sm", anchor="start"))
    b.append(label(698, 66, "grep '(engine|demos)/…warning'", cls="xs mono", anchor="start"))
    b.append(label(698, 88, "windows-msvc: 0 warning(s)", cls="xs mono t-bad", anchor="start"))
    b.append(carrow(634, 77, 682, 77, uid, "red", RED, 1.6))
    b.append(label(658, 68, "C4244", cls="xs mono"))
    b.append(label(356, 132, "the compiler reports the line it was compiling, which is here", cls="xs muted", anchor="start"))
    return svg(uid, 988, 146, "A warning about our code, reported against somebody else's",
               "Three boxes. Our file calls std::fill with an unsigned value on a byte array. The assignment that loses the "
               "digits is inside the library's header, so the compiler names that header, and a counter that looked only at "
               "our paths reported none.", b)


for i, f in enumerate((fig1, fig2, fig3, fig4), 1):
    write(f"l91_fig{i}.svg", f())
