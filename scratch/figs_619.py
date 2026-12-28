#!/usr/bin/env python3
"""scratch/figs_619.py — Lesson 6.19's diagrams.

Same rules as 5.1-8.14's: computed coordinates, no fill on <text>, filenames in page
order, legends and notes outside the plot, literal Unicode. Every number is transcribed
from scratch/verify_619.log.

ONE NEW THING. This is a lesson about pictures, so three of its figures contain some:
small JPEGs (scratch/l619_img_*.jpg) embedded in the SVG as data URIs, which keeps the
page a single file. The four maps are the ones inside assets/lantern.glb, scaled to 180
pixels. The renders are `gltf_view --model lantern.glb --env --hdr`, the demo's own
picture at three times its size; the one called `old` came from the engine as 6.18b left
it, given the same file.

THE COLOUR RULE, as this lesson reads it:
  GREEN = the right answer      RED = the mistake
  BLUE  = the first thing in a pair, or a surface      AMBER = light, or the second
  GREY  = geometry, axes
"""
import base64
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from figs_510 import svg, box, hollow, label, AMBER, BLUE, GREEN, RED, PURPLE, GREY   # noqa: E402
from figs_610 import cline                                                            # noqa: E402
from figs_71 import cmarker, carrow, poly                                             # noqa: E402
from figs_81 import legend                                                            # noqa: E402
from figs_813 import para, dot, polygon                                               # noqa: E402

OUT = "scratch"


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def picture(x, y, w, h, name):
    with open(os.path.join(OUT, f"l619_img_{name}.jpg"), "rb") as fh:
        data = base64.b64encode(fh.read()).decode()
    return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="data:image/jpeg;base64,{data}"/>'


def fig1():
    """Before and after, one file (§1)."""
    uid, b = "j1", []
    for x, name, head, note in ((26, "old", "the engine before this lesson", "no pictures: 1, 1 and white"),
                                (276, "all", "the engine after it", "the same file, the same light")):
        b.append(label(x, 24, head, cls="sm", anchor="start"))
        b.append(picture(x, 36, 220, 360, name))
        b.append(label(x, 414, note, cls="xs muted", anchor="start"))
    x = 540
    b.append(label(x, 24, "What the file says about its one material", cls="sm", anchor="start"))
    rows = [("base colour", "a picture, inside the file", "not read: not a path"),
            ("metallic, roughness", "a picture, inside the file", "not read"),
            ("normal", "a picture, inside the file", "not read: not a path"),
            ("occlusion", "the same picture as roughness", "not read"),
            ("emissive", "a picture × 6", "not read"),
            ("the factors", "left out, so white, 1 and 1", "read, and believed")]
    b.append(label(x, 56, "the slot", cls="xs mono muted", anchor="start"))
    b.append(label(x + 130, 56, "in the file", cls="xs mono muted", anchor="start"))
    b.append(label(x + 320, 56, "before", cls="xs mono muted", anchor="start"))
    for i, (a, f, m) in enumerate(rows):
        y = 82 + i * 26
        b.append(cline(x, y - 17, x + 436, y - 17, GREY, 0.5))
        b.append(label(x, y, a, cls="xs", anchor="start"))
        b.append(label(x + 130, y, f, cls="xs muted", anchor="start"))
        b.append(label(x + 320, y, m, cls="xs t-ok" if i == 5 else "xs t-bad", anchor="start"))
    t, _ = para(x, 268, "Nothing on the left is a crash or a warning. A material whose pictures are missing is still a "
                        "material: the factors say metal 1, roughness 1, colour white, and the renderer draws exactly that.",
                74)
    b += t
    return svg(uid, 1000, 430, "The lantern before and after this lesson",
               "Two renders of the same glTF file, a painted lantern. On the left it is a featureless black shape. On the "
               "right it has green paint worn to metal at the edges and glowing glass. Beside them, a table of the "
               "material's slots and which of them the engine read.", b)


