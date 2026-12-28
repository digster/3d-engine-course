#!/usr/bin/env python3
"""scratch/figs_814.py — Lesson 8.14's diagrams.

Same rules as 5.1-8.13's: computed coordinates, no fill on <text>, filenames in page
order, legends and notes outside the plot, one <text> per table column, literal
Unicode. Every number is transcribed from scratch/verify_814.log, and the harness
section each block came from is named above it.

THE COLOUR RULE, inherited from 8.4 through 8.13, with this lesson's reading:
  GREEN  = the question asked right — the walk that stops when it may, the wedge
  RED    = the failure — a leak, an early exit, a seam that is not there
  AMBER  = the mover, and what it is carrying
  BLUE   = surfaces, normals, and the ray
  PURPLE = the closed form a measurement is checked against
  GREY   = geometry, axes, and discarded work
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from figs_510 import svg, box, hollow, label, rule, AMBER, BLUE, GREEN, RED, PURPLE, GREY   # noqa: E402
from figs_610 import cline                                                                 # noqa: E402
from figs_71 import cmarker, carrow, poly, frame                                           # noqa: E402
from figs_81 import legend                                                                 # noqa: E402
from figs_813 import para, tbl, logx, logy, dot, ring, halo, polygon, capsule2d            # noqa: E402

OUT = "scratch"
BAD, OK = "xs mono t-bad", "xs mono t-ok"

# ---- §B — triangles
LEAKS = [("the middle of a face", 0, 0, 0), ("a point on an edge", 2544, 0, 0), ("a corner", 2580, 0, 0)]
SHOTS = 30000

# ---- §C — the walk: cell, cells, entries, ns
WALK = [(0.5, 52.7, 5.8, 1589), (1.0, 26.7, 6.9, 1026), (1.93, 14.2, 11.4, 865), (2.0, 14.0, 11.5, 889),
        (4.0, 7.7, 27.7, 999), (8.0, 4.2, 73.7, 1602)]
WALK_ALL = 30888
EARLY = (14, 3000, 2.65)

# ---- §D — the corridor and the stale grid
CORRIDOR = [(10, 4.33, 3.74, 0.8), (100, 14.58, 3.61, 3.7), (1000, 125.91, 3.59, 39.3), (10000, 1355.44, 3.58, 539.8)]
STALE = [(1, 0.017, 0, 6960), (10, 0.167, 1091, 6959), (60, 1.000, 6885, 6960)]
PIECES = [("5 cm", 10.9, 10.9), ("1 m", 19.3, 19.3), ("10 m", 110.6, 307.4), ("40 m", 135.0, 7783.8)]

# ---- §E — the tree: area, median, grid — ns/ray, build ms
TREE = [("even hills", 12482, (259, 332, 421), (8.69, 4.61, 0.50)),
        ("the courtyard", 12434, (417, 594, 596), (10.44, 5.29, 0.49)),
        ("one teapot", 20482, (68, 134, 47), (21.08, 9.42, 0.56)),
        ("twelve teapots", 61442, (116, 426, 3775), (67.05, 29.94, 2.96))]

# ---- §G — the seam
SEAM = [("narrow phase believed", "21 of 40", "0.025", "1.456", "9,911"),
        ("clamped, vertices split", "21 of 40", "0.025", "1.456", "9,911"),
        ("clamped, split then welded", "0 of 40", "2.022", "2.022", "0"),
        ("clamped", "0 of 40", "2.022", "2.022", "0")]
ROLL = [("narrow phase believed", "0.000", "1.414", "6,989"), ("edge on or off at 5°", "0.000", "1.283", "3,324"),
        ("the wedge", "1.667", "2.064", "0")]

# ---- §H — the sheet
ODDS = [(10, 0.0), (15, 0.0), (20, 25.0), (30, 50.0), (60, 75.0), (120, 87.5)]


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def fig1():
    """Three questions (§2)."""
    uid, W = "i1", 980
    b = [cmarker(uid, "blue", BLUE), cmarker(uid, "amber", AMBER), cmarker(uid, "grey", GREY)]
    cols = [(26, "raycast", "what is the first thing along this line?"),
            (346, "shapecast", "how far can this shape go before it stops?"),
            (666, "overlap", "what is touching this shape now?")]
    asks = [["a guard: can I see you?", "a cursor: what is under me?", "a bullet: where do I land?"],
            ["a character: may I step there?", "a camera: how far back can I go?", "a thick bullet: whom do I brush?"],
            ["a blast: who was in range?", "a trigger: is anybody here?", "a builder: is this spot free?"]]
    for k, (x, name, q) in enumerate(cols):
        b.append(label(x, 28, name, cls="sm mono", anchor="start"))
        b.append(label(x, 46, q, cls="xs", anchor="start"))
        b.append(hollow(x, 60, 288, 150, GREY))
        b.append(cline(x + 8, 196, x + 280, 196, BLUE, 2.0))                       # ground
        b.append(polygon([(x + 200, 196), (x + 200, 120), (x + 236, 120), (x + 236, 196)], BLUE, 0.16))
        b.append(box(x + 120, 166, 30, 30, GREY, opacity=0.18))
        if k == 0:
            b.append(dot(x + 30, 110, AMBER, 4))
            b.append(carrow(x + 34, 110.8, x + 198, 146, uid, "blue", BLUE, 1.8))
            b.append(cline(x + 200, 146.6, x + 272, 162, GREY, 1.2, "4 4"))
            b.append(carrow(x + 200, 146.6, x + 172, 146.6, uid, "grey", GREY, 1.4))
        elif k == 1:
            b.append(ring(x + 34, 110, AMBER, 14, 1.8))
            b.append(carrow(x + 34, 110, x + 183, 138, uid, "blue", BLUE, 1.6))
            b.append(ring(x + 184, 138.4, AMBER, 14, 1.8, "4 3"))
            b.append(cline(x + 37, 96, x + 187, 124.6, GREY, 0.9, "3 3"))
            b.append(cline(x + 31, 124, x + 181, 152.2, GREY, 0.9, "3 3"))
        else:
            b.append(ring(x + 168, 150, AMBER, 46, 1.8))
            b.append(dot(x + 168, 150, AMBER, 3))
            b.append(hollow(x + 118, 164, 34, 34, GREEN, width=2.0))
            b.append(hollow(x + 198, 118, 40, 80, GREEN, width=2.0))
        for i, t in enumerate(asks[k]):
            b.append(label(x, 232 + i * 16, t, cls="xs muted", anchor="start"))
    y = 296
    steps = [("which bodies could matter?", "8.8's grid, and this lesson's tree"),
             ("which of them do, and where?", "a formula, 8.13's cast, 8.5's GJK"), ("keep the nearest", "and stop looking past it")]
    for i, (t, s) in enumerate(steps):
        x = 26 + i * 320
        b.append(hollow(x, y, 288, 48, GREEN))
        b.append(label(x + 12, y + 20, f"{i + 1}  {t}", cls="xs", anchor="start"))
        b.append(label(x + 12, y + 37, s, cls="xs muted", anchor="start"))
        if i:
            b.append(carrow(x - 30, y + 24, x - 3, y + 24, uid, "grey", GREY, 1.4))
    return svg(uid, W, y + 62, "Three questions gameplay asks, and the three steps that answer all of them",
               "Three panels, each a floor with a crate and a wall: a ray from a point to the wall with the "
               "surface normal; a ball swept to the wall; a circle around the crate and the wall's edge. "
               "Below, three boxes: which bodies could matter, which of them do, keep the nearest.", b)


def fig2():
    """The slab test (§3)."""
    uid, W = "i2", 980
    b = [cmarker(uid, "blue", BLUE), cmarker(uid, "red", RED)]
    s, ox, oy = 48.0, 60, 262

    def P(x, y):
        return ox + x * s, oy - y * s
    b.append(label(26, 28, "Between two pairs of planes at once", cls="sm", anchor="start"))
    b.append(polygon([P(2, 1), P(5, 1), P(5, 3), P(2, 3)], BLUE, 0.12))
    for x in (2, 5):
        b.append(cline(*P(x, -0.25), *P(x, 4.3), GREY, 1.0, "5 4"))
        b.append(label(P(x, 4.4)[0], P(x, 4.4)[1] - 2, f"x = {x}", cls="xs mono"))
    for y in (1, 3):
        b.append(cline(*P(-0.2, y), *P(8.2, y), GREY, 1.0, "5 4"))
        b.append(label(P(8.3, y)[0], P(8.3, y)[1] + 4, f"y = {y}", cls="xs mono", anchor="start"))
    b.append(carrow(*P(0, 0), *P(8, 3.2), uid, "blue", BLUE, 2.0))
    b.append(carrow(*P(0, 0), *P(8, 1.2), uid, "red", RED, 1.6))
    for t in (0.25, 0.3125, 0.625, 0.9375):
        b.append(dot(*P(8 * t, 3.2 * t), BLUE, 3.2))
    b.append(ring(*P(2.5, 1.0), GREEN, 7, 2.0))
    b.append(label(P(2.6, 1.3)[0] + 4, P(2.6, 1.3)[1] - 6, "in", cls="xs"))
    b.append(label(P(5.1, 2.2)[0], P(5.1, 2.2)[1], "out", cls="xs", anchor="start"))
    b.append(label(P(7.3, 3.35)[0], P(7.3, 3.35)[1], "d = (8, 3.2)", cls="xs mono"))
    b.append(label(P(7.9, 0.62)[0], P(7.9, 0.62)[1], "d = (8, 1.2)", cls="xs mono", anchor="end"))
    # the t axis
    x0, w = 560, 330
    b.append(label(x0 - 40, 28, "The same thing on the t axis", cls="sm", anchor="start"))

    def T(t):
        return x0 + t * w
    rows = [(70, "d = (8, 3.2)", (0.25, 0.625), (0.3125, 0.9375), True), (180, "d = (8, 1.2)", (0.25, 0.625), (0.8333, 1.0), False)]
    for y, name, tx, ty, hit in rows:
        b.append(label(x0 - 40, y - 12, name, cls="xs mono", anchor="start"))
        for k, (a, iv) in enumerate((("x", tx), ("y", ty))):
            yy = y + k * 24
            b.append(label(x0 - 12, yy + 12, a, cls="xs mono", anchor="end"))
            b.append(box(T(iv[0]), yy, (iv[1] - iv[0]) * w, 14, BLUE, opacity=0.35, rx=1))
            b.append(label(T(iv[0]) - 4, yy + 11, f"{iv[0]:.4g}", cls="xs mono", anchor="end"))
            if iv[1] < 1.0:
                b.append(label(T(iv[1]) + 4, yy + 11, f"{iv[1]:.4g}", cls="xs mono", anchor="start"))
        lo, hi = max(tx[0], ty[0]), min(tx[1], ty[1])
        b.append(rule(T(0), y + 56, T(1), y + 56))
        if hit:
            b.append(box(T(lo), y + 50, (hi - lo) * w, 12, GREEN, opacity=0.55, rx=1))
            b.append(label(T(0), y + 78, f"latest entry {lo:.4g} < earliest exit {hi:.4g}: a hit, through y = 1", cls=OK, anchor="start"))
        else:
            b.append(label(T(0), y + 78, f"latest entry {lo:.4g} > earliest exit {hi:.4g}: a miss", cls=BAD, anchor="start"))
    return svg(uid, W, 292, "The slab test in two dimensions, in space and on the t axis",
               "Left: a box between x = 2 and 5 and y = 1 and 3, with two rays from the origin; one enters "
               "through the bottom face, the other passes under the box. Right: for each ray, the interval of t "
               "it spends between each pair of planes; for the first the intervals share 0.3125 to 0.625, for "
               "the second they share nothing.", b)


def fig3():
    """A ray is a picture of one pixel (§4)."""
    uid, W = "i3", 980
    b = [cmarker(uid, "blue", BLUE)]
    b.append(label(26, 28, "Seen along the ray, the ray is a point", cls="sm", anchor="start"))
    s, ox, oy = 44.0, 110, 120

    def P(x, y):
        return ox + x * s, oy - y * s
    A, B, C = (-1, 1), (3, 1), (-1, -3)
    b.append(polygon([P(*A), P(*B), P(*C)], BLUE, 0.10, 1.6))
    for (p, q, col) in ((B, C, GREEN), (C, A, AMBER), (A, B, PURPLE)):
        b.append(polygon([P(0, 0), P(*p), P(*q)], col, 0.16, 0.7))
    b.append(dot(*P(0, 0), RED, 4.5))
    b.append(label(P(0, 0)[0] + 8, P(0, 0)[1] + 14, "the ray", cls="xs", anchor="start"))
    for (p, n, dx, dy, an) in ((A, "a (−1, 1)", -4, -8, "middle"), (B, "b (3, 1)", 0, -8, "middle"), (C, "c (−1, −3)", 0, 18, "middle")):
        b.append(label(P(*p)[0] + dx, P(*p)[1] + dy, n, cls="xs mono", anchor=an))
    ty = 292
    for i, (t, cls) in enumerate((("opposite a:  8   →  8/16 = 0.50", "xs mono"), ("opposite b:  4   →  4/16 = 0.25", "xs mono"),
                                  ("opposite c:  4   →  4/16 = 0.25", "xs mono"), ("three plus signs: inside", OK))):
        b.append(label(26, ty + i * 16, t, cls=cls, anchor="start"))
    # middle: two neighbours
    mx = 352
    b.append(label(mx, 28, "Two neighbours, one edge", cls="sm", anchor="start"))
    p, q, l, r = (mx + 130, 60), (mx + 120, 230), (mx + 10, 160), (mx + 250, 130)
    b.append(polygon([p, q, l], BLUE, 0.10, 1.4))
    b.append(polygon([p, r, q], AMBER, 0.10, 1.4))
    b.append(cline(*p, *q, RED, 2.2))
    b.append(dot(mx + 125.3, 140, RED, 4))
    b.append(label(p[0], p[1] - 8, "p", cls="xs mono"))
    b.append(label(q[0], q[1] + 16, "q", cls="xs mono"))
    b.append(label(mx + 70, 150, "E(p, q)", cls="xs mono"))
    b.append(label(mx + 186, 138, "E(q, p)", cls="xs mono"))
    txt, _ = para(mx, 264, "E(q, p) is −E(p, q) to the last bit: the same two products, subtracted the other way "
                  "round. Whatever side of the edge the ray is on, exactly one of the two triangles says "
                  "\"mine\" — or, on the edge itself, both do.", cols=46)
    b.extend(txt)
    # right: leaks
    rx = 672
    b.append(label(rx, 28, "Shot at a closed ball from inside", cls="sm", anchor="start"))
    rows = [[n, (f"{a:,}", BAD if a else OK), (f"{c}", OK), (f"{o}", OK)] for n, a, c, o in LEAKS]
    t, th = tbl(rx, 66, ["aimed at", "M–T", "M–T + ε", "ours"], rows, [130, 50, 56, 44], title=f"rays that got out, of {SHOTS:,} each")
    b.extend(t)
    txt, _ = para(rx, 66 + th + 22, "Möller–Trumbore measures each triangle in its own frame, so its two neighbours round "
                  "the shared edge differently, and one ray in twelve finds the gap. An epsilon closes it by "
                  "making every triangle overlap the next. The shared shear has no gap to close.", cols=46)
    b.extend(txt)
    return svg(uid, W, 358, "A ray against a triangle is a one-pixel rasterizer",
               "Left: a triangle in the ray's sheared coordinates with the ray at the origin and the three "
               "sub-triangles whose areas are 8, 4 and 4. Middle: two triangles sharing the edge pq and a ray on "
               "it. Right: a table of rays that escaped a closed ball under Möller–Trumbore, with an epsilon, and "
               "under the shared-shear test.", b)


def fig4():
    """Walking the grid (§5)."""
    uid, W = "i4", 980
    b = [cmarker(uid, "blue", BLUE)]
    b.append(label(26, 28, "Cells in the order the ray meets them", cls="sm", anchor="start"))
    c, ox, oy, nx, ny = 52, 30, 306, 10, 5

    def P(x, y):
        return ox + x * c, oy - y * c
    # the beam's box covers many cells; the beam only touches the ray late
    b.append(box(P(1, 5)[0], P(1, 5)[1], 8 * c, 4 * c, RED, opacity=0.06, rx=0, width=0.6, dash="4 4"))
    o, d = (0.4, 0.55), (9.2, 3.3)
    cells, x, y = [], int(o[0]), int(o[1])
    while x < nx and y < ny:
        cells.append((x, y))
        tx = (x + 1 - o[0]) / d[0]
        ty = (y + 1 - o[1]) / d[1]
        if min(tx, ty) >= 1.0:
            break
        if tx < ty:
            x += 1
        else:
            y += 1
    for i, (cx, cy) in enumerate(cells):
        b.append(box(P(cx, cy + 1)[0] + 1, P(cx, cy + 1)[1] + 1, c - 2, c - 2, GREEN, opacity=0.13, rx=0, width=0.5))
        b.append(label(P(cx, cy)[0] + 9, P(cx, cy)[1] - 6, str(i + 1), cls="xs mono"))
    for i in range(nx + 1):
        b.append(rule(*P(i, 0), *P(i, ny), width=0.8))
    for i in range(ny + 1):
        b.append(rule(*P(0, i), *P(nx, i), width=0.8))
    b.append(polygon([P(1.05, 4.7), P(1.2, 4.95), P(8.95, 1.3), P(8.8, 1.05)], RED, 0.35, 1.3))
    b.append(label(P(1.12, 3.72)[0], P(1.12, 3.72)[1], "a beam", cls="xs", anchor="start"))
    b.append(ring(*P(4.55, 2.1), AMBER, 0.30 * c, 1.8))
    b.append(carrow(*P(*o), *P(o[0] + d[0], o[1] + d[1]), uid, "blue", BLUE, 2.2))
    b.append(label(P(4.55, 2.1)[0] - 2, P(4.55, 2.1)[1] + 30, "the ball", cls="xs"))
    txt, _ = para(30, oy + 24, "The beam's box is in cell 3, and a test over the whole ray finds the beam at once — far "
                  "away, in cell 9. The ball is in cell 6 and has not been looked at. The walk may stop when the best hit "
                  "so far is behind the wall it is about to cross, and not before.", cols=92)
    b.extend(txt)
    rx = 612
    b.append(label(rx, 28, "2,000 bodies in a 40 m cube", cls="sm", anchor="start"))
    rows = [[f"{s:g} m" + (" *" if s == 1.93 else ""), f"{n:.1f}", f"{e:.1f}", f"{ns:,}"] for s, n, e, ns in WALK]
    t, th = tbl(rx, 66, ["cell", "cells", "entries", "ns a ray"], rows, [90, 70, 80, 90], title="mean of 24,000 rays; none of them wrong")
    b.extend(t)
    txt, nh = para(rx, 66 + th + 20, f"* what auto_cell_size chose. Testing all 2,000 costs {WALK_ALL:,} ns, 36 times as much. "
                   "Small cells are many steps and large ones are crowded: 8.8 §6's curve, read off a query.", cols=54)
    b.extend(txt)
    y2 = 66 + th + 20 + nh + 14
    b.append(label(rx, y2, "Stopping at the first cell with a hit:", cls="xs", anchor="start"))
    b.append(label(rx, y2 + 16, f"{EARLY[0]} of {EARLY[1]:,} hits are not the nearest, by up to {EARLY[2]} m", cls=BAD, anchor="start"))
    b.append(label(rx, y2 + 32, "One in two hundred: rare enough to ship.", cls="xs muted", anchor="start"))
    return svg(uid, W, oy + 76, "A ray walking a uniform grid, and why it may not stop at the first hit",
               "Left: a ten by five grid with a ray crossing ten cells, numbered in order; a long beam whose box "
               "covers most of the grid crosses the ray late, and a ball sits on the ray earlier. Right: a table of "
               "cell size against cells walked, entries read and nanoseconds per ray.", b)


def fig5():
    """The controller's bill, and a stale grid (§6)."""
    uid, W = "i5", 980
    b = [cmarker(uid, "grey", GREY)]
    b.append(label(26, 28, "A character past N boxes, µs a move", cls="sm", anchor="start"))
    x0, y0, w, h = 70, 52, 330, 210
    b.append(frame(x0, y0, w, h))
    for e in (1, 10, 100, 1000):
        yy = logy(e, 1, 3000, y0, h)
        b.append(rule(x0, yy, x0 + w, yy, width=0.6))
        b.append(label(x0 - 6, yy + 4, f"{e:,}", cls="xs mono", anchor="end"))
    for n, *_ in CORRIDOR:
        xx = logx(n, 6, 16000, x0, w)
        b.append(label(xx, y0 + h + 16, f"{n:,}", cls="xs mono"))
    for k, col in ((1, RED), (2, GREEN)):
        pts = [(logx(r[0], 6, 16000, x0, w), logy(r[k], 1, 3000, y0, h)) for r in CORRIDOR]
        b.append(poly(pts, col, 1.8, close=False))
        for (xx, yy), r in zip(pts, CORRIDOR):
            b.append(dot(xx, yy, col))
            first = k == 1 and r[0] == 10      # no room to its left: the axis is there
            b.append(label(xx + (0 if k == 2 or first else -8), yy + (18 if k == 2 else -10 if first else -8), f"{r[k]:,.4g}",
                           cls="xs mono", anchor="middle" if k == 2 or first else "end"))
    b.append(label(x0 + w / 2, y0 + h + 34, "boxes in the scene", cls="xs muted"))
    b.extend(legend(26, y0 + h + 58, [(RED, "8.13: the box of every body, every sweep"), (GREEN, "8.14: the cells the sweep covers")]))
    # middle: photograph
    mx = 440
    b.append(label(mx, 28, "A grid is a photograph", cls="sm", anchor="start"))
    for i in range(5):
        b.append(rule(mx + 8 + i * 52, 60, mx + 8 + i * 52, 216, width=0.8))
    for i in range(4):
        b.append(rule(mx + 8, 60 + i * 52, mx + 216, 60 + i * 52, width=0.8))
    b.append(ring(mx + 40, 142, GREY, 12, 1.4, "4 3"))
    b.append(carrow(mx + 54, 142, mx + 122, 142, uid, "grey", GREY, 1.3))
    b.append(ring(mx + 138, 142, AMBER, 12, 2.0))
    b.append(cline(mx + 138, 66, mx + 138, 212, BLUE, 1.8))
    b.append(label(mx + 144, 78, "ray", cls="xs", anchor="start"))
    b.append(label(mx + 34, 176, "filed here", cls="xs muted"))
    b.append(label(mx + 158, 176, "is here", cls="xs", anchor="start"))
    txt, _ = para(mx, 240, "The ray looks in the cells it crosses. The ball is still filed two cells back, where it was before "
                  "the step, so it is never tested and nothing says so.", cols=42)
    b.extend(txt)
    # right: table
    rx = 706
    b.append(label(rx, 28, "Aimed at 400 flying balls", cls="sm", anchor="start"))
    rows = [[f"{v} m/s", f"{tr:.3f} m", (f"{m:,}", BAD if m else OK), f"{of:,}"] for v, tr, m, of in STALE]
    t, th = tbl(rx, 66, ["speed", "a step", "missed", "of"], rows, [64, 66, 62, 56], title="grid built before the bodies moved")
    b.extend(t)
    txt, _ = para(rx, 66 + th + 20, "Built after they moved: none. Widened by the distance of one step: none. Built at the END "
                  "of the step it costs nothing, because the next step's pairs come from the same positions.", cols=44)
    b.extend(txt)
    return svg(uid, W, y0 + h + 88, "The grid makes a character's move independent of the size of the scene, if the grid is current",
               "Left: a log-log plot of microseconds per move against the number of boxes: linear up to 1,355 without the "
               "grid, flat at 3.6 with it. Middle: a ball filed in one cell of a grid and now two cells on, with a ray "
               "through its real position. Right: a table of rays that missed at 1, 10 and 60 m/s.", b)


