#!/usr/bin/env python3
"""scratch/figs_97.py — Lesson 9.7's diagrams.

Same rules as 5.1-9.6's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. The numbers of Figures 1 and 4 are transcribed from
scratch/verify_97.log.

THE COLOUR RULE, as this lesson reads it: blue is memory in use, grey is memory nobody uses, green is
memory that has gone back to the system, amber is what outlives the rest, and red is a mistake.
"""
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


def heads(uid):
    return [cmarker(uid, "blue", BLUE), cmarker(uid, "red", RED), cmarker(uid, "grey", GREY)]


def fig1():
    """What asking costs (§3)."""
    b = []
    rows = (("malloc and free, at once", 6.7, BLUE, 0.3), ("malloc a thousand, then free them", 10.7, BLUE, 0.3), ("the pool, the same", 2.3, GREEN, 0.4),
            ("the arena, the same", 2.5, GREEN, 0.4), ("malloc here, free on another thread", 171, RED, 0.35))
    for i, (t, ns, c, o) in enumerate(rows):
        y = 16 + i * 27
        b.append(label(280, y + 14, t, cls="xs", anchor="end"))
        b.append(box(290, y, 560 * ns / 171, 18, c, opacity=o))
        b.append(label(298 + 560 * ns / 171, y + 13, f"{ns:g} ns" if ns != 171 else "about 170 ns", cls="xs mono", anchor="start"))
    return svg("m1", 960, 158, "What asking for memory costs",
               "Bars. A malloc and its free take 6.7 nanoseconds, 10.7 if a thousand are taken first. The pool takes 2.3 and the arena 2.5. "
               "If another thread gives the memory back it takes about 170.", b)


def fig2():
    """An arena (§4)."""
    uid, b = "m2", heads("m2")
    x0, u = 60, 13.5   # pixels a byte

    def bytes_(y, pieces, used, total=64):
        b.append(hollow(x0, y, u * total, 30, GREY))
        for a, n, t, c in pieces:
            b.append(box(x0 + u * a, y, u * n, 30, c, opacity=0.35 if c == BLUE else 0.25, rx=0))
            if t:
                b.append(label(x0 + u * (a + n / 2), y + 19, t, cls="xs mono"))
        b.append(carrow(x0 + u * used, y + 50, x0 + u * used, y + 33, uid, "blue", BLUE, 1.6))
        b.append(label(x0 + u * used, y + 63, f"used = {used}", cls="xs mono"))
    b.append(label(x0, 20, "13 bytes, and then a double, which must begin at a multiple of 8", cls="xs", anchor="start"))
    bytes_(30, ((0, 13, "13 bytes", BLUE), (13, 3, "gap", GREY), (16, 8, "double", BLUE)), 24)
    b.append(label(x0, 122, "and three vec3, which need 4", cls="xs", anchor="start"))
    bytes_(132, ((0, 13, "13 bytes", BLUE), (13, 3, "gap", GREY), (16, 8, "double", BLUE), (24, 36, "vec3 × 3", BLUE)), 60)
    b.append(label(x0, 224, "reset: one number, whatever was in it", cls="xs", anchor="start"))
    bytes_(234, (), 0)
    return svg(uid, 960, 304, "An arena is a block and a number",
               "Three snapshots of a block of 64 bytes. First 13 bytes, a gap of three and a double, with the mark at 24. Then three "
               "vectors more, with the mark at 60. Then the reset: the mark is at zero and the block is as good as new.", b)


def fig3():
    """A pool and its free list (§5)."""
    uid, b = "m3", heads("m3")
    w = 98

    def slab(y, cells, order):
        for i, t in enumerate(cells):
            x = 130 + i * (w + 8)
            b.append(box(x, y, w, 34, BLUE if t else GREY, opacity=0.35 if t else 0.15))
            b.append(label(x + w / 2, y + 21, t or "free", cls="xs mono" if t else "xs muted"))
        b.append(hollow(34, y + 5, 60, 24, GREY))
        b.append(label(64, y + 21, "free_", cls="xs mono"))
        at = [130 + i * (w + 8) + w / 2 for i in order]
        px, py = 94, y + 17
        for k, x in enumerate(at):
            deep = y + 46 + 8 * abs(order[k] - (order[k - 1] if k else 0)) ** 0.9
            b.append(f'<path d="M {px} {py if k == 0 else y + 34} C {px + 14 if k == 0 else px} {deep:.0f}, {x} {deep:.0f}, {x} {y + 38}" fill="none" stroke="{GREY}" '
                     f'stroke-width="1.3" marker-end="url(#e-grey-{uid})"/>')
            px = x + (10 if k + 1 < len(order) and order[k + 1] > order[k] else -10)
    b.append(label(34, 20, "seven rooms, four taken", cls="xs", anchor="start"))
    slab(30, ("job A", "", "job B", "job C", "", "job D", ""), (1, 4, 6))
    b.append(label(34, 124, "job C is done: its room becomes the first link", cls="xs", anchor="start"))
    slab(134, ("job A", "", "job B", "", "", "job D", ""), (3, 1, 4, 6))
    return svg(uid, 960, 208, "The list of free rooms is in the rooms",
               "A row of seven rooms, four of them with a job in it. A pointer called free leads to the second room, from there to the "
               "fifth and to the seventh. After job C has gone its room is the first in the list.", b)