def fig2():
    """Four pictures and five slots (§3-§5)."""
    uid, b = "j2", [cmarker("j2", "grey", GREY)]
    s, top = 150, 40
    names = [("base", "base colour", "sRGB"), ("normal", "normal", "data"), ("orm", "lantern_orm", "data"), ("glow", "emissive", "sRGB")]
    xs = [26, 210, 424, 820]
    for x, (n, t, sp) in zip(xs, names):
        b.append(label(x, 26, t, cls="sm", anchor="start"))
        b.append(label(x + s, 26, sp, cls="xs mono " + ("t-ok" if sp == "data" else "muted"), anchor="end"))
        b.append(picture(x, top, s, s, n))
    y2 = 246
    chans = [("orm_r", "R", "occlusion", "how much sky it sees"), ("orm_g", "G", "roughness", "× roughnessFactor"),
             ("orm_b", "B", "metallic", "× metallicFactor")]
    for i, (n, c, t, d) in enumerate(chans):
        x = 240 + i * 184
        b.append(carrow(424 + 75, top + s + 4, x + 75, y2 - 24, uid, "grey", GREY, 1.2))
        b.append(label(x, y2 - 6, f"{c}: {t}", cls="sm", anchor="start"))
        b.append(picture(x, y2, s, s, n))
        b.append(label(x, y2 + s + 16, d, cls="xs muted", anchor="start"))
    t, _ = para(820, y2 + 6, "Two of the four are colours, and are stored through the sRGB curve. Two are measurements, and "
                             "are not. Nothing in a PNG says which: the slot does.", 27)
    b += t
    t, _ = para(26, y2 + 6, "Three measurements travel in one picture, because each needs one channel and a texture has "
                            "three. This is what an exporter means by ORM.", 30)
    b += t
    return svg(uid, 1000, y2 + s + 28, "The four images inside the lantern, and what each channel means",
               "Four square texture maps: base colour, a mostly blue normal map, a red-green-blue packed map, and an "
               "emissive map. The packed map is split into three grey pictures: occlusion in red, roughness in green, "
               "metallic in blue.", b)


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def fig3():
    """The curve on a measurement (§4)."""
    uid, b = "j3", []
    ox, oy, s = 70, 288, 236
    b.append(label(26, 26, "What the sampler hands the shader", cls="sm", anchor="start"))
    b.append(cline(ox, oy, ox + s, oy, GREY, 1.0))
    b.append(cline(ox, oy, ox, oy - s, GREY, 1.0))
    for v in (0.0, 0.5, 1.0):
        b.append(label(ox + v * s, oy + 16, f"{v:g}", cls="xs mono"))
        b.append(label(ox - 8, oy - v * s + 4, f"{v:g}", cls="xs mono", anchor="end"))
    b.append(label(ox + s / 2, oy + 34, "the number in the file", cls="xs muted"))
    b.append(cline(ox, oy, ox + s, oy - s, GREEN, 2.0))
    b.append(poly([(ox + i / 60 * s, oy - srgb_to_linear(i / 60) * s) for i in range(61)], RED, 2.0, close=False))
    b.append(cline(ox + 0.5 * s, oy, ox + 0.5 * s, oy - 0.5 * s, GREY, 1.0, "4 3"))
    b.append(dot(ox + 0.5 * s, oy - 0.5 * s, GREEN, 3.6))
    b.append(dot(ox + 0.5 * s, oy - 0.2140 * s, RED, 3.6))
    b.append(label(ox + 0.5 * s + 9, oy - 0.2140 * s + 15, "0.2140", cls="xs mono t-bad", anchor="start"))
    b += legend(26, oy + 60, [(GREEN, "read as data"), (RED, "read as a colour")])

    x0, w = 380, 270
    b.append(label(x0, 26, "The highlight that makes", cls="sm", anchor="start"))
    top = 1.0

    def lobe(rough, deg):
        a2 = rough ** 4
        c2 = math.cos(math.radians(deg)) ** 2
        return a2 / (math.pi * (c2 * (a2 - 1) + 1) ** 2)
    peak = lobe(0.2140, 0)
    base, h = 288, 236
    b.append(cline(x0, base, x0 + w, base, GREY, 1.0))
    for deg in (-60, -30, 0, 30, 60):
        b.append(label(x0 + w / 2 + deg / 60 * w / 2, base + 16, f"{deg}°", cls="xs mono"))
    b.append(label(x0 + w / 2, base + 34, "the half-vector's angle from the normal", cls="xs muted"))
    for rough, colour in ((0.2140, RED), (0.5, GREEN)):
        b.append(poly([(x0 + w / 2 + d / 2 / 60 * w / 2, base - lobe(rough, d / 2) / peak * h * top) for d in range(-120, 121)],
                      colour, 2.0, close=False))
    b.append(label(x0 + w / 2 + 10, base - h + 12, "30 × as high", cls="xs mono t-bad", anchor="start"))
    b.append(label(x0 + w / 2 + 52, base - 22, "roughness 0.5", cls="xs mono t-ok", anchor="start"))

    x = 700
    b.append(label(x, 26, "The whole lantern, averaged", cls="sm", anchor="start"))
    rows = [("", "as data", "as colour"), ("occlusion", "0.4224", "0.3453"), ("roughness", "0.3023", "0.1073"), ("metallic", "0.2274", "0.1811")]
    for i, (n, a, c) in enumerate(rows):
        y = 62 + i * 26
        b.append(label(x, y, n, cls="xs", anchor="start"))
        b.append(label(x + 170, y, a, cls="xs mono" + (" muted" if i == 0 else " t-ok"), anchor="end"))
        b.append(label(x + 260, y, c, cls="xs mono" + (" muted" if i == 0 else " t-bad"), anchor="end"))
        if i:
            b.append(cline(x, y - 17, x + 262, y - 17, GREY, 0.5))
    t, _ = para(x, 190, "The curve leaves 0 and 1 alone, so a map that is all black and white looks perfect either way. That "
                        "is how this survives a test on a chequered metal floor and fails on worn paint.", 46)
    b += t
    return svg(uid, 990, 378, "What the sRGB curve does to a roughness",
               "Left, a graph of value in against value out: a straight line, and a curve below it that turns one half "
               "into 0.2140. Middle, two highlight lobes, one thirty times higher and much narrower. Right, a table of "
               "the lantern's averages read both ways.", b)


