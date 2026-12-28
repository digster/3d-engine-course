#!/usr/bin/env python3
"""Assemble docs/lessons/09-14-capstone.html.

Same pipeline as build_913.py: prose from scratch/l914_body_{a,b,c}.html, figures from
scratch/figs_914.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_914.log (GCC 13, RelWithDebInfo, lavapipe). The pictures are
`lamplighter --shot`, the map is drawn from the level, and Figure 6 reads the log.
"""
import os
import re

OUT = "docs/lessons/09-14-capstone.html"

HOURS = "11"
CHECKS = "8"

FIGURES = {
    "FIG_HERO": ("l914_fig1.svg", "1",
        "<strong>Lamplighter</strong>, three and a half seconds after the start. The second lantern has just been lit."),
    "FIG_PARTS": ("l914_fig2.svg", "2",
        "<strong>Who knows whom.</strong> The rules know neither the window nor the test. Whoever sends wishes may play."),
    "FIG_MOMENTS": ("l914_fig3.svg", "3",
        "<strong>Three moments.</strong> All made with <code>--shot</code>, while the pilot played."),
    "FIG_MAP": ("l914_fig4.svg", "4",
        "<strong>The level from above</strong>, drawn from the level file. The hills are the heights that a grid of rays has found."),
    "FIG_TAP": ("l914_fig5.svg", "5",
        "<strong>A key between two frames.</strong> Both taps are equally long. The first one has never happened."),
    "FIG_FLAME": ("l914_fig6.svg", "6",
        "<strong>How much of the flame is left.</strong> The same walk twice, with a long flame and with the shortest that is enough."),
}

LISTING_META = {
    "demos/lamplighter/game.hpp": ("new", "new"),
    "demos/lamplighter/game.cpp": ("new", "new"),
    "demos/lamplighter/main.cpp": ("new", "new"),
    "assets/lamplighter.scene": ("new", "new"),
    "engine/include/engine/scene/physics_scene.hpp": ("new", "new"),
    "engine/src/scene/physics_scene.cpp": ("new", "new"),
    "engine/include/engine/scene/figure.hpp": ("new", "new"),
    "engine/src/scene/figure.cpp": ("new", "new"),
    "engine/include/engine/core/input.hpp": ("modified", "modified"),
    "engine/src/core/input.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "demos/CMakeLists.txt": ("modified", "modified"),
    "tests/game/lamplighter.cpp": ("new", "new"),
    "tests/unit/play.cpp": ("new", "new"),
    "tests/unit/core.cpp": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/package.py": ("modified", "modified"),
    "CMakeLists.txt": ("modified", "modified"),
    "scratch/verify_914.py": ("new", "new"),
}

LISTING_LANG = {
    "assets/lamplighter.scene": ("text", "Scene"),
    "tests/mutate.py": ("python", "Python"),
    "tests/package.py": ("python", "Python"),
    "scratch/verify_914.py": ("python", "Python"),
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "demos/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "CMakeLists.txt": ("cmake", "CMake"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "lanterns": ("demos/lamplighter/game.cpp", "is it lit?", "        const phys::query_hit first = phys::raycast(physics_.view(), engine::ray_between(eyes, flame), others);", "        flame_ = 1.0f;"),
    "standing": ("demos/lamplighter/game.cpp", "somebody who stands", "    body_.pose(walk, 0.0f);", "    body_.blend(walk, 0.5f * body_.seconds(walk), 0.5f);"),
    "step": ("engine/src/scene/physics_scene.cpp", "one step of everything", "    for (const somebody& w : walkers_) { phys::steer_proxy(bodies_.bodies()[w.proxy], w.self.position, h); }", "    (void)bodies_.integrate_positions(h);"),
}



def _pin(path):
    return "scratch/l914_" + path.replace("/", "_")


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
    "A small game, made only of what everybody else may use. It is night, a flame burns down, and seven lanterns stand in a courtyard and in the hills. The "
    "rules know no window, and a test plays them from beginning to end, so that nobody can move a crate and make the level impossible. The game asks two "
    "things of the engine that it lacked, and calls in a debt from Lesson 1.2. Then the list of what this course has promised, line by line. 8 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.14 — Capstone: Lamplighter · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-13-documentation.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.13 — Documentation</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../guide.html">
      <span class="dir">Next →</span>
      <span class="ttl">Your own game: the guide</span>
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
        with open(f"scratch/l914_body_{name}.html") as fh:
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
