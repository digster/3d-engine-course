#!/usr/bin/env python3
"""Assemble docs/lessons/09-01-hardening-the-build.html.

Same pipeline as build_619.py: prose from scratch/l91_body_{a,b,c}.html, figures from
scratch/figs_91.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins by
their first and last lines (SNIPPETS). Module 9 is appended, so the pins are the working
tree's files and there is no §17 carry.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_91.log, the canonical run (GCC 13.3 and
Clang 18.1, x86-64 Linux), with these exceptions, each a one-off and told as such: the
warning counts per flag in §5's table are GCC's over engine/ at cb4a009, before the
fixes; clang-tidy's seventeen likewise; MSVC's messages are from CI's build log of the
same commit; and the 42 demo pictures were compared with .github/scripts/run-demos.sh.
"""
import os
import re

OUT = "docs/lessons/09-01-hardening-the-build.html"

HOURS = "4"
CHECKS = "27"

FIGURES = {
    "FIG_NETS": ("l91_fig1.svg", "1",
        "<strong>Five nets, ten bugs.</strong> Each bug was compiled and run through each net by the harness. The number "
        "is the lesson that met the bug or warned about it. No column is full, two rows have a single green box, and the "
        "last row's is a test."),
    "FIG_THROW": ("l91_fig2.svg", "2",
        "<strong>The game throws, and the engine is in the way.</strong> Left: ordinary code. Middle: the engine without "
        "exceptions under a program that has a <code>catch</code>. Right: the whole program without them, which is what "
        "we build."),
    "FIG_COST": ("l91_fig3.svg", "3",
        "<strong>The two halves of the argument about cost.</strong> Left, on a logarithmic scale: a failure reported "
        "from the bottom of 1, 4 and 16 calls. Right: the engine's own objects, and two things they do."),
    "FIG_XUTILITY": ("l91_fig4.svg", "4",
        "<strong>A false zero.</strong> The warning was printed in every Windows build, and the counter was looking at "
        "the wrong file."),
}

LISTING_META = {
    "CMakeLists.txt": ("modified", "modified"),
    "cmake/BuildRules.cmake": ("new", "new"),
    "cmake/EngineHelpers.cmake": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "tests/CMakeLists.txt": ("new", "new"),
    "tests/build_rules/control.cpp": ("new", "new"),
    "tests/build_rules/throws.cpp": ("new", "new"),
    "tests/build_rules/casts_down.cpp": ("new", "new"),
    "tests/build_rules/shadows.cpp": ("new", "new"),
    "tests/build_rules/loses_digits.cpp": ("new", "new"),
    "tests/build_rules/indexes_past_the_end.cpp": ("new", "new"),
    ".clang-format": ("new", "new"),
    ".github/scripts/check-format.sh": ("new", "new"),
    ".github/workflows/ci.yml": ("modified", "modified"),
    "engine/src/gfx/cubemap.cpp": ("modified", "modified"),
    "engine/src/gfx/frame_graph.cpp": ("modified", "modified"),
    "engine/src/gfx/raster.cpp": ("modified", "modified"),
    "engine/src/gfx/soft_renderer.cpp": ("modified", "modified"),
    "engine/src/gfx/font.cpp": ("modified", "modified"),
    "engine/src/phys/solver.cpp": ("modified", "modified"),
    "engine/src/phys/raycast.cpp": ("modified", "modified"),
    "engine/src/phys/mesh_collider.cpp": ("modified", "modified"),
    "engine/src/audio/sound.cpp": ("modified", "modified"),
    "engine/src/core/actions.cpp": ("modified", "modified"),
    "engine/include/engine/core/profile.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/image.hpp": ("modified", "modified"),
    "scratch/verify_91.py": ("new", "new"),
}

LISTING_LANG = {
    "CMakeLists.txt": ("cmake", "CMake"),
    "cmake/BuildRules.cmake": ("cmake", "CMake"),
    "cmake/EngineHelpers.cmake": ("cmake", "CMake"),
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    ".clang-format": ("text", "YAML"),
    ".github/workflows/ci.yml": ("text", "YAML"),
    ".github/scripts/check-format.sh": ("bash", "shell"),
    "scratch/verify_91.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "rules": ("cmake/BuildRules.cmake", "no exceptions, no RTTI", "if(MSVC)", "endif()"),
    "warnings": ("cmake/EngineHelpers.cmake", "engine_set_warnings",
                 "function(engine_set_warnings target)", "endfunction()"),
    "system": ("cmake/EngineHelpers.cmake", "engine_system_headers",
               "function(engine_system_headers)", "endfunction()"),
    "test": ("tests/CMakeLists.txt", "engine_build_rule",
             "function(engine_build_rule name reason)",
             'engine_build_rule(loses_digits "Werror=conversion|Werror,-W[a-z-]*conversion|warning C4244")'),
    "shadows": ("tests/build_rules/shadows.cpp", "the whole of it",
                "float shadows(const float* distance, int n)", "}"),
}


def _pin(path):
    return "scratch/l91_" + path.replace("/", "_")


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
    "The course's style guide said exceptions and RTTI were off and that CI treated warnings as errors. None of it was "
    "switched on. This lesson hands the rules to the compiler, and measures them. An exception thrown through code "
    "compiled without exceptions does not stop there: it goes past, running no destructors, and noexcept does not hold "
    "it. When nothing fails, throwing is as fast as returning a code or faster; the engine is 3 % smaller without "
    "exceptions and no quicker. Ten warnings are added and two turned down, a checked standard library costs one to four "
    "per cent, and programs that must not compile keep each rule in force, with patterns proved able to fail. One of them "
    "found that Apple's Clang leaves a warning out of -Wconversion. Ten bugs against five nets show what each catches. "
    "27 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.1 — Hardening the Build · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="08-14-scene-queries.html">
      <span class="dir">← Previous</span>
      <span class="ttl">8.14 — Scene Queries and a Static Mesh Collider</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.2 — A Testing Strategy for Engine Code (not yet written)</span>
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
        with open(f"scratch/l91_body_{name}.html") as fh:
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
