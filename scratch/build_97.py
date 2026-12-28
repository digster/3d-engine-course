#!/usr/bin/env python3
"""Assemble docs/lessons/09-07-allocators.html.

Same pipeline as build_96.py: prose from scratch/l97_body_{a,b,c}.html, figures from
scratch/figs_97.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_97.log (GCC 13.3 and glibc 2.39 on four hardware
threads of an x86-64 virtual machine), with these exceptions, measured with the engine before and
after a change: the four rows of S6 (jobs before: 1,086 requests; the importer 3,757 and 550 us; the OBJ
loader both ways, since that change was not kept; batch_instances from verify_96.py --groups).
"""
import os
import re

OUT = "docs/lessons/09-07-allocators.html"

HOURS = "6"
CHECKS = "14"

FIGURES = {
    "FIG_COST": ("l97_fig1.svg", "1",
        "<strong>What asking for memory costs</strong>, for 56 bytes. The last bar is without the handing over itself."),
    "FIG_ARENA": ("l97_fig2.svg", "2",
        "<strong>An arena is a block and a number.</strong> Sixty-four bytes of it. The arrow is all it knows."),
    "FIG_TREE": ("l97_fig3.svg", "3",
        "<strong>A hundred thousand nodes</strong>, made, visited, and given back."),
    "FIG_POOL": ("l97_fig4.svg", "4",
        "<strong>The list of free rooms is in the free rooms.</strong> A room that has just been left is the first to be used again."),
    "FIG_KEPT": ("l97_fig5.svg", "5",
        "<strong>What the heap cannot give back.</strong> A level of 47&nbsp;MB, and one small thing in a hundred that outlives it."),
}

LISTING_META = {
    "engine/include/engine/core/arena.hpp": ("new", "new"),
    "engine/src/core/arena.cpp": ("new", "new"),
    "engine/include/engine/core/block_pool.hpp": ("new", "new"),
    "engine/include/engine/core/poison.hpp": ("new", "new"),
    "engine/include/engine/core/jobs.hpp": ("modified", "modified"),
    "engine/src/core/jobs.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/instancing.hpp": ("modified", "modified"),
    "engine/src/gfx/instancing.cpp": ("modified", "modified"),
    "engine/src/gfx/world_renderer.cpp": ("modified", "modified"),
    "engine/src/anim/import.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "tests/unit/core.cpp": ("modified", "modified"),
    "tests/unit/threads.cpp": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "scratch/verify_97.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_97.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "allocate": ("engine/src/core/arena.cpp", "arena::allocate", "    std::size_t at = align_up(used_, align);", "    return p;"),
    "allocator": ("engine/include/engine/core/arena.hpp", "arena_allocator", "    [[nodiscard]] T* allocate(std::size_t n) { return static_cast<T*>(arena_->allocate(n * sizeof(T), alignof(T))); }", "    void deallocate(T*, std::size_t) {}"),
    "pool": ("engine/include/engine/core/block_pool.hpp", "destroy", "        std::destroy_at(p);", "        --living_;"),
    "submit": ("engine/include/engine/core/jobs.hpp", "submit", "        job* const j = new_job(group);", "        push_job(j);"),
}


def _pin(path):
    return "scratch/l97_" + path.replace("/", "_")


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
    "An arena and a block pool, built properly and then put to the test. A count shows that a frame of this engine asks for memory not "
    "even once, and a clock that malloc takes 6.7 nanoseconds, except when another thread gives back. Alignment derived bit by bit, "
    "an arena that sizes itself, the standard containers inside it, a free list that needs no memory. Four places to use them, one of them taken out "
    "again. And the real reason to have them: one small survivor in a hundred, and the heap keeps all 47 megabytes of a level that is gone. "
    "14 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.7 — Custom Allocators: Arena and Pool · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-06-profiling.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.6 — CPU and GPU Profiling: Case Studies</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.8 — Serialization and a Scene Format (not yet written)</span>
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
        with open(f"scratch/l97_body_{name}.html") as fh:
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