def fig6():
    """The surface-area rule, and three structures (§7)."""
    uid, W = "i6", 980
    b = []
    b.append(label(26, 28, "Where to cut eight triangles", cls="sm", anchor="start"))
    x0, s = 40, 34.0
    xs = [0.15, 0.25, 0.4, 0.55, 0.75, 0.9, 9.15, 9.7]

    def row(y, title, cut, l_box, r_box, col, cost, cls):
        b.append(label(26, y - 10, title, cls="xs", anchor="start"))
        b.append(hollow(x0, y, 10 * s, s, GREY))
        for (lo, hi) in (l_box, r_box):
            b.append(box(x0 + lo * s, y + 2, (hi - lo) * s, s - 4, col, opacity=0.16, rx=0, width=1.4))
        for i, x in enumerate(xs):
            cx, cy = x0 + x * s, y + s * (0.3 + 0.4 * ((i * 37) % 10) / 10)
            b.append(polygon([(cx - 4, cy + 4), (cx + 4, cy + 4), (cx, cy - 5)], BLUE, 0.6, 0.8))
        b.append(label(26, y + s + 18, cost, cls=cls, anchor="start"))
    row(64, "through the gap: six and two", 5, (0, 1), (9, 10), GREEN, "1 + (3·6 + 3·2)/21 = 2.14 tests expected", OK)
    row(160, "at the median: four and four", 4, (0, 0.7), (0.6, 10), RED, "1 + (2.4·4 + 19.8·4)/21 = 5.23", BAD)
    txt, _ = para(26, 244, "A line that enters the big box enters a box inside it with probability equal to the ratio of their "
                  "surfaces: 3/21 for each green box, 19.8/21 for the long red one. The median cut makes a box that is "
                  "nearly the parent again, full of air. Not cutting at all: 8.", cols=62)
    b.extend(txt)
    # right: bars
    bx, by, bw = 470, 66, 330
    b.append(label(bx - 20, 28, "ns for a 30 m ray, three structures, four meshes", cls="sm", anchor="start"))
    cols = (GREEN, AMBER, RED)
    y = by
    for name, n, ns, ms in TREE:
        b.append(label(bx - 20, y + 2, f"{name}, {n:,}", cls="xs", anchor="start"))
        for k in range(3):
            yy = y + 8 + k * 15
            ww = logx(ns[k], 20, 6000, 0, bw)
            b.append(box(bx, yy, ww, 12, cols[k], opacity=0.6, rx=1, width=0.8))
            b.append(label(bx + ww + 6, yy + 10, f"{ns[k]:,}", cls="xs mono", anchor="start"))
            b.append(label(966, yy + 10, f"{ms[k]:.2f} ms", cls="xs mono muted", anchor="end"))
        y += 66
    b.append(label(966, by + 2, "to build", cls="xs muted", anchor="end"))
    b.append(label(bx, y + 4, "log scale", cls="xs muted", anchor="start"))
    b.extend(legend(bx + 80, y + 4, [(GREEN, "a tree cut by surface area"), (AMBER, "a tree cut at the median"), (RED, "8.8's grid, over triangles")]))
    return svg(uid, W, y + 52, "The surface-area rule, and what a tree is worth over a grid",
               "Left: eight triangles in a long box, six at one end and two at the other, cut through the gap and at the "
               "median, with the expected cost of each. Right: bars of nanoseconds per ray for two trees and the uniform "
               "grid on four meshes; the grid is close on the first three and thirty times slower on the last.", b)


