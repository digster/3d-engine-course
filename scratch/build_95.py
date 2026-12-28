#!/usr/bin/env python3
"""Assemble docs/lessons/09-05-renderer-assembled.html.

Same pipeline as build_94.py: prose from scratch/l95_body_{a,b,c}.html, figures from
scratch/figs_95.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_95.log (Mesa's lavapipe on four hardware threads
of an x86-64 virtual machine: there is no graphics card in it), with these exceptions: the memory
and the crash of 120 frames nobody waits for (S6), and the picture that stood still at the fifth
lamp (S9), are from the engine as it was before each was fixed, tried once. The solid angle and
the panes' depths are worked by hand from the demo's own numbers.
"""
import os
import re

OUT = "docs/lessons/09-05-renderer-assembled.html"

HOURS = "13"
CHECKS = "13"

FIGURES = {
    "FIG_FRAME": ("l95_fig1.svg", "1",
        "<strong>One frame.</strong> The sun and its shadows, a lamp in a lantern, a spotlight that goes round, a sky that lights "
        "what is in shade, metal, glass, a skinned figure, a thousand sparks, bloom, four samples in every pixel, and text."),
    "FIG_FLOW": ("l95_fig2.svg", "2",
        "<strong>From an entity to a pixel.</strong> Blue is ours, amber is on the card. Nothing on the right knows what an "
        "entity is, and nothing on the left knows what a pass is."),
    "FIG_POINTER": ("l95_fig3.svg", "3",
        "<strong>The pointer that moved.</strong> Blue arrows are pointers that a draw item keeps until the end of the frame. "
        "Red ones point to memory that has been given back."),
    "FIG_ORDER": ("l95_fig4.svg", "4",
        "<strong>Inside the scene pass.</strong> The two darker steps write depth. The others only ask."),
    "FIG_GRAPH": ("l95_fig5.svg", "5",
        "<strong>The frame, as thirty-one passes.</strong> Each box is one. What feeds the scene may run in any order."),
    "FIG_WITHOUT": ("l95_fig6.svg", "6",
        "<strong>The same frame, seven times, each without one thing.</strong>"),
    "FIG_RECORDED": ("l95_fig7.svg", "7",
        "<strong>Recorded, and run.</strong> What is left of the line happens first, all of it. The copies are only written "
        "down there."),
    "FIG_WRONG": ("l95_fig8.svg", "8",
        "<strong>Which one is right?</strong> Four engines, four pictures. Compare them with each other before you go back to "
        "Figure 1."),
}

LISTING_META = {
    "engine/include/engine/gfx/world_renderer.hpp": ("new", "new"),
    "engine/src/gfx/world_renderer.cpp": ("new", "new"),
    "engine/include/engine/gfx/gpu_assets.hpp": ("new", "new"),
    "engine/src/gfx/gpu_assets.cpp": ("new", "new"),
    "engine/include/engine/gfx/gpu_skybox.hpp": ("new", "new"),
    "engine/src/gfx/gpu_skybox.cpp": ("new", "new"),
    "engine/include/engine/gfx/cascade.hpp": ("modified", "modified"),
    "engine/src/gfx/cascade.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_shadow.hpp": ("modified", "modified"),
    "engine/src/gfx/gpu_shadow.cpp": ("modified", "modified"),
    "engine/src/gfx/gpu_texture.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_particles.hpp": ("modified", "modified"),
    "engine/src/gfx/gpu_particles.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/light.hpp": ("modified", "modified"),
    "engine/src/gfx/shadow.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/renderable.hpp": ("modified", "modified"),
    "engine/src/gfx/renderable.cpp": ("modified", "modified"),
    "engine/include/engine/asset/asset_store.hpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("new", "new"),
    "demos/CMakeLists.txt": ("modified", "modified"),
    "tests/gpu/renderer.cpp": ("new", "new"),
    "tests/unit/check.hpp": ("modified", "modified"),
    "tests/unit/main.cpp": ("modified", "modified"),
    "tests/unit/assets.cpp": ("modified", "modified"),
    "tests/unit/gfx.cpp": ("modified", "modified"),
    "tests/golden/compare.cpp": ("modified", "modified"),
    "tests/golden/run.cmake": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    ".github/scripts/run-gpu.sh": ("modified", "modified"),
    "scratch/verify_95.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "demos/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "tests/golden/run.cmake": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_95.py": ("python", "Python"),
    ".github/scripts/run-gpu.sh": ("bash", "bash"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "ask": ("engine/src/gfx/gpu_assets.cpp", "gpu_assets::mesh", "    mesh_slot& s = slot_of(meshes_, h.index());", "    ++uploads_;"),
    "lamp": ("engine/src/gfx/world_renderer.cpp", "gather, the lamps",
             "    // A lamp hangs in its entity's own space: put it where the entity is, and turn it with it.", "    });"),
    "sort": ("engine/src/gfx/world_renderer.cpp", "choose, the glass",
             "    // Furthest first (6.11). Stable, so that two panes at one distance do not take turns.",
             "    for (const auto& [depth, i] : by_depth) { glass.push_back(items[static_cast<std::size_t>(i)]); }"),
    "resolve": ("engine/src/gfx/world_renderer.cpp", "declare, the scene", "    scene_colour = graph.create(\"scene\", colour);", "    }"),
    "casters": ("engine/src/gfx/world_renderer.cpp", "fit_shadows, for each map",
                "        // Glass casts no shadow here. What the light cannot see casts none either, and the", "        }"),
    "first": ("engine/src/gfx/world_renderer.cpp", "what the renderer is made of",
              "    // ---- What lives as long as the renderer. Members are destroyed from the last to the first, so", "    gpu_scene_renderer surfaces;"),
    "end": ("engine/src/gfx/world_renderer.cpp", "and how it ends", "world_renderer::state::~state()", "}"),
    "staging": ("engine/src/gfx/gpu_texture.cpp", "create_cube",
                "            SDL_GPUTextureTransferInfo source{};", "            source.rows_per_layer = n;"),
    "glasstest": ("tests/gpu/renderer.cpp", "one of nineteen", "TEST(gpu, a_lamp_shines_through_its_own_glass)", "}"),
    "walk": ("demos/world/main.cpp", "walk", "    void walk()", "    }"),
}


def _pin(path):
    return "scratch/l95_" + path.replace("/", "_")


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
    "Module 6 in one frame, drawn by one object: give it a registry and it draws the world. What is on the graphics card, kept by "
    "handle and generation; culling, batching and the one order in which solids, sky, glass and sparks can share a pass; "
    "31 passes declared to the frame graph; and who dies first. Then the bugs that only assembling finds: a vector that "
    "moved its meshes, a sun that shone twice, and a cube map whose six sides had been the same one for twenty lessons, because "
    "a copy is recorded and not run. Nineteen tests that draw small pictures without a screen, and why skipped is not passed. "
    "13 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.5 — The Renderer, Assembled · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-04-job-system.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.4 — A Job System</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="09-06-profiling.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.6 — CPU and GPU Profiling: Case Studies</span>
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
        with open(f"scratch/l95_body_{name}.html") as fh:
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
