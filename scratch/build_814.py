#!/usr/bin/env python3
"""Assemble docs/lessons/08-14-scene-queries.html.

Same pipeline as build_71.py through build_813.py. Prose from
scratch/l814_body_{a..f}.html, figures from scratch/figs_814.py, and every code
listing PINNED at writing time (LISTING_SOURCE). §17's project tree was generated
once by scratch/gen_l814_tree.py and is already inside l814_body_f.html.

§12's snippets are cut HERE, from the pins, by their first and last lines
(SNIPPETS), so that a quoted passage cannot differ from the listing it quotes. A
marker that does not match exactly once stops the build.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_814.log, the canonical run, with
three exceptions measured beside it and told as such: the point cast's first draft
is a control inside the harness; the 16.7 casts a move without the plane test came
from a build with that line removed; and the glTF's size is the file's.
"""
import os
import re

OUT = "docs/lessons/08-14-scene-queries.html"

FIGURES = {
    "FIG_THREE": ("l814_fig1.svg", "1",
        "<strong>Three questions, and the three steps that answer all of them.</strong> A ray asks for the first "
        "thing along a line; a shapecast for how far a shape can go; an overlap for what a shape is touching now. "
        "Each asks the broadphase which bodies could matter, asks the geometry which of them do, and keeps the "
        "nearest."),
    "FIG_SLAB": ("l814_fig2.svg", "2",
        "<strong>A ray is in a box while it is between every pair of planes at once.</strong> Left: two rays from "
        "the origin and a box from (2,&nbsp;1) to (5,&nbsp;3). Right: the interval of <code>t</code> each spends "
        "between each pair. The upper ray's intervals share 0.3125 to 0.625; the lower one's share nothing."),
    "FIG_TRIANGLE": ("l814_fig3.svg", "3",
        "<strong>Seen along the ray, the ray is one pixel.</strong> Left: the worked example, sheared so that the ray "
        "is the origin; the three edge functions are twice the areas of the three coloured triangles. Middle: two "
        "neighbours evaluate their shared edge from the same two points and get exact opposites. Right: rays that "
        "escaped a closed ball."),
    "FIG_WALK": ("l814_fig4.svg", "4",
        "<strong>The walk may stop when the best hit is behind the wall it is about to cross.</strong> Left: a ray's "
        "thirteen cells in order. The beam's box is in the third, the beam itself in the ninth, and the ball in the "
        "sixth. Right: the cost of a ray against the size of a cell, lowest where <code>auto_cell_size</code> puts it."),
    "FIG_BILL": ("l814_fig5.svg", "5",
        "<strong>Flat in the size of the scene, if the grid is up to date.</strong> Left: 8.13's corridor on log axes, "
        "testing every body (red) and asking the grid (green). Middle: a grid built before the step files a body where "
        "it used to be. Right: how often a ray aimed straight at a moving ball misses it."),
    "FIG_TREE": ("l814_fig6.svg", "6",
        "<strong>Cut where the triangles are not.</strong> Left: eight triangles, cut through the gap and at the "
        "median, each priced by the chance that a ray enters each side. Right: a ray through four meshes, three "
        "structures, log scale, with the time each took to build. The grid holds its own until there is detail in "
        "several places."),
    "FIG_SEAM": ("l814_fig7.svg", "7",
        "<strong>A flat floor that stops things.</strong> Left: a crate resting 4.5&nbsp;mm into the floor, its front "
        "2&nbsp;mm onto the next triangle; out of that triangle alone, back is shorter than up. Right: forty crates, "
        "with the narrow phase believed and with its normals clamped. Without the weld the clamp does nothing, to the "
        "last digit."),
    "FIG_WEDGE": ("l814_fig8.svg", "8",
        "<strong>Which way can a surface push?</strong> Looking along an edge: blue is the triangle asked about, amber "
        "its neighbour, and the green wedge everything a body outside the surface could feel. It is open at a ridge, "
        "closed to one direction at a flat seam and in a hollow, and unlimited where the sheet ends."),
    "FIG_SHEET": ("l814_fig9.svg", "9",
        "<strong>A triangle has two sides and no thickness.</strong> Left: the shortest way out of one turns over as the "
        "crate's centre crosses it; a one-sided triangle pushes only toward its front. Right: the share of thrown balls "
        "that pass between two steps, on the curve <code>1&nbsp;−&nbsp;r/(v·h)</code>."),
}