def fig4():
    """What the heap cannot give back (§7)."""
    b = []
    n, w = 18, 48
    living = {2, 9, 15}
    rows = ((34, "the heap, while the level is loaded", "47 MB"), (98, "the level is gone", "47 MB"), (162, "malloc_trim: please tidy up", "8 MB"),
            (226, "an arena for the level, and the level is gone", "0"))
    for row, (y, title, mb) in enumerate(rows):
        b.append(label(40, y - 10, title, cls="xs", anchor="start"))
        b.append(label(40 + n * w + 8, y + 20, mb, cls="xs mono", anchor="start"))
        for i in range(n):
            x = 40 + i * w
            stays = i in living if row == 2 else row < 2
            if not stays:
                b.append(hollow(x, y, w - 5, 30, GREEN, dash="3 3"))
                continue
            b.append(box(x, y, w - 5, 30, BLUE if row == 0 else GREY, opacity=0.35 if row == 0 else 0.18))
            if i in living:
                b.append(box(x + 5 + (i * 29) % 30, y + 4, 5, 22, AMBER, opacity=0.9, rx=1, width=0.5))
    for i, (c, t, o) in enumerate(((BLUE, "a page in use", 0.35), (AMBER, "a small thing that lives on", 0.9), (GREY, "a page that is kept", 0.18), (GREEN, "given back to the system", 0.0))):
        x = 40 + i * 215
        b.append(box(x, 276, 13, 12, c, opacity=o) if o else hollow(x, 276, 13, 12, c, dash="3 3"))
        b.append(label(x + 20, 286, t, cls="xs", anchor="start"))
    return svg("m4", 970, 298, "What the heap cannot give back",
               "Rows of memory pages. While the level is loaded all are in use, and one in six has a small thing in it that will live on. "
               "When the level is gone the heap keeps all of them, because it can only give back from its end. Asked to tidy up it keeps "
               "one in six. With an arena for the level nothing of it stays.", b)


def fig5():
    """A hundred thousand nodes (§4)."""
    b = []
    rows = (("heap", TREE[0]), ("arena", TREE[1]))
    most = sum(TREE[0])
    names = ("build", "walk", "give back")
    for i, (t, v) in enumerate(rows):
        y = 18 + i * 44
        b.append(label(84, y + 20, t, cls="sm", anchor="end"))
        x = 96.0
        for k, us in enumerate(v):
            w = 730 * us / most
            b.append(box(x, y, max(w - 2, 0.8), 30, BLUE if k < 2 else GREY, opacity=(0.4, 0.2, 0.35)[k]))
            if w > 60:
                b.append(label(x + w / 2, y + 19, f"{names[k]} {us / 1000:.1f}" if w > 90 else f"back {us / 1000:.1f}", cls="xs mono"))
            x += w
        b.append(label(x + 8, y + 19, f"{sum(v) / 1000:.1f} ms", cls="xs mono", anchor="start"))
    return svg("m5", 960, 104, "A hundred thousand nodes",
               "Two bars. On the heap, building, walking and giving back a hundred thousand nodes. In an arena building takes a third as "
               "long, walking a little less, and giving back is too short to draw.", b)


with open(os.path.join(OUT, "verify_97.log"), encoding="utf-8") as _fh:
    TREE = [[float(x) for x in ln.split()[1:4]] for ln in _fh if ln.startswith(("  heap  ", "  arena ")) and ln.rstrip().endswith("us")]

if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig5, fig3, fig4), 1):
        write(f"l97_fig{k}.svg", f())
