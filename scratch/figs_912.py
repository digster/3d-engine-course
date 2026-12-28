#!/usr/bin/env python3
"""scratch/figs_912.py — Lesson 9.12's diagrams, and a picture of a window that nobody likes to see.

Same rules as 5.1-9.11's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. scratch/l912_dialog.png is the packed `world` on a virtual
display, with no Vulkan driver. The numbers of Figures 3 and 4 are read from scratch/verify_912.log.

THE COLOUR RULE, as this lesson reads it: green goes to people, blue is a part of their system, amber
is kept by us, and red is what does not work.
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
with open(os.path.join(OUT, "verify_912.log"), encoding="utf-8") as _fh:
    LOG = _fh.read()


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def heads(uid):
    return [cmarker(uid, "blue", BLUE), cmarker(uid, "amber", AMBER), cmarker(uid, "grey", GREY), cmarker(uid, "green", GREEN), cmarker(uid, "red", RED)]


def needs():
    """What a program needs, and who has it (§2)."""
    uid, b = "g1", heads("g1")
    b.append(box(360, 118, 150, 44, GREEN, opacity=0.4))
    b.append(label(435, 145, "world", cls="sm mono"))
    b.append(hollow(262, 26, 346, 226, GREEN, dash="5 3"))
    b.append(label(435, 18, "in the box: we bring it", cls="sm"))
    for i, (t, x, y) in enumerate((("SDL", 280, 46), ("the C++ library", 430, 46), ("assets", 280, 204), ("shaders", 382, 204), ("licences", 492, 204))):
        w = {0: 120, 1: 158, 2: 88, 3: 96, 4: 98}[i]
        b.append(box(x, y, w, 30, GREEN, opacity=0.16))
        b.append(label(x + w / 2, y + 20, t, cls="xs"))
        b.append(carrow(max(372, min(498, x + w / 2)), 118 if y < 100 else 162, x + w / 2, y + 30 if y < 100 else y, uid, "green", GREEN, 1.1))
    b.append(hollow(668, 26, 226, 226, BLUE, dash="5 3"))
    b.append(label(781, 18, "in the system: we hope for it", cls="sm"))
    for i, (t, u) in enumerate((("the C library", "old enough?"), ("a graphics driver", "is there one?"), ("windows, sound", "asked for when needed"))):
        y = 46 + i * 66
        b.append(box(686, y, 190, 48, BLUE, opacity=0.14))
        b.append(label(781, y + 20, t, cls="xs"))
        b.append(label(781, y + 37, u, cls="xs muted"))
        b.append(carrow(510, 132 + 7 * i, 684, y + 24, uid, "blue", BLUE, 1.1))
    b.append(hollow(16, 26, 186, 226, AMBER, dash="5 3"))
    b.append(label(109, 18, "stays here", cls="sm"))
    for i, t in enumerate(("sources, compiler", "build_tree.txt", "debug information", "paths with our name")):
        b.append(box(30, 44 + i * 50, 158, 34, AMBER, opacity=0.16))
        b.append(label(109, 65 + i * 50, t, cls="xs"))
        b.append(cline(360, 131 + 6 * i, 204, 61 + i * 50, AMBER, 1, dash="3 3"))
    return svg(uid, 910, 268, "What a program needs, and who has it",
               "In the middle the program with everything that we pack: SDL, the C++ library, assets, shaders, licences. On the right what we find on the other "
               "computer: the C library, a graphics driver, windows and sound. On the left what stays with us: sources, a note of the build, debug information, paths.", b)


def archives():
    """One build, two archives, three systems (§3)."""
    uid, b = "g2", heads("g2")
    b.append(box(16, 84, 150, 62, GREY, opacity=0.16))
    b.append(label(91, 110, "the build directory", cls="xs"))
    b.append(label(91, 128, "is not changed", cls="xs muted"))
    b.append(carrow(166, 100, 232, 62, uid, "green", GREEN, 1.6))
    b.append(carrow(166, 130, 232, 182, uid, "amber", AMBER, 1.6))
    b.append(label(196, 58, "install", cls="xs mono", anchor="end"))
    b.append(box(234, 30, 180, 62, GREEN, opacity=0.3))
    b.append(label(324, 56, "for people", cls="sm"))
    b.append(label(324, 75, "stripped, signed, licensed", cls="xs muted"))
    b.append(box(234, 152, 180, 62, AMBER, opacity=0.25))
    b.append(label(324, 178, "for us", cls="sm"))
    b.append(label(324, 197, "address → line; keep it", cls="xs muted"))
    b.append(cline(324, 94, 324, 150, GREY, 1, dash="3 3"))
    b.append(label(332, 126, "one checksum joins them", cls="xs muted", anchor="start"))
    for i, (t, u, y) in enumerate((("Linux", "in an old system", 20), ("Windows", "without a console", 84), ("macOS", "World.app", 148))):
        b.append(box(560, y, 150, 48, BLUE, opacity=0.14))
        b.append(label(635, y + 20, t, cls="sm"))
        b.append(label(635, y + 37, u, cls="xs muted"))
        b.append(carrow(510, 62, 558, y + 24, uid, "blue", BLUE, 1.1))
        b.append(carrow(712, y + 24, 756, y + 24, uid, "green", GREEN, 1.2))
        b.append(label(764, y + 28, "unpack, look, run", cls="xs", anchor="start"))
    b.append(cline(416, 62, 510, 62, BLUE, 1.1))
    b.append(label(463, 54, "CI, three times", cls="xs"))
    b.append(box(560, 218, 150, 30, GREY, opacity=0.16))
    b.append(label(635, 238, "shaders, compiled once", cls="xs"))
    b.append(carrow(635, 217, 635, 198, uid, "grey", GREY, 1.1))
    return svg(uid, 910, 262, "One build, two archives, three systems",
               "From the build directory install makes two archives: one for people, and one with the debug information for us, joined by a checksum. CI does it on Linux, Windows and macOS with "
               "shaders that were compiled once, and unpacks and runs each.", b)


def where():
    """Built where, runs where (§4)."""
    b = []
    blocks = re.split(r"  the package, ", LOG.split("\nB. ")[1].split("\nC. ")[0])[1:]
    x0, w, y0, h = 250, 122, 58, 44
    for r, block in enumerate(blocks):
        name, needs = re.match(r"(.+?): needs glibc (\S+)", block).groups()
        rows = re.findall(r"^    (\S+):(\S+)\s+glibc (\S+)\s+(.+)$", block, re.M)
        y = y0 + r * (h + 12)
        b.append(label(236, y + 20, {"built here": "built on Ubuntu 24.04"}.get(name, name), cls="sm", anchor="end"))
        b.append(label(236, y + 37, f"needs {needs}", cls="xs mono muted", anchor="end"))
        for c, (dist, version, has, said) in enumerate(rows):
            x = x0 + c * (w + 8)
            if r == 0:
                b.append(label(x + w / 2, 24, f"{dist.capitalize()} {version}", cls="xs"))
                b.append(label(x + w / 2, 42, f"has {has}", cls="xs mono muted"))
            ok = said.startswith("starts")
            b.append(box(x, y, w, h, GREEN if ok else RED, opacity=0.3 if ok else 0.16))
            b.append(label(x + w / 2, y + 27, "starts" if ok else "does not start", cls="xs"))
    return svg("g3", 910, 176, "Built where, runs where",
               "A table of two packages and five clean systems with the C library versions 2.31, 2.35, 2.36, 2.39 and 2.41. The package that was built on Ubuntu 24.04 needs 2.38 "
               "and starts on two of them. The one that was built on Debian 12 needs 2.35 and starts on four.", b)


def bytes_():
    """Where the bytes are (§5)."""
    b = []
    got = {m.group(1).strip(): float(m.group(2)) for m in re.finditer(r"^  (\S.*?)\s{2,}([\d.]+) MB$", LOG, re.M)}
    k = 17.0
    rows = [("world", got["world, as it was built"], got["world, in the package"]), ("SDL", got["SDL, as it was built"], got["SDL, in the package"])]
    for i, (name, whole, kept) in enumerate(rows):
        y = 16 + i * 40
        b.append(label(130, y + 18, name, cls="sm mono", anchor="end"))
        b.append(box(142, y, kept * k, 26, GREEN, opacity=0.45, rx=0))
        b.append(box(142 + kept * k, y, (whole - kept) * k, 26, AMBER, opacity=0.22, rx=0))
        b.append(label(150 + whole * k, y + 18, f"{whole:.1f} → {kept:.1f} MB", cls="xs mono", anchor="start"))
    y = 104
    x = 142
    b.append(label(130, y + 18, "assets, shaders", cls="sm", anchor="end"))
    for name in ("assets", "shaders of this one"):
        b.append(box(x, y, got[name] * k, 26, GREEN, opacity=0.45 if name == "assets" else 0.7, rx=0))
        x += got[name] * k
    b.append(label(x + 8, y + 18, f"{got['assets']:.1f} + {got['shaders of this one']:.1f} MB", cls="xs mono", anchor="start"))
    y = 156
    b.append(box(142, y, 14, 12, GREEN, opacity=0.45))
    b.append(label(162, y + 10, f"goes to people: packed, {got['the archive']:.1f} MB", cls="xs", anchor="start"))
    b.append(box(430, y, 14, 12, AMBER, opacity=0.22))
    b.append(label(450, y + 10, f"the debugger's map, which we keep: packed, {got['the archive with the symbols']:.0f} MB", cls="xs", anchor="start"))
    return svg("g4", 860, 178, "Where the bytes are",
               f"Bars. World as it was built is {rows[0][1]:.0f} megabytes, of which {rows[0][2]:.1f} are program and the rest is debug information. SDL is {rows[1][1]:.0f}, of which "
               f"{rows[1][2]:.1f} are library. Assets and shaders together are 2 megabytes.", b)


def window():
    """The window (§6)."""
    with open(os.path.join(OUT, "l912_dialog.png"), "rb") as fh:
        raw = fh.read()
    w, h = int.from_bytes(raw[16:20], "big"), int.from_bytes(raw[20:24], "big")
    data = base64.b64encode(raw).decode()
    return svg("g5", w + 40, h + 40, "The program says why it cannot start",
               "A window. World has to stop. This computer has no graphics driver that we can use. It needs one with Vulkan. Then what SDL said, and where the log file is.",
               [f'<image x="20" y="20" width="{w}" height="{h}" href="data:image/png;base64,{data}"/>'])


def registers():
    """Why Direct3D refuses (§8)."""
    uid, b = "g6", heads("g6")

    def column(x, title, rows, colour):
        b.append(label(x + 75, 18, title, cls="xs mono"))
        for i, r in enumerate(rows):
            if r:
                b.append(box(x, 30 + 40 * i, 150, 30, colour, opacity=0.25))
                b.append(label(x + 75, 50 + 40 * i, r, cls="xs mono"))
            else:
                b.append(hollow(x, 30 + 40 * i, 150, 30, GREY, dash="4 3"))

    for x0, taken, ok, note in ((70, ("SV_Position", None), False, "uv is not read, and gone: refused"), (530, ("TEXCOORD0  (uv)", "SV_Position"), True, "uv is read: fits")):
        column(x0, "fullscreen.vert gives", ("TEXCOORD0  (uv)", "SV_Position"), BLUE)
        column(x0 + 210, "bloom_bright.frag takes", taken, GREEN if ok else RED)
        for i, r in enumerate(taken):
            if r:
                b.append(carrow(x0 + 152, 45 + 40 * (i if ok else 1), x0 + 208, 45 + 40 * i, uid, "green" if ok else "red", GREEN if ok else RED, 1.8))
        b.append(label(x0 + 180, 130, note, cls="sm"))
    for i in (0, 1):
        b.append(label(58, 50 + 40 * i, f"register {i}", cls="xs muted", anchor="end"))
    return svg(uid, 920, 144, "Two shaders that did not fit",
               "Twice two columns of registers. The vertex shader gives uv in register 0 and the position in register 1. On the left the pixel shader takes only the position, and from register 0, where "
               "the vertex shader has uv: this pair is refused. On the right it takes both from the registers where they are.", b)


def three():
    """One picture, three cards (§8)."""
    b = []
    for i, (name, api) in enumerate((("linux", "Linux, Vulkan"), ("windows", "Windows, Direct3D 12"), ("macos", "macOS, Metal"))):
        with open(os.path.join(OUT, f"l912_{name}.jpg"), "rb") as fh:
            data = base64.b64encode(fh.read()).decode()
        x = 10 + i * 312
        b.append(f'<image x="{x}" y="10" width="300" height="212" href="data:image/jpeg;base64,{data}"/>')
        b.append(label(x + 150, 241, api, cls="xs"))
    return svg("g7", 944, 253, "One picture, three cards", "The same part of the courtyard three times, from Linux with Vulkan, Windows with Direct3D 12 and macOS with Metal. One sees no difference.", b)


if __name__ == "__main__":
    for k, f in enumerate((needs, archives, where, bytes_, window, registers, three), 1):
        write(f"l912_fig{k}.svg", f())
