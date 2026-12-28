#!/usr/bin/env python3
"""Assemble docs/lessons/09-11-gizmos.html.

Same pipeline as build_910.py: prose from scratch/l911_body_{a,b,c}.html, figures from
scratch/figs_911.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_911.log (GCC 13.3 on four hardware threads of an x86-64
virtual machine, lavapipe). Figure 1 is `world --edit` on lavapipe; Figure 4 reads the log.
"""
import os
import re

OUT = "docs/lessons/09-11-gizmos.html"

HOURS = "9"
CHECKS = "7"

FIGURES = {
    "FIG_HANDLES": ("l911_fig1.svg", "1",
        "<strong>Three kinds of handles.</strong> What the mouse holds is yellow. The box shows what is selected."),
    "FIG_RAY": ("l911_fig2.svg", "2",
        "<strong>A pixel is a ray.</strong> The nearest triangle wins. A box is only a quick way to say no."),
    "FIG_NEAREST": ("l911_fig3.svg", "3",
        "<strong>Where on the arrow is the mouse?</strong> The shortest piece between the two lines is at right angles to both."),
    "FIG_STEEP": ("l911_fig4.svg", "4",
        "<strong>How far a thing jumps for one pixel of the mouse</strong>, by the angle under which its arrow is seen. The dot is the eye, and 1.0 would be “as far as the mouse”."),
    "FIG_QUAD": ("l911_fig5.svg", "5",
        "<strong>A line is a rectangle.</strong> The numbers are those of <code>SV_VertexID</code>."),
}

LISTING_META = {
    "engine/include/engine/gfx/lens.hpp": ("new", "new"),
    "engine/include/engine/ui/gizmo.hpp": ("new", "new"),
    "engine/src/ui/gizmo.cpp": ("new", "new"),
    "engine/include/engine/ui/pick.hpp": ("new", "new"),
    "engine/src/ui/pick.cpp": ("new", "new"),
    "engine/include/engine/ui/world_hands.hpp": ("new", "new"),
    "engine/src/ui/world_hands.cpp": ("new", "new"),
    "shaders/lines.vert.hlsl": ("new", "new"),
    "shaders/lines.frag.hlsl": ("new", "new"),
    "engine/include/engine/gfx/gpu_lines.hpp": ("new", "new"),
    "engine/src/gfx/gpu_lines.cpp": ("new", "new"),
    "engine/include/engine/gfx/debug_lines.hpp": ("modified", "modified"),
    "engine/src/gfx/debug_lines.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/world_renderer.hpp": ("modified", "modified"),
    "engine/src/gfx/world_renderer.cpp": ("modified", "modified"),
    "engine/include/engine/math/transform.hpp": ("modified", "modified"),
    "engine/include/engine/ui/world_editor.hpp": ("modified", "modified"),
    "engine/src/ui/world_editor.cpp": ("modified", "modified"),
    "engine/src/ui/edit_session.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "tests/unit/gizmo.cpp": ("new", "new"),
    "tests/gpu/renderer.cpp": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "scratch/verify_911.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "shaders/lines.vert.hlsl": ("hlsl", "HLSL"),
    "shaders/lines.frag.hlsl": ("hlsl", "HLSL"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_911.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "pick": ("engine/src/ui/pick.cpp", "pick", "        // Not the mesh into the world, but the ray into the mesh: one ray against thousands of", "        if (!ray_hits_box(slab_ray(local), box.of(what.mesh), best.t, enter)) { return; }"),
    "pull": ("engine/src/ui/gizmo.cpp", "gizmo::pull, for an arrow", "        vec3 by = where - point_;", "        }"),
    "decimals": ("engine/src/ui/gizmo.cpp", "rounding for people", "/// The float nearest to `x` with so many decimals: 1.913, and not 1.9130001. By dividing, and in", "[[nodiscard]] float tidy(float x, float pixel) { return to_decimals(x, std::pow(10.0, -std::floor(std::log10(static_cast<double>(pixel))))); }"),
    "turn": ("engine/src/ui/gizmo.cpp", "gizmo::measure, for a ring", "    // Round a ring. Seen from the front, by the angle at which the mouse stands in its plane.", "    amount = n.along_line / start_.size;"),
    "quad": ("shaders/lines.vert.hlsl", "six corners", "    // The two triangles 0 1 2 and 3 4 5: which end, and which side. One pixel more all round,", "    const float2 at = lerp(s, t, end) + along * (end > 0.5f ? 0.5f : -0.5f) * input.pixels + across * side * reach;"),
    "hand": ("tests/unit/gizmo.cpp", "an_arrow_moves_along_itself_and_follows_the_mouse", "        gizmo g;", "            CHECK_NEAR(length(pixel_of(view, now + (grip - start)) - to), 0.0f, 3.0f);   // under the mouse, to three pixels"),
}


def _pin(path):
    return "scratch/l911_" + path.replace("/", "_")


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
    lang, word = LISTING_LANG.get(path, ("cpp", "C++"))
    return (
        '  <div class="listing">\n'
        f'    <figcaption><span class="path">{path} — {label}</span>\n'
        f'      <span class="lang" data-lang="{lang}">{word}</span></figcaption>\n'
        f'<pre><code class="lang-{lang}">{esc(body)}</code></pre>\n'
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
    "Click on the lantern in the picture and pull it by its arrow. A mouse has two numbers and a place has three, so each handle asks a smaller question: "
    "how far along this arrow, how much round this ring. The nearest points of two lines from two right angles, picking by carrying the ray into the mesh, "
    "handles of the same size everywhere, lines as rectangles made in a vertex shader, and tests with a hand played by a computer. 7 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.11 — Transform Gizmos · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-10-editor.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.10 — The Editor: Hierarchy and Inspector</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.12 — Packaging and Distribution (not yet written)</span>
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
    for name in ("a", "b", "c"):
        with open(f"scratch/l911_body_{name}.html") as fh:
            parts.append(fh.read())

    page = HEAD.replace("@@DESCRIPTION@@", DESCRIPTION) + "\n".join(parts) + TAIL

    for key in FIGURES:
        page = page.replace(f"@@{key}@@", figure(key))
    page = page.replace("@@LISTINGS@@\n", "\n".join(listing(p) for p in LISTING_META))
    page = page.replace("@@HOURS@@", HOURS).replace("@@CHECKS@@", CHECKS)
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