def fig7():
    """The edge that is not there (§9)."""
    uid, W = "i7", 980
    b = [cmarker(uid, "red", RED), cmarker(uid, "green", GREEN), cmarker(uid, "grey", GREY)]
    b.append(label(26, 28, "What the narrow phase is shown", cls="sm", anchor="start"))
    gy = 190
    b.append(cline(40, gy, 236, gy, BLUE, 3.0))
    b.append(cline(236, gy, 430, gy, AMBER, 3.0))
    b.append(cline(236, gy - 8, 236, gy + 34, GREY, 1.0, "4 3"))
    b.append(box(90, gy + 13 - 120, 152, 120, GREY, opacity=0.10, rx=0, width=1.4))
    b.append(carrow(166, gy - 60, 214, gy - 60, uid, "grey", GREY, 1.5))
    b.append(label(166, gy - 70, "2 m/s", cls="xs mono"))
    b.append(carrow(239, gy + 6, 199, gy + 6, uid, "red", RED, 2.4))
    b.append(label(250, gy + 24, "out of the amber one, alone: back", cls="xs", anchor="start"))
    b.append(carrow(130, gy + 12, 130, gy - 30, uid, "green", GREEN, 2.4))
    b.append(label(138, gy - 18, "out of the blue one: up", cls="xs", anchor="start"))
    b.append(label(100, gy + 30, "4.5 mm in (drawn thicker)", cls="xs muted", anchor="start"))
    b.append(label(250, gy - 8, "2 mm past the seam", cls="xs muted", anchor="start"))
    txt, _ = para(26, gy + 58, "The crate rests 4.5 mm into the floor, where 8.10's slop leaves it, and its front has just "
                  "crossed onto the next triangle. Out of that triangle, seen by itself, the nearest way is 2 mm back and "
                  "not 4.5 mm up. The minimum translation is right. The triangle's edge is not an edge of anything.", cols=66)
    b.extend(txt)
    rx = 474
    b.append(label(rx, 28, "Forty frictionless crates over flat ground, 3 s", cls="sm", anchor="start"))
    rows = [[n, (l, BAD if l[0] != "0" else OK), w_, m, (c, BAD if c != "0" else OK)] for n, l, w_, m, c in SEAM]
    t, th = tbl(rx, 66, ["", "lost speed", "worst, m/s", "mean", "sideways"], rows, [160, 76, 80, 66, 76], title="pushed at 2.022 m/s; sideways = contact normals no flat floor has")
    b.extend(t)
    y = 66 + th + 34
    rows = [[n, w_, m, (c, BAD if c != "0" else OK)] for n, w_, m, c in ROLL]
    t, th2 = tbl(rx, y, ["", "worst, m/s", "mean", "sideways"], rows, [188, 90, 80, 90], title="the same over ground that rolls 25 cm, at 4 m/s; edges to 8.7°")
    b.extend(t)
    txt, nh = para(rx, y + th2 + 20, "The second row is the first to the last digit. An exporter splits every vertex on a hard "
                   "edge, so by index no two triangles are neighbours, and the clamp has nothing to clamp with.", cols=72)
    b.extend(txt)
    return svg(uid, W, max(gy + 58 + 5 * 15, y + th2 + 20 + nh) + 10, "A crate stopped by the seam between two triangles of a flat floor",
               "Left: a crate sunk slightly into a floor made of two triangles, its front just over the seam, with the "
               "minimum translation out of each: up for the near one, backwards for the far one. Right: two tables of end "
               "speeds with the narrow phase believed, with edges switched on or off, and with the wedge clamp.", b)


