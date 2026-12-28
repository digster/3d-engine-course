#!/usr/bin/env python3
"""Assemble docs/lessons/09-06-profiling.html.

Same pipeline as build_95.py: prose from scratch/l96_body_{a,b,c}.html, figures from
scratch/figs_96.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_96.log (four hardware threads of an x86-64
virtual machine, Mesa's lavapipe for a card), with these exceptions, each measured with the engine
as it was before a fix: the viewer's draw stage with denormals (18.7 ms) and post with `measure` in it
(4.7); the frame with 4,000 things and a draw for each caster (237 ms) and the crash with 20,000;
`choose` before grouping (3.1 ms) and its share of the samples; and a start of `world` (exercise 2).
Figure 2 is from the last recording before `measure` was moved.
"""
import os
import re

OUT = "docs/lessons/09-06-profiling.html"

HOURS = "7"
CHECKS = "16"

FIGURES = {
    "FIG_WITNESSES": ("l96_fig1.svg", "1",
        "<strong>Four witnesses.</strong> The same six hundred microseconds, as each of the first three would tell them."),
    "FIG_TIMELINE": ("l96_fig2.svg", "2",
        "<strong>A frame of the viewer, as it was recorded.</strong> Four threads, 18.9 milliseconds. Where all four lanes are "
        "white, somebody is doing something that nobody has given a name."),
    "FIG_REGISTER": ("l96_fig3.svg", "3",
        "<strong>Four divisions for the price of one, unless.</strong> The values are from a debugger, at the instruction itself."),
    "FIG_BILL": ("l96_fig4.svg", "4",
        "<strong>The bill.</strong> Above, a whole frame. Below, the sun's shadows alone, in five experiments and after the fix "
        "of §6."),
    "FIG_GROUPS": ("l96_fig5.svg", "5",
        "<strong>Sorted, and grouped.</strong> Both put equal things side by side. Only one of them answers a question that nobody "
        "asked."),
    "FIG_STEPS": ("l96_fig6.svg", "6",
        "<strong>Smaller steps, or more sweeps.</strong> Which line is higher depends on where you stand. Our engine stands at "
        "the far left."),
}

LISTING_META = {
    "engine/include/engine/core/timeline.hpp": ("new", "new"),
    "engine/src/core/timeline.cpp": ("new", "new"),
    "engine/include/engine/core/denormals.hpp": ("new", "new"),
    "engine/src/core/denormals.cpp": ("new", "new"),
    "engine/include/engine/platform/platform.hpp": ("modified", "modified"),
    "engine/src/platform/platform.cpp": ("modified", "modified"),
    "engine/src/platform/app.cpp": ("modified", "modified"),
    "engine/src/core/jobs.cpp": ("modified", "modified"),
    "engine/src/audio/mixer.cpp": ("modified", "modified"),
    "engine/src/gfx/soft_renderer.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/frame_graph.hpp": ("modified", "modified"),
    "engine/src/gfx/frame_graph.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_shadow.hpp": ("modified", "modified"),
    "engine/src/gfx/gpu_shadow.cpp": ("modified", "modified"),
    "engine/src/gfx/instancing.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/world_renderer.hpp": ("modified", "modified"),
    "engine/src/gfx/world_renderer.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "demos/gltf_view/main.cpp": ("modified", "modified"),
    "tests/unit/core.cpp": ("modified", "modified"),
    "tests/unit/threads.cpp": ("modified", "modified"),
    "tests/unit/gfx.cpp": ("modified", "modified"),
    "tests/unit/phys.cpp": ("modified", "modified"),
    "tests/unit/main.cpp": ("modified", "modified"),
    "tests/gpu/renderer.cpp": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "scratch/verify_96.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_96.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "write": ("engine/src/core/timeline.cpp", "the end of write", "    const std::size_t i = b.ready.load(std::memory_order_relaxed);", "    b.ready.store(i + 1, std::memory_order_release);"),
    "flush": ("engine/src/core/denormals.cpp", "flush_denormals", "void flush_denormals()", "}"),
    "roundtrip": ("engine/src/gfx/frame_graph.cpp", "execute_one_by_one",
                  "    // Submit, and wait until the card has done it. That it takes a while to say so is measured", "    };"),
    "casters": ("engine/src/gfx/world_renderer.cpp", "fit_shadows, for each map",
                "        for (const int index : by_mesh)", "        }"),
}


def _pin(path):
    return "scratch/l96_" + path.replace("/", "_")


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
    "A timeline that shows what every thread did when, at 66 nanoseconds a zone, for every program with one flag; a sampler that "
    "names one instruction; and a graphics card timed through an interface that has no clock. Then four cases from our own "
    "engine: a thread that runs at two speeds because the renderer divides an old pointer in every pixel; 219 shadow draws that do not matter, "
    "until there are twelve thousand and the frame halves; a sort that nobody needed; and smaller physics "
    "steps, which are worth it only for those who can pay. 16 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.6 — CPU and GPU Profiling: Case Studies · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-05-renderer-assembled.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.5 — The Renderer, Assembled</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="09-07-allocators.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.7 — Custom Allocators: Arena and Pool</span>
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
        with open(f"scratch/l96_body_{name}.html") as fh:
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
