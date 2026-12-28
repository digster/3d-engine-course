#!/usr/bin/env python3
"""scratch/figs_911.py — Lesson 9.11's diagrams, and one row of pictures of the handles.

Same rules as 5.1-9.10's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. scratch/l911_handles.jpg is `world --edit` on lavapipe:
moving, turning and scaling the lantern. The numbers of Figure 4 are read from scratch/verify_911.log.

THE COLOUR RULE, as this lesson reads it: amber is the mouse and its ray, blue is what is in the
world, green is the answer, grey is help, and red is where there is none.
"""
import base64
import math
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


def dot(x, y, c, r=4):
    return f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{c}"/>'


def fig1():
    """The handles."""
    with open(os.path.join(OUT, "l911_handles.jpg"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    return svg("g1", 960, 344, "Move, turn, scale",
               "Three pictures of the lantern with handles. On the left three arrows and small squares, the red arrow highlighted. In the middle "
               "three rings; the lantern has been turned about the vertical one, and a text says by how much. On the right three lines with "
               "boxes at their ends; the lantern has been pulled to twice its height.",
               [f'<image x="0" y="0" width="960" height="320" href="data:image/jpeg;base64,{data}"/>'] +
               [label(160 + 320 * i, 338, t, cls="xs") for i, t in enumerate(("W: move", "E: turn", "R: scale"))])


def fig2():
    """From a pixel to a thing (§2)."""
    uid, b = "g2", heads("g2")
    ex, ey = 60, 146
    b.append(dot(ex, ey, AMBER, 5))
    b.append(label(ex, ey + 22, "eye", cls="xs"))
    # the picture, one unit away
    px = 170
    b.append(cline(px, 62, px, 198, GREY, 2))
    b.append(label(px, 54, "the picture", cls="xs"))
    my = 134
    b.append(box(px - 4, my - 5, 8, 10, AMBER, opacity=0.8, rx=0))
    b.append(label(px + 10, my + 20, "the pixel under the mouse", cls="xs", anchor="start"))
    k = (my - ey) / (px - ex)
    end = 860
    b.append(carrow(ex, ey, end, ey + k * (end - ex), uid, "amber", AMBER, 1.6))
    b.append(label(end + 6, ey + k * (end - ex) + 4, "t = 1", cls="xs mono", anchor="start"))
    # things: a cube whose box is hit and whose triangles are not, one that is hit, one behind
    cx, cy = 390, 108
    b.append(hollow(cx - 34, cy - 34, 68, 68, GREY, dash="4 3"))
    b.append(f'<path d="M {cx - 34} {cy + 34} L {cx + 34} {cy + 34} L {cx + 34} {cy + 14} Z" fill="{BLUE}" opacity="0.28" stroke="{BLUE}"/>')
    b.append(label(cx, cy + 52, "box yes, triangles no", cls="xs"))
    x2 = 560
    y2 = ey + k * (x2 - ex)
    b.append(box(x2, y2 - 44, 62, 88, BLUE, opacity=0.28))
    b.append(dot(x2, y2, GREEN, 5))
    b.append(label(x2 + 31, y2 + 62, "the first: this one", cls="xs"))
    x3 = 730
    y3 = ey + k * (x3 - ex)
    b.append(box(x3, y3 - 30, 62, 60, BLUE, opacity=0.12))
    b.append(label(x3 + 31, y3 + 48, "further than that: not looked at", cls="xs"))
    return svg(uid, 930, 222, "A pixel is a ray",
               "Seen from the side: from the eye a ray goes through one pixel of the picture into the world. It crosses the box round a wedge but not "
               "the wedge, then hits a block, which is the answer, and a third thing behind that is not looked at.", b)


def fig3():
    """The nearest points of a ray and an arrow (§4): the worked example in an oblique view."""
    uid, b = "g3", heads("g3")

    def at(x, y, z):   # x right, y up, z towards us and to the left and down
        return 330 + 88 * x - 40 * z, 150 - 56 * y + 27 * z
    o = at(0, 0, 0)
    for v, t, c in (((5, 0, 0), "x", BLUE), ((0, 2.2, 0), "y", GREY), ((0, 0, 4.4), "z", GREY)):
        e = at(*v)
        b.append(carrow(*o, *e, uid, "blue" if c == BLUE else "grey", c, 2.4 if c == BLUE else 1))
        b.append(label(e[0] + 12, e[1] + 4, t, cls="xs"))
    eye = at(0, 2, 4)
    b.append(cline(*eye, *at(0, 0, 4), GREY, 0.8, dash="3 3"))
    b.append(dot(*eye, AMBER, 5))
    b.append(label(eye[0] - 8, eye[1] - 10, "eye (0, 2, 4)", cls="xs", anchor="end"))
    far = at(4.2, -2.2, -0.2)
    b.append(carrow(*eye, *far, uid, "amber", AMBER, 1.8))
    for n in (1, 2):
        p = at(n, 2 - n, 4 - n)
        b.append(dot(*p, AMBER, 2.5))
        b.append(label(p[0] + 6, p[1] - 7, str(n), cls="xs muted", anchor="start"))
    p, q = at(3, -1, 1), at(3, 0, 0)
    b.append(cline(*p, *q, GREEN, 2))
    b.append(dot(*p, AMBER, 4.5))
    b.append(dot(*q, GREEN, 5))
    b.append(label(q[0] + 4, q[1] - 12, "3 along the arrow", cls="xs", anchor="start"))
    b.append(label(p[0] - 10, p[1] + 16, "3 along the ray", cls="xs", anchor="end"))
    b.append(label((p[0] + q[0]) / 2 + 12, (p[1] + q[1]) / 2 + 6, "at right angles to both", cls="xs", anchor="start"))
    return svg(uid, 900, 296, "Where on the arrow is the mouse?",
               "Three axes with the arrow along x in blue. From the eye at (0, 2, 4) the ray of the mouse passes below the arrow without meeting it. The "
               "shortest piece between the two is drawn in green; it is at right angles to both and touches the arrow at 3.", b)


def fig4():
    """An arrow that points at us (§4)."""
    b = []
    k = 13.0
    for i, (deg, px) in enumerate(STEEP):
        y = 14 + i * 26
        a = math.radians(deg)
        b.append(f'<circle cx="160" cy="{y + 9}" r="3" fill="{AMBER}"/>')
        b.append(cline(250 - 20 * math.cos(a), y + 9 + 9 * math.sin(a), 250 + 20 * math.cos(a), y + 9 - 9 * math.sin(a), BLUE, 2.2))
        b.append(cline(166, y + 9, 218, y + 9, GREY, 0.8, dash="2 3"))
        b.append(label(300, y + 13, f"{deg:.0f}°", cls="xs mono", anchor="end"))
        b.append(box(314, y, px * k, 18, RED if px > 12 else BLUE, opacity=0.35))
        b.append(label(322 + px * k, y + 13, f"{px:.1f}", cls="xs mono", anchor="start"))
    return svg("g4", 900, 172, "How far a thing jumps for one pixel of the mouse",
               "Bars for an arrow seen under 90, 45, 20, 10, 5 and 2 degrees. At 90 degrees the thing moves as far as the mouse, at 10 degrees six times as "
               "far, and at 2 degrees twenty-eight times.", b)


def fig5():
    """A line is a rectangle (§7)."""
    uid, b = "g5", heads("g5")
    x0, y0, x1, y1 = 150.0, 176.0, 610.0, 82.0
    d = math.hypot(x1 - x0, y1 - y0)
    ax, ay = (x1 - x0) / d, (y1 - y0) / d
    nx, ny = -ay, ax
    half, soft = 34, 12
    ends = []
    for e, s in ((0, 1), (1, 1), (1, -1), (0, -1)):
        px, py = (x1, y1) if e else (x0, y0)
        ends.append((px + nx * s * (half + soft) + ax * (half if e else -half), py + ny * s * (half + soft) + ay * (half if e else -half)))
    pts = " ".join(f"{x:.1f},{y:.1f}" for x, y in ends)
    b.append(f'<polygon points="{pts}" fill="{BLUE}" opacity="0.10" stroke="{BLUE}" stroke-dasharray="4 3"/>')
    core = " ".join(f"{(x1 if e else x0) + nx * s * half + ax * (half if e else -half):.1f},{(y1 if e else y0) + ny * s * half + ay * (half if e else -half):.1f}" for e, s in ((0, 1), (1, 1), (1, -1), (0, -1)))
    b.append(f'<polygon points="{core}" fill="{BLUE}" opacity="0.28"/>')
    b.append(cline(*ends[3], *ends[1], GREY, 1, dash="3 3"))
    b.append(cline(x0, y0, x1, y1, AMBER, 2))
    b.append(dot(x0, y0, AMBER, 5))
    b.append(dot(x1, y1, AMBER, 5))
    b.append(label(x0 + 4, y0 + 20, "a", cls="sm mono"))
    b.append(label(x1 - 2, y1 + 22, "b", cls="sm mono"))
    for (x, y), t, dx, dy in zip((ends[3], ends[2], ends[1], ends[0]), ("0, 3", "1", "2, 4", "5"), (-8, 8, 8, -8), (-6, -4, 14, 14)):
        b.append(label(x + dx, y + dy, t, cls="xs mono", anchor="end" if dx < 0 else "start"))
    x = 720
    b.append(label(x, 60, "from the vertex shader:", cls="xs", anchor="start"))
    b.append(label(x, 78, "six corners, in pixels", cls="xs", anchor="start"))
    b.append(box(x, 104, 14, 12, BLUE, opacity=0.28))
    b.append(label(x + 22, 114, "the line, as wide as asked", cls="xs", anchor="start"))
    b.append(box(x, 126, 14, 12, BLUE, opacity=0.10))
    b.append(label(x + 22, 136, "one pixel more, for a soft edge", cls="xs", anchor="start"))
    return svg(uid, 930, 250, "A line is a rectangle",
               "A slanted line from a to b, and round it a rectangle that is as wide as the line should be, with a pixel more on each side. Its four corners "
               "carry the numbers of the six vertices of two triangles.", b)


with open(os.path.join(OUT, "verify_911.log"), encoding="utf-8") as _fh:
    STEEP = [(float(m.group(1)), float(m.group(2))) for m in re.finditer(r"seen under\s+(\d+) degrees: .* that is\s+([\d.]+) pixels", _fh.read())]

if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4, fig5), 1):
        write(f"l911_fig{k}.svg", f())
