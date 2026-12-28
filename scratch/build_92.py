#!/usr/bin/env python3
"""Assemble docs/lessons/09-02-testing-strategy.html.

Same pipeline as build_91.py: prose from scratch/l92_body_{a,b,c}.html, figures from
scratch/figs_92.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_92.log (GCC 13.3, x86-64 Linux), with
these exceptions: the first suite's score and survivors are scratch/verify_92_first.log,
kept because those tests are gone; the 43 pictures from three compilers were compared by
hand; the cost of -ffp-contract=off is Clang 18.1 -O2 -mfma with and without it, best of
five; and the Mac's figures are from CI, the run of e2713f0 before the flag and the run
of 87a5dbe after.
"""
import os
import re

OUT = "docs/lessons/09-02-testing-strategy.html"

HOURS = "13"
CHECKS = "24"

FIGURES = {
    "FIG_CENSUS": ("l92_fig1.svg", "1",
        "<strong>What became of the course's own harnesses.</strong> Each was built from its page's own listing against "
        "today's engine, and run. The bars are in order of what went wrong, not of lesson."),
    "FIG_ORACLES": ("l92_fig2.svg", "2",
        "<strong>Four places a right answer can come from.</strong> The two with a solid green box compute an answer for "
        "any input. The two with a dashed one have it for the inputs somebody chose."),
    "FIG_MUTANTS": ("l92_fig3.svg", "3",
        "<strong>Fifty planted bugs.</strong> Left, the suite as I first wrote it. Amber is the interesting colour. Right, "
        "after working down the list; the dashed one is a change that makes no difference to any answer."),
    "FIG_GOLDEN": ("l92_fig4.svg", "4",
        "<strong>A golden is a choice about what to remember.</strong> The first two rows should pass and the last three "
        "should not. A hash gets one of them wrong, in red, and it is the one that happens every day."),
}

LISTING_META = {
    "tests/unit/check.hpp": ("new", "new"),
    "tests/unit/main.cpp": ("new", "new"),
    "tests/unit/math.cpp": ("new", "new"),
    "tests/unit/raster.cpp": ("new", "new"),
    "tests/unit/gfx.cpp": ("new", "new"),
    "tests/unit/anim.cpp": ("new", "new"),
    "tests/unit/phys.cpp": ("new", "new"),
    "tests/unit/core.cpp": ("new", "new"),
    "tests/unit/assets.cpp": ("new", "new"),
    "tests/unit/audio.cpp": ("new", "new"),
    "tests/golden/compare.cpp": ("new", "new"),
    "tests/golden/run.cmake": ("new", "new"),
    "tests/mutate.py": ("new", "new"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "CMakeLists.txt": ("modified", "modified"),
    "cmake/BuildRules.cmake": ("modified", "modified"),
    "cmake/EngineHelpers.cmake": ("modified", "modified"),
    "demos/CMakeLists.txt": ("modified", "modified"),
    "engine/include/engine/gfx/instancing.hpp": ("modified", "modified"),
    "engine/src/gfx/instancing.cpp": ("modified", "modified"),
    "engine/src/phys/character.cpp": ("modified", "modified"),
    ".gitattributes": ("new", "new"),
    ".github/workflows/ci.yml": ("modified", "modified"),
    "scratch/verify_92.py": ("new", "new"),
}

LISTING_LANG = {
    "CMakeLists.txt": ("cmake", "CMake"),
    "cmake/BuildRules.cmake": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "cmake/EngineHelpers.cmake": ("cmake", "CMake"),
    "demos/CMakeLists.txt": ("cmake", "CMake"),
    "tests/golden/run.cmake": ("cmake", "CMake"),
    ".github/workflows/ci.yml": ("text", "YAML"),
    ".gitattributes": ("text", "Git"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_92.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "macro": ("tests/unit/check.hpp", "TEST", "#define TEST(group, name)                                                                  \\",
              "    static void group##_##name()"),
    "random": ("tests/unit/check.hpp", "for_random", "template <std::invocable<rng&> Body>", "}"),
    "fan": ("tests/unit/raster.cpp", "five triangles round a point", "        int count[k_side][k_side] = {};",
            "        CHECK_EQ(twice, 0);"),
    "grid": ("tests/unit/phys.cpp", "the grid and its slower twin", "        std::vector<broadphase_pair> slow;",
             "        CHECK(fast == slow);"),
    "trap": ("engine/include/engine/gfx/instancing.hpp", "batch_instances",
             "/// @param visible  indices into `items` to consider, from `cull_visible`. **Empty means",
             "///                 below is how to ask for everything."),
    "contract": ("cmake/BuildRules.cmake", "the arithmetic that was written",
                 "# ---- The arithmetic that was written ----------------------------------------------", "endif()"),
    "dlls": ("cmake/EngineHelpers.cmake", "engine_copy_dlls", "function(engine_copy_dlls)", "endfunction()"),
    "groups": ("tests/CMakeLists.txt", "a test for each group", "foreach(group IN LISTS engine_test_groups)",
               "add_test(NAME unit.every_group_is_listed COMMAND engine_tests --groups ${engine_test_groups})"),
    "mutants": ("tests/mutate.py", "one bug in one source file", "            source = os.path.join(here, os.path.basename(path))",
                "        code, out = run([exe, *args.groups], ROOT, 60)"),
    "average": ("tests/golden/compare.cpp", "averages", "std::vector<block> averages(const image& im)", "}"),
}


def _pin(path):
    return "scratch/l92_" + path.replace("/", "_")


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
    "Fifty-three test programs this course has printed, run again today: nineteen pass, twenty-one fail, thirteen no "
    "longer compile, and none of the failures is a bug. This lesson builds a suite that stays true: seventy-six tests in "
    "a framework of two hundred lines, most of them laws and slower twins checked on random input with seeds, and twelve "
    "golden pictures kept as 64 by 36 averages instead of hashes. Then fifty bugs are planted in the engine, one at a "
    "time. The first suite caught twenty-seven, and more than half of what it missed was in code it was running. Going down that "
    "list found a line that did nothing and a batcher that drew everything when nothing was visible; and the first run "
    "on a Mac found rays that fall between two triangles, because of fused multiply-add. 24 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.2 — A Testing Strategy for Engine Code · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-01-hardening-the-build.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.1 — Hardening the Build</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.3 — Multithreading: Data Hazards and Safety Rules (not yet written)</span>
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
        with open(f"scratch/l92_body_{name}.html") as fh:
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
