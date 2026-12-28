#!/usr/bin/env python3
"""Assemble docs/lessons/09-08-scene-format.html.

Same pipeline as build_97.py: prose from scratch/l98_body_{a,b,c}.html, figures from
scratch/figs_98.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_98.log (GCC 13.3 and glibc 2.39 on four hardware
threads of an x86-64 virtual machine, lavapipe for the pictures), with these exceptions: the 22
warnings of S7 are `git grep` at the commit before this lesson, and "sky 4" is what the test said
when it was first run.
"""
import os
import re

OUT = "docs/lessons/09-08-scene-format.html"

HOURS = "12"
CHECKS = "12"

FIGURES = {
    "FIG_WHAT": ("l98_fig1.svg", "1",
        "<strong>What becomes of a world in memory.</strong> Blue is written as it is, amber under a name, and grey not at all."),
    "FIG_TREE": ("l98_fig2.svg", "2",
        "<strong>Eight lines, and the tree they become.</strong> Two kinds of arrow are enough for any nesting."),
    "FIG_TYPES": ("l98_fig3.svg", "3",
        "<strong>A component, its description, and its text.</strong> The table in the middle is all that the writer and the reader know."),
    "FIG_DAMAGE": ("l98_fig4.svg", "4",
        "<strong>Ten thousand courtyards with one wrong character each.</strong> None of them brought the program down."),
    "FIG_SAVE": ("l98_fig5.svg", "5",
        "<strong>Two ways to save.</strong> Above there are two moments without a good file. Below there are none."),
}

LISTING_META = {
    "engine/include/engine/core/text_tree.hpp": ("new", "new"),
    "engine/src/core/text_tree.cpp": ("new", "new"),
    "engine/include/engine/core/save_file.hpp": ("new", "new"),
    "engine/src/core/save_file.cpp": ("new", "new"),
    "engine/include/engine/ecs/name.hpp": ("new", "new"),
    "engine/include/engine/scene/component_types.hpp": ("new", "new"),
    "engine/include/engine/scene/scene_file.hpp": ("new", "new"),
    "engine/src/scene/scene_file.cpp": ("new", "new"),
    "assets/world.scene": ("new", "new"),
    "engine/include/engine/ecs/pool.hpp": ("modified", "modified"),
    "engine/include/engine/ecs/registry.hpp": ("modified", "modified"),
    "engine/include/engine/asset/asset_store.hpp": ("modified", "modified"),
    "engine/src/asset/asset_store.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/renderable.hpp": ("modified", "modified"),
    "engine/src/gfx/renderable.cpp": ("modified", "modified"),
    "engine/include/engine/core/log.hpp": ("modified", "modified"),
    "engine/src/core/log.cpp": ("modified", "modified"),
    "engine/src/gfx/obj.cpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "cmake/EngineHelpers.cmake": ("modified", "modified"),
    "tests/unit/scene.cpp": ("new", "new"),
    "tests/unit/assets.cpp": ("modified", "modified"),
    "tests/unit/core.cpp": ("modified", "modified"),
    "tests/unit/check.hpp": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    ".gitattributes": ("modified", "modified"),
    ".github/workflows/ci.yml": ("modified", "modified"),
    "scratch/verify_98.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "cmake/EngineHelpers.cmake": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_98.py": ("python", "Python"),
    "assets/world.scene": ("text", "text"),
    ".gitattributes": ("text", "text"),
    ".github/workflows/ci.yml": ("yaml", "YAML"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "parse": ("engine/src/core/text_tree.cpp", "parser::run", "                text_node* const n = read_node();", "                    ++at_;"),
    "number": ("engine/src/core/text_tree.cpp", "text_writer::number", "    for (int digits = 6; digits <= 17; ++digits)", "        if (read_number({buffer, static_cast<std::size_t>(n)}, back) && static_cast<float>(back * unit) == v) { break; }"),
    "describe": ("engine/src/scene/scene_file.cpp", "add_engine_components", "    types.add<transform>(\"transform\", {field<&transform::position>(\"position\"),", "                                       field<&transform::scale>(\"scale\")});"),
    "field": ("engine/include/engine/scene/component_types.hpp", "make_field", "    field_of<owner> f;", "    f.at = [](void* c) -> void* { return reach<First, Rest...>(static_cast<owner*>(c)); };"),
    "spin": ("demos/world/main.cpp", "furnish", "        engine::component_types types;", "        types.add<spin>(\"spin\", {engine::field<&spin::axis>(\"axis\"), engine::field<&spin::speed>(\"speed\")});"),
    "painted": ("tests/unit/scene.cpp", "no_member_is_forgotten", "        std::vector<int> covered(t.size, 0);", "        const auto bare = static_cast<std::size_t>(std::count(covered.begin(), covered.end(), 0));"),
    "savefile": ("engine/src/core/save_file.cpp", "save_file", "    const std::string beside = std::string(path) + \".new\";", "    if (write_whole(beside.c_str(), bytes) && SDL_RenamePath(beside.c_str(), path)) { return true; }"),
}


def _pin(path):
    return "scratch/l98_" + path.replace("/", "_")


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
    "A world as a text file that people can read, change and compare, and that gives the same picture to the last byte. A small language and a "
    "parser that no input can crash; why a float needs nine digits, and how to write fewer; numbers in Germany; pointers to members, and "
    "components described as data; names instead of handles; what happens to a file when the program changes; ten thousand damaged files; and "
    "saving so that there is a good file at every moment, although SDL_SaveFile says 'saved' on a full disk. 12 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.8 — Serialization and a Scene Format · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-07-allocators.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.7 — Custom Allocators: Arena and Pool</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.9 — Hot Reloading (not yet written)</span>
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
        with open(f"scratch/l98_body_{name}.html") as fh:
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
