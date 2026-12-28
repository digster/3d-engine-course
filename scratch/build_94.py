#!/usr/bin/env python3
"""Assemble docs/lessons/09-04-job-system.html.

Same pipeline as build_93.py: prose from scratch/l94_body_{a,b,c}.html, figures from
scratch/figs_94.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_94.log (GCC 13.3, four hardware threads of an
x86-64 virtual machine), with these exceptions: the grain table in it is from the one of three
runs whose single thread was fastest, for the reason in the harness's STARTS; "with sky and
draw shared" adds the four-thread times of those to the one-thread time of post; the 25 us of the
first version was measured once, before the version that rings only when it is worth it; and the
4.5-times speed-up of the pitfalls is what --bands said when it started its program once.
"""
import os
import re

OUT = "docs/lessons/09-04-job-system.html"

HOURS = "6"
CHECKS = "12"

FIGURES = {
    "FIG_LIFE": ("l94_fig3.svg", "1",
        "<strong>The life of a loop.</strong> Read it from left to right. The numbers are the pieces, in the order they were "
        "taken; who gets which is an accident."),
    "FIG_WHO": ("l94_fig1.svg", "2",
        "<strong>Who drew what, when.</strong> Measured, 960 × 540, 3,848 triangles. The grey line is when the picture was "
        "ready."),
    "FIG_GRAIN": ("l94_fig4.svg", "3",
        "<strong>How fine to cut.</strong> The same four million sums each time, on four threads. Below the dashed line one "
        "thread is faster."),
    "FIG_AMDAHL": ("l94_fig5.svg", "4",
        "<strong>A frame, shared out one stage at a time.</strong> Grey is work for one thread."),
    "FIG_SAME": ("l94_fig2.svg", "5",
        "<strong>The picture does not say who drew it.</strong> <code>gltf_view --show-threads</code> twice, and once without."),
}

LISTING_META = {
    "engine/include/engine/core/jobs.hpp": ("new", "new"),
    "engine/src/core/jobs.cpp": ("new", "new"),
    "engine/include/engine/gfx/raster.hpp": ("modified", "modified"),
    "engine/src/gfx/raster.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/soft_renderer.hpp": ("modified", "modified"),
    "engine/src/gfx/soft_renderer.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/cubemap.hpp": ("modified", "modified"),
    "engine/src/gfx/cubemap.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/bloom.hpp": ("modified", "modified"),
    "engine/src/gfx/bloom.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/hdr.hpp": ("modified", "modified"),
    "engine/src/gfx/hdr.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "demos/gltf_view/main.cpp": ("modified", "modified"),
    "engine/include/engine/platform/app.hpp": ("modified", "modified"),
    "engine/src/platform/app.cpp": ("modified", "modified"),
    "tests/teardown.cpp": ("new", "new"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/unit/threads.cpp": ("modified", "modified"),
    "tests/unit/raster.cpp": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "scratch/verify_94.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_94.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "piece": ("engine/src/core/jobs.cpp", "loop::one_piece", "    bool one_piece()", "    }"),
    "finish": ("engine/src/core/jobs.cpp", "the end of parallel_for",
               "    // Every piece has been taken. Not every piece has been FINISHED, and somebody may still be",
               "    st_->done.wait(hold, [&] { return l.inside == 0; });"),
    "idle": ("engine/src/core/jobs.cpp", "a worker with nothing to do", "            // Nothing. Look for a little while, and then sleep.", "            --asleep;"),
    "ring": ("engine/src/core/jobs.cpp", "whom to wake", "    Uint64 before = SDL_GetTicksNS();", "    }"),
    "bands": ("engine/src/gfx/soft_renderer.cpp", "draw_triangles", "    if (jobs != nullptr && jobs->threads() > 1)", "    }"),
    "reduce": ("engine/include/engine/core/jobs.hpp", "parallel_reduce",
               "    [[nodiscard]] T parallel_reduce(std::size_t count, std::size_t grain, T start, const Body& body, const Join& join)", "    }"),
    "rows": ("engine/src/gfx/cubemap.cpp", "for_each_row", "void for_each_row(job_system* jobs, int size, const Body& body)", "}"),
}


def _pin(path):
    return "scratch/l94_" + path.replace("/", "_")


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
    "A job system in two hundred lines: loops cut into pieces that threads take by adding one to a counter, and jobs that "
    "nobody waits for. What a piece costs to hand out, what a thread costs to wake, and why the caller does one piece and "
    "looks at the clock before it wakes anybody. A rasterizer shared out by rows instead of triangles, so that no pixel "
    "needs a lock. The lantern's frame goes from 53 to 20 milliseconds on four threads and the environment bake from "
    "1.1 seconds to a third, every picture the same to the bit on 1 to 16 threads. And Amdahl's law, which said "
    "beforehand that it would be 2.7 times and not four. 12 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.4 — A Job System · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-03-multithreading.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.3 — Multithreading: Data Hazards and Safety Rules</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.5 — The Renderer, Assembled (not yet written)</span>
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
        with open(f"scratch/l94_body_{name}.html") as fh:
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
