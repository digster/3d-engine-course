#!/usr/bin/env python3
"""scratch/figs_98.py — Lesson 9.8's diagrams.

Same rules as 5.1-9.7's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. The numbers of Figure 4 are read from
scratch/verify_98.log.

THE COLOUR RULE, as this lesson reads it: blue is what the file has, grey is what can be left out
or does not matter, amber is a name that stands for something else, green is what is safe and red
is what is lost.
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
    return [cmarker(uid, "blue", BLUE), cmarker(uid, "amber", AMBER), cmarker(uid, "grey", GREY), cmarker(uid, "green", GREEN)]


def fig1():
    """What becomes of what (§2)."""
    uid, b = "s1", heads("s1")
    rows = (("position, scale, colours", "1.5  0.6  1.2", "the numbers, to the last bit", BLUE, "blue"),
            ("the mesh", "1048576", "its name: cube", AMBER, "amber"),
            ("the parent", "entity 68, gen. 1", "it stands in the parent's braces", AMBER, "amber"),
            ("the parts of a model", "meshes, materials", "the name of the model's file", AMBER, "amber"),
            ("the matrix in the world", "sixteen numbers", "nothing: it follows from the rest", GREY, "grey"),
            ("whatever is as usual", "scale 1 1 1", "nothing: everybody knows it", GREY, "grey"))
    b.append(label(300, 18, "in memory", cls="sm", anchor="middle"))
    b.append(label(700, 18, "in the file", cls="sm", anchor="middle"))
    for i, (what, mem, out, c, head) in enumerate(rows):
        y = 32 + i * 38
        b.append(label(190, y + 19, what, cls="xs", anchor="end"))
        b.append(box(202, y, 196, 28, c, opacity=0.18))
        b.append(label(300, y + 18, mem, cls="xs mono"))
        b.append(carrow(404, y + 14, 548, y + 14, uid, head, c, 1.5))
        b.append(box(554, y, 292, 28, c, opacity=0.18) if c != GREY else hollow(554, y, 292, 28, GREY, dash="3 3"))
        b.append(label(700, y + 18, out, cls="xs"))
    return svg(uid, 900, 264, "What a world in memory becomes in a file",
               "Six rows. Numbers are written as they are. A mesh handle becomes the mesh's name, a parent becomes nesting, a model's "
               "parts become the name of its file. The world matrix and whatever has its usual value are not written.", b)


def fig2():
    """Text into a tree (§3)."""
    uid, b = "s2", heads("s2")
    text = ("scene 1", "", "entity lantern {", "    transform {", "        position 1.5 0.6 1.2", "    }", "    spin", "}")
    b.append(box(24, 18, 262, 184, GREY, opacity=0.10))
    for i, ln in enumerate(text):
        b.append(label(36, 38 + i * 21, str(i + 1), cls="xs mono muted", anchor="start"))
        b.append(f'<text x="60" y="{38 + i * 21}" text-anchor="start" class="xs mono" xml:space="preserve">{ln}</text>')

    def node(x, y, name, values, line):
        w = 178
        b.append(box(x, y, w, 40, BLUE, opacity=0.22))
        b.append(label(x + 10, y + 17, name, cls="xs mono", anchor="start"))
        b.append(label(x + 10, y + 32, values, cls="xs mono muted", anchor="start"))
        b.append(label(x + w - 8, y + 17, f"line {line}", cls="xs muted", anchor="end"))
        return x, y, w
    s = node(344, 18, "scene", "1", 1)
    e = node(580, 18, "entity", "lantern", 3)
    t = node(580, 104, "transform", "", 4)
    p = node(580, 190, "position", "1.5 0.6 1.2", 5)
    k = node(816, 104, "spin", "", 7)
    for (x0, y0, w0), (x1, y1, _) in ((s, e), (t, k)):
        b.append(carrow(x0 + w0 + 2, y0 + 20, x1 - 4, y1 + 20, uid, "blue", BLUE, 1.5))
        b.append(label((x0 + w0 + x1) / 2, y0 + 12, "next", cls="xs"))
    for (x0, y0, w0), (x1, y1, _) in ((e, t), (t, p)):
        b.append(carrow(x0 + 40, y0 + 42, x1 + 40, y1 - 4, uid, "blue", BLUE, 1.5))
        b.append(label(x0 + 50, (y0 + 40 + y1) / 2 + 4, "first", cls="xs", anchor="start"))
    return svg(uid, 1010, 244, "Eight lines and the tree they become",
               "On the left a short scene. On the right its tree: scene has entity as its next, entity has transform as its first, transform "
               "has position as its first and spin as its next. Each node knows its line.", b)


def fig3():
    """A description (§5)."""
    uid, b = "s3", heads("s3")
    x0, u = 60, 20.0   # pixels a byte
    b.append(label(x0, 18, "one transform: 40 bytes", cls="xs", anchor="start"))
    for at, n, name in ((0, 12, "position"), (12, 16, "rotation"), (28, 12, "scale")):
        b.append(box(x0 + u * at, 28, u * n, 34, BLUE, opacity=0.25, rx=0))
        b.append(label(x0 + u * (at + n / 2), 50, name, cls="xs mono"))
        b.append(label(x0 + u * at, 76, str(at), cls="xs mono muted"))
    b.append(label(x0 + u * 40, 76, "40", cls="xs mono muted"))
    rows = (("position", "vec3", "&c->position", "position 1.5 0.6 1.2", 0), ("rotation", "rotation", "&c->rotation", "(as usual: no line)", 12), ("scale", "vec3", "&c->scale", "scale 0.8 0.8 0.8", 28))
    b.append(label(x0 + 10, 118, "name", cls="xs muted", anchor="start"))
    b.append(label(x0 + 150, 118, "kind", cls="xs muted", anchor="start"))
    b.append(label(x0 + 280, 118, "at", cls="xs muted", anchor="start"))
    b.append(label(x0 + 560, 118, "and what is written", cls="xs muted", anchor="start"))
    for i, (name, kind, at, text, off) in enumerate(rows):
        y = 126 + i * 32
        b.append(box(x0, y, 440, 26, AMBER, opacity=0.16))
        b.append(label(x0 + 10, y + 17, name, cls="xs mono", anchor="start"))
        b.append(label(x0 + 150, y + 17, kind, cls="xs mono", anchor="start"))
        b.append(label(x0 + 280, y + 17, at, cls="xs mono", anchor="start"))
        c = GREY if i == 1 else BLUE
        b.append(carrow(x0 + 446, y + 13, x0 + 548, y + 13, uid, "grey" if i == 1 else "blue", c, 1.4))
        b.append(hollow(x0 + 554, y, 246, 26, GREY, dash="3 3") if i == 1 else box(x0 + 554, y, 246, 26, BLUE, opacity=0.2))
        b.append(label(x0 + 564, y + 17, text, cls="xs muted" if i == 1 else "xs mono", anchor="start"))
    return svg(uid, 920, 232, "A component, its description, and its text",
               "Above, the forty bytes of a transform: position from 0, rotation from 12, scale from 28. Below, the description: three rows "
               "with a name, a kind and a way to the member. From each row the line in the file, except for the rotation, which is as usual.", b)


def fig4():
    """One wrong character (§7)."""
    b = []
    n = DAMAGE
    names = ("cannot be read, and the line is named", "read, with a complaint and its line", "means the same", "means something else, and nobody can tell")
    colours = (GREEN, GREEN, GREY, RED)
    x = 40.0
    for i, k in enumerate(n):
        w = 860 * k / sum(n)
        b.append(box(x, 18, w - 2, 38, colours[i], opacity=(0.45, 0.22, 0.2, 0.45)[i]))
        if w > 60:
            b.append(label(x + w / 2, 42, str(k), cls="sm mono"))
        x += w
    for i, t in enumerate(names):
        px, py = 40 + (i % 2) * 430, 76 + (i // 2) * 22
        b.append(box(px, py, 13, 12, colours[i], opacity=(0.45, 0.22, 0.2, 0.45)[i]))
        b.append(label(px + 20, py + 10, f"{n[i]}: {t}", cls="xs", anchor="start"))
    return svg("s4", 940, 122, "Ten thousand scenes with one wrong character",
               f"A bar of ten thousand files. {n[0]} cannot be read, {n[1]} are read with a complaint, {n[2]} mean the same as before, and "
               f"{n[3]} mean something else without anybody noticing.", b)


def fig5():
    """Saving (§8)."""
    uid, b = "s5", heads("s5")

    def file(x, y, name, part, c, note):
        b.append(hollow(x, y, 128, 30, c))
        if part > 0:
            b.append(box(x, y, 128 * part, 30, c, opacity=0.3))
        b.append(label(x + 64, y + 19, name, cls="xs mono"))
        b.append(label(x + 64, y + 45, note, cls="xs muted"))
    b.append(label(30, 24, "over the old one", cls="sm", anchor="start"))
    for i, (part, c, note) in enumerate(((1, GREEN, "the old one"), (0, RED, "emptied"), (0.45, RED, "the disk is full"), (0.45, RED, "half of the new one"))):
        file(170 + i * 196, 10, "level.scene", part, c, note)
        if i:
            b.append(carrow(170 + i * 196 - 62, 25, 170 + i * 196 - 6, 25, uid, "grey", GREY, 1.4))
    b.append(cline(30, 78, 930, 78, GREY, 1, dash="3 4"))
    b.append(label(30, 112, "beside it", cls="sm", anchor="start"))
    for i, (part, c, note) in enumerate(((1, GREEN, "the old one"), (1, GREEN, "the old one"), (1, GREEN, "the old one"), (1, BLUE, "the new one"))):
        file(170 + i * 196, 98, "level.scene", part, c, note)
        if i:
            b.append(carrow(170 + i * 196 - 62, 113, 170 + i * 196 - 6, 113, uid, "grey", GREY, 1.4))
    for i, (part, note) in ((1, (0.45, "is being written")), (2, (1.0, "complete, and on the disk"))):
        file(170 + i * 196, 166, "level.scene.new", part, BLUE, note)
    b.append(carrow(170 + 2 * 196 + 132, 178, 170 + 3 * 196 + 40, 150, uid, "blue", BLUE, 1.6))
    b.append(label(170 + 3 * 196 - 4, 184, "rename", cls="xs", anchor="start"))
    return svg(uid, 960, 224, "Two ways to save a file",
               "Above: written over the old one, the file is empty, then half full when the disk is full, and half a file is what is left. "
               "Below: the new one is written beside the old one. Only when it is complete it takes its name, in one step.", b)


with open(os.path.join(OUT, "verify_98.log"), encoding="utf-8") as _fh:
    _t = _fh.read()
    _m = re.search(r"of 10000 files: (\d+) cannot be read, (\d+) are read with a complaint and its line,\s+(\d+) mean what they meant, and (\d+)", _t)
    DAMAGE = [int(x) for x in _m.groups()]

if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4, fig5), 1):
        write(f"l98_fig{k}.svg", f())