def fig8():
    """The wedge (§9)."""
    uid, W = "i8", 980
    b = [cmarker(uid, "blue", BLUE), cmarker(uid, "red", RED), cmarker(uid, "green", GREEN), cmarker(uid, "amber", AMBER)]
    panels = [("a ridge: open by its angle", 40, "in the wedge: kept", True), ("a seam: shut", 0, "clamped to up", False),
              ("a hollow: shut", -35, "clamped to up", False), ("a border: anything goes", None, "kept", True)]
    for k, (title, phi, note, kept) in enumerate(panels):
        cx, cy, L, R = 130 + k * 242, 172, 88, 82
        b.append(label(cx - 104, 28, title, cls="sm", anchor="start"))
        b.append(cline(cx, cy, cx - L, cy, BLUE, 3.0))
        a_n = 90.0
        if phi is None:
            a_lo = -90.0
        else:
            r = math.radians(phi)
            b.append(cline(cx, cy, cx + L * math.cos(r), cy + L * math.sin(r), AMBER, 3.0))
            a_lo = 90.0 - phi
            nx, ny = math.cos(math.radians(a_lo)), math.sin(math.radians(a_lo))
            if phi != 0:
                b.append(carrow(cx, cy, cx + R * nx, cy - R * ny, uid, "amber", AMBER, 1.6, "5 3"))
                b.append(label(cx + (R + 8) * nx + (8 if phi > 0 else -8), cy - (R + 8) * ny - 2, "n′", cls="xs mono"))
        b.append(carrow(cx, cy, cx, cy - R, uid, "blue", BLUE, 1.8))
        b.append(label(cx - 10, cy - R + 8, "n", cls="xs mono", anchor="end"))
        if phi is None or phi > 0:
            pts = [(cx, cy)]
            steps = 24
            for i in range(steps + 1):
                a = math.radians(a_n + (a_lo - a_n) * i / steps)
                pts.append((cx + 58 * math.cos(a), cy - 58 * math.sin(a)))
            b.append(polygon(pts, GREEN, 0.18, 0.6))
        raw = {0: 68.0, 1: 4.0, 2: 10.0, 3: 0.0}[k]
        rx_, ry_ = math.cos(math.radians(raw)), math.sin(math.radians(raw))
        b.append(carrow(cx, cy, cx + 72 * rx_, cy - 72 * ry_, uid, "green" if kept else "red", GREEN if kept else RED, 2.2))
        if not kept:
            pts = []
            for i in range(15):
                a = math.radians(raw + 4 + (84 - raw - 4) * i / 14)
                pts.append((cx + 46 * math.cos(a), cy - 46 * math.sin(a)))
            b.append(poly(pts, RED, 1.0, "3 3", close=False))
        b.append(label(cx - 104, 262, note, cls=OK if kept else BAD, anchor="start"))
    txt, _ = para(26, 290, "Each picture looks along an edge. Blue is the triangle being asked about, amber its neighbour. A body "
                  "outside the surface can only be pushed in a direction between the two normals; the thick arrow is what the "
                  "narrow phase answered. A flag that says \"this edge is sharp enough to believe\" keeps the raw arrow in the "
                  "first picture whatever it is. The wedge asks where in the picture it points.", cols=150)
    b.extend(txt)
    return svg(uid, W, 344, "Which directions a surface can push in, at each kind of edge",
               "Four cross-sections of an edge. At a ridge the legal directions fill the wedge between the two normals; at a "
               "flat seam and in a hollow the wedge is a single direction, the triangle's own normal; at the border of a sheet "
               "every direction on the outside is legal.", b)


