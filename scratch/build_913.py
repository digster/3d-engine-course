#!/usr/bin/env python3
"""Assemble docs/lessons/09-13-documentation.html.

Same pipeline as build_912.py: prose from scratch/l913_body_{a,b,c}.html, figures from
scratch/figs_913.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_913.log (Python 3.13, Doxygen 1.9.8). Figure 3 reads the log;
Figure 4 is a page of docs/api/ in Chromium.
"""
import os
import re

OUT = "docs/lessons/09-13-documentation.html"

HOURS = "8"
CHECKS = "11"

FIGURES = {
    "FIG_SOURCE": ("l913_fig1.svg", "1",
        "<strong>One source, and no copy.</strong> What people read is made from what the compiler reads."),
    "FIG_WALK": ("l913_fig2.svg", "2",
        "<strong>Where does a declaration end?</strong> The reader goes through once, and at each end looks back."),
    "FIG_SECOND": ("l913_fig3.svg", "3",
        "<strong>A second opinion.</strong> Two programs, the same headers. Not to scale at the ends, or one would not see them."),
    "FIG_PAGE": ("l913_fig4.svg", "4",
        "<strong>A part of a page of <code>docs/api/</code>.</strong> Whatever is underlined leads to where it is described."),
}

LISTING_META = {
    "tools/cpp_reader.py": ("new", "new"),
    "tools/apidoc.py": ("new", "new"),
    "tools/test_cpp_reader.py": ("new", "new"),
    "tools/guide.in.html": ("new", "new"),
    "demos/first_game/main.cpp": ("new", "new"),
    "docs/shared/api.css": ("new", "new"),
    "demos/CMakeLists.txt": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "CMakeLists.txt": ("modified", "modified"),
    "engine/include/engine/asset/asset_store.hpp": ("modified", "modified"),
    "engine/include/engine/core/arena.hpp": ("modified", "modified"),
    "engine/include/engine/core/block_pool.hpp": ("modified", "modified"),
    "engine/include/engine/core/build_tree.hpp": ("modified", "modified"),
    "engine/include/engine/core/file_watcher.hpp": ("modified", "modified"),
    "engine/include/engine/core/handle.hpp": ("modified", "modified"),
    "engine/include/engine/core/jobs.hpp": ("modified", "modified"),
    "engine/include/engine/core/text_tree.hpp": ("modified", "modified"),
    "engine/include/engine/core/thread_owner.hpp": ("modified", "modified"),
    "engine/include/engine/core/timeline.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/blend.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/colour.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/cubemap.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/debug_draw.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/debug_lines.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/gltf.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_assets.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_lines.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_post.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_skybox.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/hdr.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/instancing.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/lens.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/light.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/mesh.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/microfacet.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/renderable.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/texture.hpp": ("modified", "modified"),
    "engine/include/engine/gfx/world_renderer.hpp": ("modified", "modified"),
    "engine/include/engine/math/mat4.hpp": ("modified", "modified"),
    "engine/include/engine/math/quat.hpp": ("modified", "modified"),
    "engine/include/engine/math/vec2.hpp": ("modified", "modified"),
    "engine/include/engine/math/vec3.hpp": ("modified", "modified"),
    "engine/include/engine/phys/constraint.hpp": ("modified", "modified"),
    "engine/include/engine/phys/convex.hpp": ("modified", "modified"),
    "engine/include/engine/phys/mesh_collider.hpp": ("modified", "modified"),
    "engine/include/engine/phys/solver.hpp": ("modified", "modified"),
    "engine/include/engine/platform/platform.hpp": ("modified", "modified"),
    "engine/include/engine/scene/live_reload.hpp": ("modified", "modified"),
    "engine/include/engine/scene/scene_file.hpp": ("modified", "modified"),
    "engine/include/engine/ui/edit_session.hpp": ("modified", "modified"),
    "engine/include/engine/ui/gizmo.hpp": ("modified", "modified"),
    "engine/include/engine/ui/pick.hpp": ("modified", "modified"),
    "engine/include/engine/ui/world_editor.hpp": ("modified", "modified"),
    "engine/include/engine/ui/world_hands.hpp": ("modified", "modified"),
    "engine/src/gfx/renderable.cpp": ("modified", "modified"),
    "scratch/verify_913.py": ("new", "new"),
}

LISTING_LANG = {
    "tools/cpp_reader.py": ("python", "Python"),
    "tools/apidoc.py": ("python", "Python"),
    "tools/test_cpp_reader.py": ("python", "Python"),
    "tools/guide.in.html": ("html", "HTML"),
    "docs/shared/api.css": ("css", "CSS"),
    "demos/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "CMakeLists.txt": ("cmake", "CMake"),
    "scratch/verify_913.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "braces": ('tools/cpp_reader.py', 'is it a body?', '                started = re.search(r"\\)[^()]*:(?!:)", flat) if "(" in flat else None', '                    continue'),
    "dead": ('tools/apidoc.py', 'speaks of what does not exist', '                    for owner, member in re.findall(r"\\b([a-z_]\\w*)::([A-Za-z_]\\w*)(?!\\*)", piece):', '                        yield f"{where}:{line}: {name} speaks of `{piece}`, and there is no {called.group(1)}"'),
}


def _pin(path):
    return "scratch/l913_" + path.replace("/", "_")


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
    "Our headers have 27,000 lines of comments and nobody can read them. A small reader for our own style of C++ turns them into 142 pages with links into "
    "the lessons, Doxygen says whether it has understood everything, and the build fails when a type has no comment or a comment speaks of something that "
    "does not exist. And a guide for the first afternoon, whose code is cut out of a program that is compiled. 11 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.13 — Documentation · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-12-packaging.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.12 — Packaging and Distribution</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="09-14-capstone.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.14 — Capstone: Lamplighter</span>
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
        with open(f"scratch/l913_body_{name}.html") as fh:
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