def fig4():
    """Occlusion (§6)."""
    uid, b = "j4", [cmarker("j4", "amber", AMBER), cmarker("j4", "blue", BLUE)]
    b.append(label(26, 26, "One point, two questions", cls="sm", anchor="start"))
    # a groove
    gx, gy, half, depth = 170, 300, 34, 78
    body = [(26, gy - depth), (gx - half, gy - depth), (gx - half, gy), (gx + half, gy), (gx + half, gy - depth), (330, gy - depth),
            (330, gy + 40), (26, gy + 40)]
    b.append(polygon(body, GREY, 0.18, 1.4))
    # the open wedge of sky seen from the bottom
    ang = math.degrees(math.atan2(half, depth))
    R = 150
    wedge = [(gx, gy)] + [(gx + R * math.sin(math.radians(a)), gy - R * math.cos(math.radians(a))) for a in
                          [-ang + i * 2 * ang / 16 for i in range(17)]]
    b.append(polygon(wedge, BLUE, 0.16, 1.2))
    for a in range(-80, 81, 16):
        r = math.radians(a)
        inside = abs(a) < ang
        length = R if inside else half / max(1e-6, abs(math.sin(r)))
        b.append(carrow(gx, gy, gx + (length - 3) * math.sin(r), gy - (length - 3) * math.cos(r), uid, "blue", BLUE, 1.0) if inside
                 else cline(gx, gy, gx + length * math.sin(r), gy - length * math.cos(r), GREY, 0.9, "3 3"))
    b.append(carrow(gx + 86, gy - 222, gx + 6, gy - 16, uid, "amber", AMBER, 2.4))
    b.append(label(gx + 96, gy - 218, "the sun: one direction", cls="xs", anchor="start"))
    b.append(label(gx + 96, gy - 203, "it gets in, or it does not", cls="xs muted", anchor="start"))
    b.append(label(26, gy - 190, "the sky: every direction", cls="xs", anchor="start"))
    b.append(label(26, gy - 175, "a share of it gets in", cls="xs muted", anchor="start"))
    b.append(dot(gx, gy, GREEN, 4))

    x, w = 400, 180
    b.append(label(x, 26, "A groove that sees 0.349 of the sky, in red light", cls="sm", anchor="start"))
    rows = [("in sun and sky", [("open", 0.2966, BLUE, ""), ("the map dims the sky", 0.2569, GREEN, "87 %"), ("it dims everything", 0.1035, RED, "35 %")]),
            ("in shade", [("open", 0.0610, BLUE, ""), ("the map dims the sky", 0.0213, GREEN, "35 %"), ("it dims everything", 0.0213, RED, "35 %")])]
    y = 52
    for title, bars in rows:
        b.append(label(x, y, title, cls="xs mono muted", anchor="start"))
        for name, v, c, pc in bars:
            y += 22
            b.append(label(x + 142, y + 4, name, cls="xs", anchor="end"))
            b.append(box(x + 150, y - 7, v / 0.2966 * w, 14, c, opacity=0.55))
            b.append(label(x + 158 + v / 0.2966 * w, y + 4, f"{v:.4f}", cls="xs mono", anchor="start"))
            b.append(label(x + 208 + v / 0.2966 * w, y + 4, pc, cls="xs mono muted", anchor="start"))
        y += 34
    t, _ = para(x, y + 2, "Out of the sun the two agree, which is why the mistake is usually made on an overcast test scene and "
                          "found in a sunny one.", 62)
    b += t
    for i, (n, cap) in enumerate((("groove_noao", "without the map"), ("groove_all", "with it"))):
        xx = 812
        yy = 40 + i * 172
        b.append(picture(xx, yy, 150, 150, n))
        b.append(label(xx, yy - 6, cap, cls="xs", anchor="start"))
    return svg(uid, 990, 372, "Occlusion dims the light of the sky and not of the sun",
               "Left, a groove in cross-section: from its floor a narrow wedge of sky is visible, and one ray from the "
               "sun reaches it. Middle, bars showing the groove at 87 per cent in sun and 35 per cent in shade when only "
               "the sky is dimmed. Right, two close renders of the ledge under the lantern's glass, with and without the "
               "map.", b)