def fig9():
    """A sheet has two sides (§10)."""
    uid, W = "i9", 980
    b = [cmarker(uid, "green", GREEN), cmarker(uid, "red", RED), cmarker(uid, "grey", GREY)]
    b.append(label(26, 28, "Two ways out, and only one is meant", cls="sm", anchor="start"))
    for k, (y, name, up) in enumerate(((0.10, "centre 10 cm above", True), (-0.10, "centre 10 cm below", False))):
        cx, gy, s = 120 + k * 200, 150, 90.0
        b.append(cline(cx - 84, gy, cx + 84, gy, BLUE, 2.6))
        b.append(box(cx - s / 2, gy - y * s - s / 2, s, s, GREY, opacity=0.12, rx=0))
        b.append(dot(cx, gy - y * s, AMBER, 3.5))
        if up:
            b.append(carrow(cx + 56, gy + 28, cx + 56, gy - 30, uid, "green", GREEN, 2.2))
            b.append(label(cx, gy + 66, "8.6 says up 0.40", cls="xs mono"))
            b.append(label(cx, gy + 82, "the mesh says up 0.40", cls=OK))
        else:
            b.append(carrow(cx + 56, gy - 30, cx + 56, gy + 28, uid, "red", RED, 2.2))
            b.append(label(cx, gy + 66, "8.6 says down 0.40", cls=BAD))
            b.append(label(cx, gy + 82, "the mesh says nothing", cls="xs mono"))
        b.append(label(cx, 60, name, cls="xs"))
    txt, _ = para(26, 262, "A crate halfway through one triangle. The nearest way out of a flat thing turns over as the centre "
                  "crosses it, and below, it finishes the job of falling through. One-sided, the triangle pushes up while "
                  "the centre is above and lets go once it is not.", cols=64)
    b.extend(txt)
    x0, y0, w, h = 520, 52, 400, 190
    b.append(label(x0 - 40, 28, "A 0.25 m ball thrown at a sheet: how often it goes through", cls="sm", anchor="start"))
    b.append(frame(x0, y0, w, h))
    for p in (0, 25, 50, 75, 100):
        yy = y0 + h - p / 100 * h
        b.append(rule(x0, yy, x0 + w, yy, width=0.6))
        b.append(label(x0 - 6, yy + 4, f"{p}%", cls="xs mono", anchor="end"))
    pts = []
    for i in range(121):
        v = 5 + (130 - 5) * i / 120
        p = max(0.0, 1 - 0.25 / (v / 60))
        pts.append((x0 + (v - 5) / 125 * w, y0 + h - p * h))
    b.append(poly(pts, PURPLE, 1.6, close=False))
    for v, p in ODDS:
        xx, yy = x0 + (v - 5) / 125 * w, y0 + h - p / 100 * h
        b.append(halo(xx, yy, PURPLE))
        b.append(dot(xx, yy, RED))
        b.append(label(xx, y0 + h + 16, str(v), cls="xs mono"))
    b.append(label(x0 + w / 2, y0 + h + 34, "speed, m/s, at 60 steps a second", cls="xs muted"))
    b.extend(legend(x0 - 40, y0 + h + 58, [(PURPLE, "1 − r/(v·h)"), (RED, "measured, 400 phases a point; a cast first: 0% at every speed")]))
    return svg(uid, W, 342, "A triangle has a front and a back, and no thickness to be caught by",
               "Left: a crate through a triangle with its centre just above and just below; the convex answer pushes it up, "
               "then down; the one-sided answer pushes up, then not at all. Right: the fraction of balls that pass through a "
               "sheet against speed, on the closed form one minus r over v h.", b)


FIGS = [fig1, fig2, fig3, fig4, fig5, fig6, fig7, fig8, fig9]


def main():
    for i, f in enumerate(FIGS, start=1):
        write(f"l814_fig{i}.svg", f())


if __name__ == "__main__":
    main()
