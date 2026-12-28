#!/usr/bin/env python3
"""scratch/figs_910.py — Lesson 9.10's diagrams, and one picture of the editor.

Same rules as 5.1-9.9's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. scratch/l910_editor.jpg is `world --edit` with the lantern
selected, on lavapipe.

THE COLOUR RULE, as this lesson reads it: blue is data (the level), amber is what people do or see,
green is state (what happens while it plays), grey is over or gone, and red is lost.
"""
import base64
import os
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
    """The editor itself."""
    with open(os.path.join(OUT, "l910_editor.jpg"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    return svg("d1", 960, 540, "The editor over the running world",
               "A picture of the courtyard with two panels over it. On the left the things in the level, by name, with the lantern selected. On "
               "the right what the lantern consists of: transform, model and lamp, each with its fields.",
               [f'<image x="0" y="0" width="960" height="540" href="data:image/jpeg;base64,{data}"/>'])


def fig2():
    """Who knows what (§2)."""
    uid, b = "d2", heads("d2")

    def block(x, y, w, h, title, lines, c, o=0.18):
        b.append(box(x, y, w, h, c, opacity=o))
        b.append(label(x + w / 2, y + 20, title, cls="sm mono"))
        for i, t in enumerate(lines):
            b.append(label(x + w / 2, y + 38 + 15 * i, t, cls="xs muted"))
    block(30, 20, 230, 74, "world_editor", ("windows, buttons, widgets", "knows ImGui"), AMBER)
    block(350, 20, 230, 74, "edit_session", ("selected, changes, undo, play, save", "knows no window"), BLUE)
    block(350, 150, 230, 58, "write_scene, read_scene", ("9.8",), BLUE)
    block(30, 150, 230, 58, "component_types", ("9.8: names, kinds, places",), BLUE)
    block(680, 20, 200, 188, "registry", ("the world", "", "and beside it the asset_store"), GREY)
    b.append(carrow(262, 57, 346, 57, uid, "amber", AMBER, 1.6))
    b.append(label(304, 48, "does", cls="xs"))
    b.append(carrow(145, 96, 145, 146, uid, "amber", AMBER, 1.6))
    b.append(label(154, 126, "which widget?", cls="xs", anchor="start"))
    b.append(carrow(465, 96, 465, 146, uid, "blue", BLUE, 1.6))
    b.append(label(474, 126, "a step is a text", cls="xs", anchor="start"))
    b.append(carrow(582, 57, 676, 57, uid, "blue", BLUE, 1.6))
    b.append(carrow(582, 179, 676, 179, uid, "blue", BLUE, 1.6))
    b.append(carrow(346, 179, 264, 179, uid, "blue", BLUE, 1.6))
    return svg(uid, 910, 228, "Two halves of an editor",
               "The world editor has the widgets and asks the component types which one to draw. It calls the edit session for everything it "
               "does. The session changes the registry and remembers each step as a text, with the functions of lesson 9.8.", b)


def fig3():
    """Undo (§5)."""
    uid, b = "d3", heads("d3")
    w, g = 118, 26

    def steps(y, names, at, gone=()):
        for i, t in enumerate(names):
            x = 170 + i * (w + g)
            if i in gone:
                b.append(hollow(x, y, w, 44, GREY, dash="4 3"))
            else:
                b.append(box(x, y, w, 44, BLUE, opacity=0.32 if i == at else 0.13))
                for k in range(4):
                    b.append(cline(x + 10, y + 24 + 5 * k - 1, x + (70, 88, 60, 80)[k], y + 24 + 5 * k - 1, GREY, 1))
            b.append(label(x + 10, y + 15, t, cls="xs muted" if i in gone else "xs", anchor="start"))
        x = 170 + at * (w + g) + w / 2
        b.append(carrow(x, y + 64, x, y + 48, uid, "amber", AMBER, 1.8))
        b.append(label(x, y + 77, "here", cls="xs"))
    b.append(label(170, 18, "three changes", cls="xs", anchor="start"))
    steps(26, ("as it was read", "position", "intensity", "duplicate"), 3)
    b.append(label(170, 126, "undo, twice: an older text is read", cls="xs", anchor="start"))
    steps(134, ("as it was read", "position", "intensity", "duplicate"), 1)
    b.append(label(170, 234, "and then something else: what was undone is gone", cls="xs", anchor="start"))
    steps(242, ("as it was read", "position", "colour", "duplicate"), 2, gone=(3,))
    return svg(uid, 900, 330, "Undo is a row of texts and a place in it",
               "Three rows of four texts. After three changes the place is at the last. After undoing twice it is at the second, and the later "
               "ones are still there. After another change the third is a new one and the fourth is gone.", b)


def fig4():
    """Hanging a thing on another (§6)."""
    uid, b = "d4", heads("d4")
    k = 62.0

    def panel(x0, title, cup, c, say):
        y0 = 206
        b.append(label(x0, 20, title, cls="xs", anchor="start"))
        b.append(cline(x0, y0, x0 + 4.8 * k, y0, GREY, 1))
        b.append(box(x0 + 1 * k - 44, y0 - 2 * k + 9, 88, 2 * k - 9, BLUE, opacity=0.2))
        b.append(label(x0 + 1 * k, y0 - 0.9 * k, "table", cls="xs"))
        lx, ly = x0 + 4 * k, y0 - 1.5 * k
        b.append(f'<circle cx="{lx}" cy="{ly}" r="9" fill="{AMBER}" opacity="0.45"/>')
        b.append(label(lx + 14, ly + 4, "lamp", cls="xs", anchor="start"))
        cx, cy = x0 + cup[0] * k, y0 - cup[1] * k
        b.append(box(cx - 11, cy - 9, 22, 18, c, opacity=0.5))
        b.append(label(cx, cy - 14, "cup", cls="xs"))
        b.append(carrow(lx - (0 if cx == lx else 10), ly - (11 if cx == lx else 3), cx + (0 if cx == lx else 14), cy + (12 if cx == lx else 4), uid, "amber", AMBER, 1.3, dash="4 3"))
        b.append(label(x0, y0 + 22, say, cls="xs mono", anchor="start"))
    panel(40, "hung on the lamp, its transform as it was", (4, 2.5), RED, "position 0 1 0: it has jumped")
    panel(480, "hung on the lamp by the editor", (1, 2), GREEN, "position -3 0.5 0: it is where it was")
    return svg(uid, 860, 242, "The same place, seen from somebody else",
               "Two views of a table, a lamp and a cup from the side. On the left the cup has been hung on the lamp with its old numbers and has "
               "jumped above the lamp. On the right it stands where it stood, and its numbers are others.", b)


def fig5():
    """Data and state (§7)."""
    uid, b = "d5", heads("d5")
    y = 40
    b.append(label(30, y + 15, "the level", cls="xs", anchor="start"))
    b.append(label(30, y + 75, "the world", cls="xs", anchor="start"))
    x = [120, 330, 640, 890]
    b.append(box(x[0], y, x[1] - x[0], 26, BLUE, opacity=0.25, rx=0))
    b.append(box(x[1], y, x[2] - x[1], 26, BLUE, opacity=0.10, rx=0))
    b.append(box(x[2], y, x[3] - x[2], 26, BLUE, opacity=0.25, rx=0))
    b.append(label((x[0] + x[1]) / 2, y + 17, "you change it", cls="xs"))
    b.append(label((x[1] + x[2]) / 2, y + 17, "waits, as a text", cls="xs"))
    b.append(label((x[2] + x[3]) / 2, y + 17, "you change it", cls="xs"))
    b.append(box(x[0], y + 60, x[1] - x[0], 26, BLUE, opacity=0.25, rx=0))
    b.append(box(x[1], y + 60, x[2] - x[1], 26, GREEN, opacity=0.28, rx=0))
    b.append(box(x[2], y + 60, x[3] - x[2], 26, BLUE, opacity=0.25, rx=0))
    b.append(label((x[0] + x[1]) / 2, y + 77, "is the level", cls="xs"))
    b.append(label((x[1] + x[2]) / 2, y + 77, "lives: rings turn, sparks fly", cls="xs"))
    b.append(label((x[2] + x[3]) / 2, y + 77, "is the level", cls="xs"))
    b.append(cline(x[1], 24, x[1], y + 96, GREY, 1, dash="3 3"))
    b.append(cline(x[2], 24, x[2], y + 96, GREY, 1, dash="3 3"))
    b.append(label(x[1], 18, "Play", cls="sm"))
    b.append(label(x[2], 18, "Stop", cls="sm"))
    b.append(carrow(x[2] - 30, y + 28, x[2] + 14, y + 57, uid, "blue", BLUE, 1.6))
    b.append(label(x[2] - 40, y + 48, "is read again", cls="xs", anchor="end"))
    b.append(carrow(500, y, 500, y - 14, uid, "amber", AMBER, 1.4))
    b.append(label(500, y - 20, "Save", cls="xs"))
    return svg(uid, 920, 146, "What lives and what is saved",
               "Two rows over time. Until Play the world is the level. Between Play and Stop the world lives and the level waits as a text; "
               "saving takes it from there. At Stop it is read again and the world is the level once more.", b)


if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4, fig5), 1):
        write(f"l910_fig{k}.svg", f())
