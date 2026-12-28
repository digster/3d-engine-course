#!/usr/bin/env python3
"""Assemble docs/lessons/09-10-editor.html.

Same pipeline as build_99.py: prose from scratch/l910_body_{a,b,c}.html, figures from
scratch/figs_910.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_910.log (GCC 13.3 on four hardware threads of an x86-64
virtual machine). Figure 1 is a picture of `world --edit` on lavapipe.
"""
import os
import re

OUT = "docs/lessons/09-10-editor.html"

HOURS = "10"
CHECKS = "9"

FIGURES = {
    "FIG_EDITOR": ("l910_fig1.svg", "1",
        "<strong>The editor over the running world.</strong> The lantern is selected: a transform, a model and a lamp, with a widget for every field."),
    "FIG_PARTS": ("l910_fig2.svg", "2",
        "<strong>Hands and a head.</strong> Only the box on the upper left knows that there is such a thing as a window."),
    "FIG_UNDO": ("l910_fig3.svg", "3",
        "<strong>Undo is a row of texts and a place in it.</strong>"),
    "FIG_HANG": ("l910_fig4.svg", "4",
        "<strong>The same place, seen from somebody else.</strong> If the cup is not to move, its numbers must."),
    "FIG_PLAY": ("l910_fig5.svg", "5",
        "<strong>What lives and what is saved.</strong> While the world plays, the level waits as a text."),
}

LISTING_META = {
    "engine/include/engine/ui/edit_session.hpp": ("new", "new"),
    "engine/src/ui/edit_session.cpp": ("new", "new"),
    "engine/include/engine/ui/world_editor.hpp": ("new", "new"),
    "engine/src/ui/world_editor.cpp": ("new", "new"),
    "engine/include/engine/ui/debug_ui.hpp": ("modified", "modified"),
    "engine/src/ui/debug_ui.cpp": ("modified", "modified"),
    "engine/include/engine/scene/scene_file.hpp": ("modified", "modified"),
    "engine/src/scene/scene_file.cpp": ("modified", "modified"),
    "engine/include/engine/scene/component_types.hpp": ("modified", "modified"),
    "engine/include/engine/asset/asset_store.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/renderable.hpp": ("modified", "modified"),
    "engine/src/gfx/renderable.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "tests/unit/editor.cpp": ("new", "new"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "scratch/verify_910.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_910.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "lists": ("engine/src/ui/world_editor.cpp", "collect_rows", "    first_.assign(n + 1u, k_none);   // the last one is for those without a parent", "        next_[i] = std::exchange(first_[above], i);"),
    "widgets": ("engine/src/ui/world_editor.cpp", "draw_field", "    switch (f.kind)", "    case field_kind::rotation: draw_rotation(*static_cast<quat*>(at)); break;"),
    "angles": ("engine/src/ui/world_editor.cpp", "draw_rotation", "    if (turning_ != &q || std::memcmp(&turned_, &q, sizeof q) != 0)", "        turned_ = q;"),
    "goto": ("engine/src/ui/edit_session.cpp", "go_to", "    at_ = i;", "    if (on_new_world) { on_new_world(); }"),
    "commit": ("engine/src/ui/edit_session.cpp", "commit", "    if (playing_ || steps_.empty()) { return; }", "    at_ = steps_.size() - 1;"),
    "monkey": ("tests/unit/editor.cpp", "a_monkey_does_no_harm", "            // It goes somewhere, presses, holds for a while and perhaps pulls, and lets go.", "                io.AddMouseButtonEvent(button, true);"),
}


def _pin(path):
    return "scratch/l910_" + path.replace("/", "_")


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
    "Press F1 and the running game is an editor: a tree of everything in the level, and an inspector that has a widget for every field of every "
    "component, those of the game included, because it walks the descriptions of lesson 9.8. Undo as a row of texts; three angles that do not "
    "jump; hanging a thing on another so that it stays where it is; copy as text; play and stop; ImGui on the graphics card; and a monkey that "
    "tests the interface. 9 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.10 — The Editor: Hierarchy and Inspector · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-09-hot-reloading.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.9 — Hot Reloading</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.11 — Transform Gizmos (not yet written)</span>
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
        with open(f"scratch/l910_body_{name}.html") as fh:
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