LISTING_META = {
    "engine/include/engine/math/ray.hpp":            ("new", "new"),
    "engine/include/engine/phys/raycast.hpp":        ("new", "new"),
    "engine/src/phys/raycast.cpp":                   ("new", "new"),
    "engine/include/engine/phys/triangle.hpp":       ("new", "new"),
    "engine/src/phys/triangle.cpp":                  ("new", "new"),
    "engine/include/engine/phys/mesh_collider.hpp":  ("new", "new"),
    "engine/src/phys/mesh_collider.cpp":             ("new", "new"),
    "engine/include/engine/phys/query.hpp":          ("new", "new"),
    "engine/src/phys/query.cpp":                     ("new", "new"),
    "engine/include/engine/phys/broadphase.hpp":     ("modified", "modified"),
    "engine/src/phys/broadphase.cpp":                ("modified", "modified"),
    "engine/include/engine/phys/character.hpp":      ("modified", "modified"),
    "engine/src/phys/character.cpp":                 ("modified", "modified"),
    "engine/include/engine/engine.hpp":              ("modified", "modified"),
    "engine/CMakeLists.txt":                         ("modified", "modified"),
    "demos/queries/main.cpp":                        ("new", "new"),
    "demos/CMakeLists.txt":                          ("modified", "modified"),
    "scratch/make_level.py":                         ("new", "new"),
    "scratch/verify_814.cpp":                        ("new", "new"),
    "scratch/build_verify_814.sh":                   ("new", "new"),
}

