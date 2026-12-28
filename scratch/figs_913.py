#!/usr/bin/env python3
"""scratch/figs_913.py — Lesson 9.13's diagrams.

Same rules as 5.1-9.12's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. The numbers of Figure 3 are read from scratch/verify_913.log.
scratch/l913_page.png is a page of docs/api/ in Chromium.

THE COLOUR RULE, as this lesson reads it: blue is code, amber is a comment, green is a page that somebody reads,
grey is what is skipped, and red is a complaint.
"""
import base64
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


def fig1():
    """One source (§2)."""
    uid, b = "g1", heads("g1")
    b.append(box(16, 26, 190, 66, BLUE, opacity=0.14))
    b.append(label(111, 52, "141 headers", cls="sm"))
    b.append(label(111, 72, "code, and /// above it", cls="xs muted"))
    b.append(box(16, 124, 190, 66, BLUE, opacity=0.14))
    b.append(label(111, 150, "demos/first_game", cls="xs mono"))
    b.append(label(111, 170, "a program", cls="xs muted"))
    b.append(box(336, 74, 176, 68, AMBER, opacity=0.2))
    b.append(label(424, 102, "tools/apidoc.py", cls="xs mono"))
    b.append(label(424, 122, "a second", cls="xs muted"))
    b.append(carrow(206, 59, 334, 96, uid, "blue", BLUE, 1.6))
    b.append(carrow(206, 157, 334, 122, uid, "blue", BLUE, 1.6))
    for y, t, u in ((8, "docs/api/", "a page for each header"), (76, "docs/guide.html", "for the first afternoon"), (144, "complaints", "no comment; no such name; old page")):
        c = RED if t == "complaints" else GREEN
        b.append(box(640, y, 230, 54, c, opacity=0.16))
        b.append(label(755, y + 23, t, cls="xs mono"))
        b.append(label(755, y + 42, u, cls="xs muted"))
        b.append(carrow(512, 108, 638, y + 27, uid, "red" if c == RED else "green", c, 1.6))
    b.append(cline(111, 92, 111, 122, GREY, 1, dash="3 3"))
    b.append(label(119, 111, "the compiler reads both", cls="xs muted", anchor="start"))
    b.append(label(320, 40, "nobody writes a page", cls="xs muted"))
    return svg(uid, 886, 208, "One source, and no copy",
               "On the left the headers with their comments and a small program, both of which the compiler reads as well. In the middle one tool. On the right what it makes: a page for each header, "
               "a guide, and a list of complaints.", b)


def fig2():
    """How the reader goes through a header (§3)."""
    uid, b = "g2", heads("g2")
    lines = [("/// The first thing that `r` meets.", AMBER, "doc: keep it"),
             ("[[nodiscard]] pick_hit pick(registry& w, const ray& r);", BLUE, "; ends it: a function"),
             ("", None, ""),
             ("/// What `pick` has found.", AMBER, "doc"),
             ("struct pick_hit", BLUE, "struct … {: go in"),
             ("{", BLUE, ""),
             ("    ecs::entity e{};      ///< the one that was hit", BLUE, "{} belongs to a value; doc behind it"),
             ("    bool hit() const { return e.valid(); }", BLUE, "( ) {: a body, skip it"),
             ("private:", GREY, "from here on it is not ours to say"),
             ("    int cache_ = 0;", GREY, ""),
             ("};", BLUE, "out again")]
    for i, (t, c, note) in enumerate(lines):
        y = 12 + i * 23
        if t:
            b.append(box(14, y, 470, 20, c, opacity=0.13, rx=2, stroke=False) if False else f'<rect x="14" y="{y}" width="470" height="20" fill="{c}" opacity="0.13"/>')
            b.append(label(22, y + 14, t.replace(" ", "\u00a0"), cls="xs mono", anchor="start"))
        if note:
            b.append(carrow(486, y + 10, 528, y + 10, uid, "grey", GREY, 1))
            b.append(label(536, y + 14, note, cls="xs", anchor="start"))
    return svg(uid, 860, 272, "Where does a declaration end?",
               "Eleven lines of a header, and beside each what the reader makes of it: a comment is kept, a semicolon ends a function, struct with a brace is entered, braces behind a member belong to its value, "
               "braces behind round brackets are a body and are skipped, and what is private is left out.", b)


def fig3():
    """The second opinion (§3)."""
    b = []
    with open(os.path.join(OUT, "verify_913.log"), encoding="utf-8") as fh:
        log = fh.read()
    we, they, both = map(int, re.search(r"names: (\d+) by our reader, (\d+) by Doxygen \S+ (\d+) by both", log).groups())
    k = 0.128
    x = 110
    b.append(box(x, 34, both * k, 34, GREEN, opacity=0.3, rx=0))
    b.append(label(x + both * k / 2, 56, f"{both:,} names that both have found".replace(",", "\u202f"), cls="sm"))
    b.append(box(x - 14, 34, 12, 34, BLUE, opacity=0.5, rx=0))
    b.append(box(x + both * k + 2, 34, 12, 34, AMBER, opacity=0.5, rx=0))
    b.append(label(x - 20, 47, f"{we - both}", cls="xs mono", anchor="end"))
    b.append(label(x - 20, 63, "only ours", cls="xs muted", anchor="end"))
    b.append(label(x + both * k + 20, 47, f"{they - both}", cls="xs mono", anchor="start"))
    b.append(label(x + both * k + 20, 63, "only Doxygen's", cls="xs muted", anchor="start"))
    b.append(label(x - 14, 92, "friends, which Doxygen has in another drawer", cls="xs", anchor="start"))
    b.append(label(x + both * k + 14, 92, "in a namespace detail, left out on purpose", cls="xs", anchor="end"))
    return svg("g3", 850, 104, "A second opinion", f"A long bar for the {both} names that both programs have found, and at its ends two thin ones: {we - both} that only ours has, and {they - both} that only Doxygen has.", b)


def fig4():
    """A page (§4)."""
    with open(os.path.join(OUT, "l913_page.jpg"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    return svg("g4", 900, 640, "A page of docs/api/", "The page of ui/pick.hpp: each thing with its declaration, its fields and its comment. Types in declarations are links.",
               [f'<image x="0" y="0" width="900" height="640" href="data:image/jpeg;base64,{data}"/>'])


if __name__ == "__main__":
    for k, f in enumerate((fig1, fig2, fig3, fig4), 1):
        write(f"l913_fig{k}.svg", f())