def fig5():
    """One map at a time (§5-§7)."""
    uid, b = "j5", []
    items = [("all", "everything", "what the artist made"), ("nomr", "without metallic-roughness", "1 and 1: all of it bare metal"),
             ("noem", "without emissive", "the glass is a dark brown"), ("bloom", "with 6.17b's lamps and bloom", "now it is brighter than paper")]
    for i, (n, t, d) in enumerate(items):
        x = 26 + i * 240
        b.append(label(x, 24, t, cls="sm", anchor="start"))
        b.append(picture(x, 36, 220, 360, n))
        b.append(label(x, 414, d, cls="xs muted", anchor="start"))
    return svg(uid, 992, 428, "The lantern with one map taken away at a time",
               "Four renders of the lantern: complete; without its metallic-roughness map, where the paint is dark and "
               "shiny like tinted metal; without its emissive map, where the glass is brown and unlit; and complete, at "
               "dusk with two lamps and bloom, where the glass glows.", b)


def fig6():
    """The cut (§9)."""
    uid, b = "j6", [cmarker("j6", "grey", GREY)]
    b.append(label(26, 26, "A 5 × 4 grid of vertices, and a ceiling of 12", cls="sm", anchor="start"))
    gx, gy, s = 40, 52, 46
    nx, ny = 5, 4
    # triangles in file order; greedy cut with ceiling 12, exactly as cut_into_pieces does it
    tris = []
    for y in range(ny - 1):
        for x in range(nx - 1):
            a = y * nx + x
            tris += [(a, a + nx, a + nx + 1), (a, a + nx + 1, a + 1)]
    pieces, cur, seen = [], [], []
    for t in tris:
        fresh = [v for v in dict.fromkeys(t) if v not in seen]
        if len(seen) + len(fresh) > 12:
            pieces.append((cur, seen))
            cur, seen = [], []
            fresh = list(dict.fromkeys(t))
        seen = seen + fresh
        cur = cur + [t]
    pieces.append((cur, seen))

    def P(v):
        return gx + (v % nx) * s, gy + (v // nx) * s
    cols = [BLUE, AMBER, PURPLE]
    for (ts, _), c in zip(pieces, cols):
        for t in ts:
            b.append(polygon([P(v) for v in t], c, 0.22, 1.0))
    owners = {}
    for i, (_, vs) in enumerate(pieces):
        for v in vs:
            owners.setdefault(v, []).append(i)
    twice = [v for v, o in owners.items() if len(o) > 1]
    for v in range(nx * ny):
        x, y = P(v)
        b.append(dot(x, y, RED if v in twice else GREY, 5 if v in twice else 3))
    y = gy + (ny - 1) * s + 34
    b += legend(26, y, [(cols[i], f"piece {i + 1}: {len(ts)} triangles, {len(vs)} vertices") for i, (ts, vs) in enumerate(pieces)]
                + [(RED, f"{sum(len(o) - 1 for o in owners.values())} vertices written twice")])

    x = 330
    b.append(label(x, 26, "Piece 2 has names of its own", cls="sm", anchor="start"))
    vs = pieces[1][1]
    b.append(label(x, 62, "in the file", cls="xs muted", anchor="start"))
    b.append(label(x, 122, "in the piece", cls="xs muted", anchor="start"))
    for i, v in enumerate(vs[:9]):
        xx = x + 84 + i * 30
        b.append(hollow(xx, 46, 26, 24, AMBER))
        b.append(label(xx + 13, 62, str(v), cls="xs mono"))
        b.append(carrow(xx + 13, 72, xx + 13, 102, uid, "grey", GREY, 1.0))
        b.append(hollow(xx, 106, 26, 24, GREEN))
        b.append(label(xx + 13, 122, str(i), cls="xs mono"))
    t, _ = para(x, 160, "A vertex is given the next free number the first time a piece uses it, so every piece counts from "
                        "nought and none of them passes 65,535.", 62)
    b += t

    x = 730
    b.append(label(x, 26, "What each answer costs", cls="sm", anchor="start"))
    heads = [("grid", 0), ("pieces", 92), ("repeated", 166), ("32-bit", 236)]
    for h, dx in heads:
        b.append(label(x + dx, 52, h, cls="xs mono muted", anchor="start" if dx == 0 else "end"))
    rows = [("256 × 256", "1", "0", "+780 KB"), ("257 × 257", "2", "0.39 %", "+786 KB"), ("300 × 300", "2", "0.33 %", "+1.07 MB"),
            ("700 × 700", "8", "1.00 %", "+5.86 MB"), ("a real head", "2", "0.33 %", "+1.51 MB")]
    for i, r in enumerate(rows):
        yy = 76 + i * 24
        b.append(cline(x, yy - 16, x + 238, yy - 16, GREY, 0.5))
        for (h, dx), v, cls in zip(heads, r, ("xs", "xs mono", "xs mono t-ok", "xs mono t-bad")):
            b.append(label(x + dx, yy, v, cls=cls, anchor="start" if dx == 0 else "end"))
    t, _ = para(x, 214, "The last column is what twice the index memory comes to, for a mesh that did not need it as well as "
                        "for one that did.", 40)
    b += t
    return svg(uid, 990, y + 76, "Cutting a primitive into pieces a 16-bit index can name",
               "Left, a small grid of triangles in two or three colours, one per piece, with the vertices on the cut marked "
               "in red. Middle, the file's vertex numbers mapped to a piece's own numbers starting from zero. Right, a "
               "table of grids with the pieces, the share of repeated vertices, and the extra memory 32-bit indices "
               "would take.", b)


for i, f in enumerate((fig1, fig2, fig3, fig4, fig5, fig6), 1):
    write(f"l619_fig{i}.svg", f())