LISTING_LANG = {
    "scratch/build_verify_814.sh": ("bash", "shell"),
    "scratch/make_level.py": ("python", "Python"),
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "demos/CMakeLists.txt": ("cmake", "CMake"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "box": ("engine/include/engine/math/ray.hpp", "ray_hits_box",
            "[[nodiscard]] inline bool ray_hits_box(const slab_ray& r, const aabb& box, float t_max, float& t_enter)",
            "    return enter <= exit;"),
    "ball": ("engine/src/phys/raycast.cpp", "enter_ball",
             "[[nodiscard]] entry enter_ball(vec3 m, vec3 d, float radius, float& t)", "    return entry::enters;"),
    "tri": ("engine/src/phys/raycast.cpp", "raycast against a triangle",
            "    // 2.2's edge functions, with the pixel at the origin. Each is twice the",
            "    if (!(t >= 0.0f && t <= t_max)) { return out; }"),
    "walk": ("engine/include/engine/phys/broadphase.hpp", "uniform_grid::walk",
             "        std::int32_t last[3] = {cell[0], cell[1], cell[2]};",
             "            if (cell[axis] < all.lo[axis] || cell[axis] > all.hi[axis]) { break; }"),
    "link": ("engine/src/phys/mesh_collider.cpp", "link_neighbours",
             "        const side& x = sides[i];",
             "            ++report.shared_edges;"),
    "sah": ("engine/src/phys/mesh_collider.cpp", "build_tree, one axis",
            "                    float cost_right[k_bins] = {};",
            "                        if (cost < best) { best = cost; best_axis = axis; best_bin = b; }"),
    "down": ("engine/src/phys/mesh_collider.cpp", "mesh_collider::walk",
             "    while (top > 0)", "        else if (in1) { stack[top++] = {n.first + 1, t1}; }"),
    "clamp": ("engine/src/phys/mesh_collider.cpp", "clamp_normal",
              "    const std::uint32_t other = m.neighbour[edge];",
              "    return limit > 0.0f ? across : m.normal;"),
    "world": ("engine/src/phys/query.cpp", "raycast against the world",
              "    if (filter.meshes)", "            (void)w.grid->walk(r, limit, visit, &local.grid);"),
    "sweep": ("engine/src/phys/character.cpp", "sweep",
              "    const solid_only rule{w, cfg};",
              "    const query_hit hit = shapecast(w.as_query(), as_convex(here), d, cc, qf, &stats);"),
    "load": ("demos/queries/main.cpp", "load_level",
             "        std::vector<vec3> vertices;",
             "        report_ = level_.build(vertices, std::span<const std::uint32_t>{indices});"),
}


def _pin(path):
    return "scratch/l814_" + path.replace("/", "_")


LISTING_SOURCE = {path: _pin(path) for path in LISTING_META}


def esc(text):
    return (text.replace("&", "&amp;")
                .replace("<", "&lt;")
                .replace(">", "&gt;")
                .replace('"', "&quot;")
                .replace("'", "&#x27;"))


def listing(path):
    with open(LISTING_SOURCE[path]) as fh:
        body = fh.read()
    tag, word = LISTING_META[path]
    lang, label = LISTING_LANG.get(path, ("cpp", "C++"))
    return (
        '  <figure class="listing">\n'
        '    <figcaption>\n'
        f'      <span class="path">{path}</span>\n'
        f'      <span class="tag {tag}">{word}</span>\n'
        f'      <span class="lang" data-lang="{lang}">{label}</span>\n'
        '    </figcaption>\n'
        f'    <pre><code class="lang-{lang}">{esc(body)}</code></pre>\n'
        '  </figure>\n'
    )


def snippet(name):
    path, label, first, last = SNIPPETS[name]
    with open(LISTING_SOURCE[path]) as fh:
        lines = fh.read().split("\n")
    starts = [i for i, ln in enumerate(lines) if ln == first]
    if not starts:
        raise SystemExit(f"snippet {name}: first line not found in {path}")
    a = starts[0]
    try:
        b = lines.index(last, a)
    except ValueError:
        raise SystemExit(f"snippet {name}: last line not found in {path}") from None
    cut = lines[a:b + 1]
    indent = min(len(ln) - len(ln.lstrip()) for ln in cut if ln.strip())
    body = "\n".join(ln[indent:] for ln in cut)
    return (
        '  <div class="listing">\n'
        f'    <figcaption><span class="path">{path} — {label}</span>\n'
        '      <span class="lang" data-lang="cpp">C++</span></figcaption>\n'
        f'<pre><code class="lang-cpp">{esc(body)}</code></pre>\n'
        '  </div>'
    )


def figure(key):
    name, num, caption = FIGURES[key]
    with open(f"scratch/{name}") as fh:
        svg = fh.read().rstrip()
    svg = "\n".join("    " + ln if ln.strip() else ln for ln in svg.split("\n"))
    return (
        '  <figure class="dia bleed">\n'
        f'{svg}\n'
        '    <figcaption>\n'
        f'      <span class="fignum">Figure {num}.</span>\n'
        f'      {caption}\n'
        '    </figcaption>\n'
        '  </figure>\n'
    )


DESCRIPTION = (
    "A game asks its world three things: what is along this line, how far can this shape go, what is touching this "
    "volume. This lesson answers them through 8.8's uniform grid, so that 8.13's character costs 3.6 microseconds a "
    "move among ten boxes or ten thousand, and then lets the world be a triangle mesh from Blender. A ray against a "
    "triangle is a one-pixel rasterizer, which is why no ray slips between two of them; the usual test lets through one "
    "in twelve aimed at an edge. A tree cut by surface area holds the level, measured against the grid on four meshes. "
    "Frictionless crates trip over the seams of a flat floor, 21 of 40, because the narrow phase sees one triangle at a "
    "time; clamping each contact normal to the wedge its neighbours allow cures it, and does nothing unless the "
    "exporter's split vertices are welded first. Ships math/ray.hpp, phys/raycast.hpp, triangle.hpp, mesh_collider.hpp "
    "and query.hpp, a walkable courtyard, and 90 checks. Module 8 is complete.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>8.14 — Scene Queries and a Static Mesh Collider · Build a Professional 3D Game Engine</title>
<meta name="description" content="@@DESCRIPTION@@">

<!-- SHARED-CSS:BEGIN -->
<!-- The shared course stylesheet, linked rather than inlined. Single source of
     truth: docs/shared/course.css. Edit that file; this page carries no copy.
     Still no build step - the link resolves straight off the filesystem, so this
     page opens by double-clicking, offline. -->
<link rel="stylesheet" href="../shared/course.css">
<!-- SHARED-CSS:END -->

<!-- KaTeX (optional). If unreachable the raw TeX remains readable, and every
     equation is also stated in prose + .eq-plain, so nothing is lost. -->
<link rel="stylesheet"
      href="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.css"
      integrity="sha384-nB0miv6/jRmo5UMMR1wu3Gz6NLsoTkbqJghGIsx//Rlm+ZU03BU6SQNC66uf4l5+"
      crossorigin="anonymous">
</head>
<body>

<header class="masthead">
  <div class="masthead-inner">
    <a class="course" href="../index.html">Build a Professional 3D Game Engine</a>
    <span class="spacer"></span>
    <a href="../index.html">Contents</a>
    <a href="../conventions.html">Conventions</a>
    <a href="../math-toolbox.html">Math Toolbox</a>
    <button class="theme-toggle" id="theme-toggle" type="button" aria-label="Toggle colour theme">Theme</button>
  </div>
</header>

<div class="wrap">

"""

TAIL = """
  <nav class="lesson-nav" aria-label="Lesson navigation (bottom)">
    <a class="prev-l" href="08-13-character-controller.html">
      <span class="dir">← Previous</span>
      <span class="ttl">8.13 — A Character Controller</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.1 — Hardening the Build (not yet written)</span>
    </a>
  </nav>

</div>

<!-- SHARED-SCRIPT:BEGIN -->
<!-- The shared page script (theme toggle, TOC scrollspy, syntax highlighter),
     linked rather than inlined. Single source of truth: docs/shared/course.js.
     A plain classic script at end of body, so it runs exactly where the inline
     copy used to: after the DOM is parsed, before KaTeX's deferred render. -->
<script src="../shared/course.js"></script>
<script defer
        src="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.js"
        integrity="sha384-7zkQWkzuo3B5mTepMUcHkMB5jZaolc2xDwL6VFqjFALcbeS9Ggm/Yr2r3Dy4lfFg"
        crossorigin="anonymous"></script>
<script defer
        src="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/contrib/auto-render.min.js"
        integrity="sha384-43gviWU0YVjaDtb/GhzOouOXtZMP/7XUzwPTstBeZFe/+rCMvRwr4yROQP43s0Xk"
        crossorigin="anonymous"
        onload="renderMathInElement(document.body, {
          delimiters: [
            {left: '\\\\[', right: '\\\\]', display: true},
            {left: '\\\\(', right: '\\\\)', display: false}
          ],
          throwOnError: false
        });"></script>
<!-- SHARED-SCRIPT:END -->
</body>
</html>
"""


def main():
    parts = []
    for name in ("a", "b", "c", "d", "e", "f"):
        with open(f"scratch/l814_body_{name}.html") as fh:
            parts.append(fh.read())

    page = HEAD.replace("@@DESCRIPTION@@", DESCRIPTION) + "\n".join(parts) + TAIL

    for key in FIGURES:
        page = page.replace(f"@@{key}@@", figure(key))
    page = re.sub(r"@@SNIP:([a-z]+)@@", lambda m: snippet(m.group(1)), page)
    page = re.sub(r"@@LISTING:([^@]+)@@", lambda m: listing(m.group(1)), page)

    left = re.findall(r"@@[A-Z0-9_:./-]+@@", page)
    if left:
        raise SystemExit(f"unsubstituted placeholders: {sorted(set(left))}")

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w") as fh:
        fh.write(page)
    print(f"wrote {OUT}  ({len(page.encode('utf-8')):,} bytes, {page.count(chr(10)):,} lines)")


if __name__ == "__main__":
    main()
