#!/usr/bin/env python3
"""scratch/figs_95.py — Lesson 9.5's diagrams.

Same rules as 5.1-9.4's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. The pictures are the world demo's own, written by
verify_95.py --frame and --wrong (scratch/l95_img_*.jpg).

THE COLOUR RULE, as this lesson reads it: blue is OURS (the world, our memory, the program),
amber is ON THE CARD, green is the picture on its way to the screen, red is a mistake.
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
    with open(os.path.join(OUT, f"l95_img_{name}.jpg"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="data:image/jpeg;base64,{data}"/>'


def heads(uid):
    return [cmarker(uid, "blue", BLUE), cmarker(uid, "amber", AMBER), cmarker(uid, "green", GREEN), cmarker(uid, "red", RED), cmarker(uid, "grey", GREY)]


def fig1():
    """One frame (§1)."""
    b = [picture(10, 10, 940, 529, "all")]
    return svg("k1", 960, 549, "Module 6, in one frame",
               "A courtyard of posts at dusk. A character walks in the middle, in front of three metal rings. On the left a brazier "
               "throws sparks, on the right a lantern glows on a plinth and three panes of coloured glass stand one behind another. "
               "Long shadows cross the floor, a blue spotlight falls between the rings, and a line of text at the top counts what was drawn.", b)


def fig2():
    """From an entity to a pixel (§2)."""
    uid, b = "k2", heads("k2")
    b.append(label(116, 26, "the world", cls="sm"))
    for i, (n, d) in enumerate((("camera", "+ world_transform"), ("renderable", "+ world_transform"), ("local_light", "+ world_transform"))):
        y = 44 + i * 62
        b.append(box(26, y, 180, 46, BLUE, opacity=0.18))
        b.append(label(116, y + 19, n, cls="sm mono"))
        b.append(label(116, y + 36, d, cls="xs mono muted"))
    b.append(box(26, 244, 180, 46, BLUE, opacity=0.18))
    b.append(label(116, 263, "asset_store", cls="sm mono"))
    b.append(label(116, 280, "meshes, textures", cls="xs muted"))

    b.append(hollow(256, 36, 452, 262, GREY, dash="5 4"))
    b.append(label(482, 26, "world_renderer::draw", cls="sm mono"))
    steps = (("gather", "a draw item for each mesh, a light for each lamp", 74), ("choose", "in view? many at once, one by one, or sorted?", 124),
             ("fit shadows", "3 cascades, 1 spot, 6 sides of a cube", 174), ("declare", "31 passes, and what each reads and writes", 224))
    for n, d, y in steps:
        b.append(box(280, y - 20, 112, 36, BLUE, opacity=0.18))
        b.append(label(336, y + 3, n, cls="xs"))
        b.append(label(404, y + 3, d, cls="xs muted", anchor="start"))
    for y in (90, 140, 190):
        b.append(carrow(336, y, 336, y + 11, uid, "grey", GREY, 1.2))
    b.append(box(280, 258, 112, 30, AMBER, opacity=0.22))
    b.append(label(336, 277, "gpu_assets", cls="xs mono"))
    b.append(label(404, 277, "here already, or uploaded now", cls="xs muted", anchor="start"))
    for y0 in (67, 129, 191):
        b.append(carrow(208, y0, 276, 70 if y0 == 67 else (74 if y0 == 129 else 78), uid, "blue", BLUE, 1.2))
    b.append(carrow(208, 267, 276, 272, uid, "blue", BLUE, 1.2))

    b.append(label(832, 26, "the card", cls="sm"))
    for i, (n, d) in enumerate((("shadow maps", "10 of the passes"), ("the scene, in light", "4 samples a pixel"), ("bloom", "down and up again"), ("the picture", "tone curve, text"))):
        y = 44 + i * 62
        c = GREEN if i == 3 else AMBER
        b.append(box(746, y, 172, 46, c, opacity=0.22))
        b.append(label(832, y + 19, n, cls="sm"))
        b.append(label(832, y + 36, d, cls="xs muted"))
        if i:
            b.append(carrow(832, y - 15, 832, y - 3, uid, "amber", AMBER, 1.2))
    b.append(carrow(640, 224, 743, 76, uid, "grey", GREY, 1.2))
    return svg(uid, 944, 312, "From an entity to a pixel",
               "On the left the world's components and the asset store. In the middle the four steps of a draw: gather, choose, fit "
               "shadows, declare, with the list of uploaded assets below. On the right what the card draws: shadow maps, the scene, "
               "bloom, and the picture.", b)


def fig3():
    """The pointer that moved (§3)."""
    uid, b = "k3", heads("k3")

    def row(y, x, n, c, first=0, w=54):
        for i in range(n):
            b.append(box(x + i * w, y, w - 4, 28, c, opacity=0.25))
            b.append(label(x + i * w + (w - 4) / 2, y + 18, f"mesh {i + first}", cls="xs"))
    b.append(label(26, 28, "a vector, with room for four", cls="sm", anchor="start"))
    row(44, 26, 4, AMBER)
    b.append(label(26, 176, "draw items, made as we go", cls="xs muted", anchor="start"))
    for i in range(4):
        b.append(box(26 + i * 54, 136, 50, 22, BLUE, opacity=0.25))
        b.append(carrow(51 + i * 54, 134, 51 + i * 54, 76, uid, "blue", BLUE, 1.1))
    b.append(label(270, 28, "… and mesh 4 arrives", cls="sm", anchor="start"))
    for i in range(4):
        b.append(hollow(270 + i * 54, 44, 50, 28, RED, dash="3 3"))
        b.append(box(270 + i * 54, 136, 50, 22, BLUE, opacity=0.25))
        b.append(carrow(295 + i * 54, 134, 295 + i * 54, 76, uid, "red", RED, 1.1))
    b.append(label(378, 98, "freed", cls="xs"))
    row(190, 270, 5, AMBER, w=46)
    b.append(label(270, 236, "moved here, all of them", cls="xs muted", anchor="start"))
    b.append(cline(520, 20, 520, 246, GREY, 0.6))
    b.append(label(546, 28, "a deque: blocks that never move", cls="sm", anchor="start"))
    row(44, 546, 4, AMBER)
    row(44, 778, 1, AMBER, first=4)
    b.append(hollow(542, 40, 218, 36, GREY))
    b.append(hollow(774, 40, 154, 36, GREY))
    for i in range(5):
        x = 546 + i * 54 if i < 4 else 778
        b.append(box(x, 136, 50, 22, BLUE, opacity=0.25))
        b.append(carrow(x + 25, 134, x + 25, 76, uid, "blue", BLUE, 1.1))
    t, _ = para(546, 190, "Nothing warned about this. The very first frame crashed inside the graphics driver, a long way from "
                          "here, reading a buffer through a pointer to freed memory.", 62)
    b += t
    return svg(uid, 960, 252, "The pointer that moved",
               "Left: four uploaded meshes in a vector and four draw items that point to them. Middle: a fifth mesh is added, the "
               "vector moves everything to a new place, and the four pointers point to freed memory. Right: a deque adds a new "
               "block and leaves the old one where it is.", b)


def fig4():
    """The order inside the scene pass (§4)."""
    uid, b = "k4", heads("k4")
    items = (("solid things, together", "one draw for all that share a mesh and a material", "tests, writes", 0.32),
             ("solid things, one by one", "thin ones, mirrored ones: another way to cull", "tests, writes", 0.32),
             ("the sky", "at the far plane, so only where nothing else is", "tests", 0.13),
             ("glass, from the back", "it covers part of what is there: it must be there", "tests", 0.13),
             ("sparks", "they add light, so they need no order", "tests", 0.13))
    w, gap = 176, 10
    for i, (n, why, depth, c) in enumerate(items):
        x = 16 + i * (w + gap)
        b.append(box(x, 34, w, 40, AMBER, opacity=c))
        b.append(label(x + w / 2, 59, n, cls="sm"))
        t, _ = para(x + w / 2, 96, why, 28, cls="xs", anchor="middle")
        b += t
        b.append(label(x + w / 2, 144, "depth: " + depth, cls="xs mono muted"))
        if i:
            b.append(carrow(x - gap - 2, 54, x - 1, 54, uid, "grey", GREY, 1.4))
    b.append(label(16, 22, "one pass, in this order →", cls="xs muted", anchor="start"))
    return svg(uid, 950, 160, "The order inside the scene pass",
               "Five steps from left to right: solid things together, solid things one by one, the sky, glass from the back, and "
               "sparks. All of them test depth, and only the first two write it.", b)


def fig5():
    """The frame as passes (§5)."""
    uid, b = "k5", heads("k5")
    lanes = (("sun", 3, "cascades", 40, 62), ("point lamp", 6, "six sides", 88, 60), ("spot lamp", 1, "", 136, 6), ("sparks", 8, "compute: 6 steps, clear, list", 184, 172))
    x0, w = 118, 24
    for n, k, d, y, tw in lanes:
        b.append(label(108, y + 17, n, cls="xs", anchor="end"))
        for i in range(k):
            b.append(box(x0 + i * (w + 4), y, w, 26, AMBER, opacity=0.12 if n == "sparks" else 0.3))
        if d:
            b.append(label(x0 + k * (w + 4) + 6, y + 17, d, cls="xs muted", anchor="start"))
        b.append(carrow(x0 + k * (w + 4) + tw, y + 13, 536, 118 + (y - 112) * 0.28, uid, "grey", GREY, 1.1))
    b.append(box(540, 66, 96, 100, AMBER, opacity=0.3))
    b.append(label(588, 106, "scene", cls="sm"))
    b.append(label(588, 124, "4 samples", cls="xs muted"))
    b.append(label(588, 140, "→ 1", cls="xs muted"))
    hs = (62, 48, 36, 26, 18, 12)
    x = 664
    pos = []
    for i, h in enumerate(hs):
        b.append(box(x, 116 - h / 2, 14, h, GREEN, opacity=0.28))
        pos.append(x)
        x += 18
    for i, h in enumerate(reversed(hs[:-1])):
        b.append(box(x, 116 - h / 2, 14, h, GREEN, opacity=0.5))
        x += 18
    b.append(label(664 + 54, 176, "down", cls="xs muted"))
    b.append(label(664 + 108 + 45, 176, "and up", cls="xs muted"))
    b.append(label(664 + 99, 72, "bloom", cls="xs"))
    b.append(carrow(638, 116, 661, 116, uid, "grey", GREY, 1.2))
    b.append(box(880, 82, 66, 68, GREEN, opacity=0.3))
    b.append(label(913, 113, "finish", cls="sm"))
    b.append(label(913, 130, "+ text", cls="xs muted"))
    b.append(carrow(862, 116, 877, 116, uid, "grey", GREY, 1.2))
    b.append(f'<path d="M 588 64 C 588 30, 913 20, 913 78" fill="none" stroke="{GREY}" stroke-width="1.1" marker-end="url(#e-grey-{uid})"/>')
    b.append(label(750, 26, "and the scene itself", cls="xs muted"))
    return svg(uid, 960, 226, "The frame, as thirty-one passes",
               "Four rows of passes feed the scene pass: three cascades, six sides of the point lamp's cube, one spot shadow map, and "
               "eight compute passes for the sparks. The scene feeds six bloom passes down and five up, and then the finishing pass, "
               "which also reads the scene itself.", b)


def fig6():
    """Seven frames with something missing (§5)."""
    b = []
    names = ("sky", "shadows", "lamps", "glass", "sparks", "bloom", "aa")
    for i, n in enumerate(names):
        x, y = 10 + (i % 4) * 238, 26 + (i // 4) * 166
        b.append(label(x, y - 6, "--without " + n, cls="xs mono", anchor="start"))
        b.append(picture(x, y, 228, 128, "no_" + n))
    t, _ = para(10 + 3 * 238, 206, "The last is hard to see at this size, and easy when the picture moves: every edge has steps, and "
                                   "the metal sparkles.", 34)
    b += t
    return svg("k6", 960, 326, "The same frame, seven times, each without one thing",
               "Seven small pictures of the courtyard: without the sky, without shadows, without lamps, without glass, without "
               "sparks, without bloom, and without antialiasing.", b)


def fig7():
    """Recorded, and run (§7)."""
    uid, b = "k7", heads("k7")
    names = ("+x", "−x", "+y", "−y", "+z", "−z")
    b.append(label(26, 26, "one place, written six times", cls="sm", anchor="start"))
    x = 120
    b.append(label(110, 58, "we write", cls="xs", anchor="end"))
    b.append(label(110, 100, "we record", cls="xs", anchor="end"))
    for i, n in enumerate(names):
        b.append(box(x + i * 60, 42, 52, 24, BLUE, opacity=0.25))
        b.append(label(x + i * 60 + 26, 58, n, cls="xs mono"))
        b.append(hollow(x + i * 60, 84, 52, 24, AMBER, dash="3 3"))
        b.append(label(x + i * 60 + 26, 100, "copy", cls="xs"))
    sx = x + 6 * 60 + 14
    b.append(cline(sx, 34, sx, 292, GREY, 1.0, dash="4 3"))
    b.append(label(sx, 24, "submit", cls="xs"))
    b.append(label(sx + 118, 58, "the buffer now", cls="xs", anchor="end"))
    b.append(box(sx + 126, 42, 52, 24, RED, opacity=0.3))
    b.append(label(sx + 152, 58, "−z", cls="xs mono"))
    b.append(label(sx + 118, 100, "the card copies", cls="xs", anchor="end"))
    for i in range(6):
        b.append(box(sx + 126 + i * 50, 84, 44, 24, RED, opacity=0.3))
        b.append(label(sx + 148 + i * 50, 100, "−z", cls="xs mono"))
        b.append(label(sx + 148 + i * 50, 124, "to " + names[i], cls="xs mono muted"))
    b.append(label(26, 172, "six places, each written once", cls="sm", anchor="start"))
    b.append(label(110, 204, "we write", cls="xs", anchor="end"))
    b.append(label(110, 246, "we record", cls="xs", anchor="end"))
    for i, n in enumerate(names):
        b.append(box(x + i * 60, 188, 52, 24, BLUE, opacity=0.25))
        b.append(label(x + i * 60 + 26, 204, n, cls="xs mono"))
        b.append(hollow(x + i * 60, 230, 52, 24, AMBER, dash="3 3"))
        b.append(label(x + i * 60 + 26, 246, "copy", cls="xs"))
    b.append(label(sx + 118, 204, "the buffer now", cls="xs", anchor="end"))
    b.append(label(sx + 118, 246, "the card copies", cls="xs", anchor="end"))
    for i, n in enumerate(names):
        b.append(box(sx + 126 + i * 50, 188, 44, 24, AMBER, opacity=0.25))
        b.append(label(sx + 148 + i * 50, 204, n, cls="xs mono"))
        b.append(box(sx + 126 + i * 50, 230, 44, 24, AMBER, opacity=0.25))
        b.append(label(sx + 148 + i * 50, 246, n, cls="xs mono"))
        b.append(label(sx + 148 + i * 50, 270, "to " + n, cls="xs mono muted"))
    return svg(uid, 960, 300, "Recorded, and run",
               "Two timelines. Above, one place in a staging buffer is written six times and six copies are recorded; when the card "
               "runs them after the submit, all six read the last thing written. Below, six places are written once each, and each "
               "copy reads its own.", b)


def fig8():
    """Four pictures, all wrong (§8)."""
    b = []
    for i, n in enumerate(("six", "twice", "lantern", "front")):
        x, y = 10 + (i % 2) * 476, 10 + (i // 2) * 294
        b.append(picture(x, y, 464, 261, n))
        b.append(label(x, y + 278, "abcd"[i], cls="sm mono", anchor="start"))
    return svg("k8", 960, 594, "Four pictures, all of them wrong",
               "Four renders of the courtyard that differ in their light. In a the shadows are brown and not blue. In b pale blotches lie "
               "on the floor. In c the lantern glows and lights nothing. In d the panes of glass have changed their order.", b)


if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4, fig5, fig6, fig7, fig8), 1):
        write(f"l95_fig{k}.svg", f())
