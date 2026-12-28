#!/usr/bin/env python3
"""Assemble docs/lessons/09-12-packaging.html.

Same pipeline as build_911.py: prose from scratch/l912_body_{a,b,c}.html, figures from
scratch/figs_912.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_912.log (GCC 13.3 on Ubuntu 24.04, and GCC 12.2 on Debian 12 in
a container). Figures 3 and 4 read the log. The three pictures of Figure 7 are what CI's package jobs have made on
Linux (lavapipe), Windows (WARP) and macOS (Metal).
"""
import os
import re

OUT = "docs/lessons/09-12-packaging.html"

HOURS = "5"
CHECKS = "8"

FIGURES = {
    "FIG_NEEDS": ("l912_fig1.svg", "1",
        "<strong>What a program needs, and who has it.</strong> Each arrow is something that can go wrong elsewhere."),
    "FIG_ARCHIVES": ("l912_fig2.svg", "2",
        "<strong>One build, two archives, three systems.</strong>"),
    "FIG_WHERE": ("l912_fig3.svg", "3",
        "<strong>Built where, runs where.</strong> Tried out, each in a clean container without a network. The numbers are versions of the C library."),
    "FIG_BYTES": ("l912_fig4.svg", "4",
        "<strong>Where the bytes are.</strong> Most of a program is a map of itself."),
    "FIG_WINDOW": ("l912_fig5.svg", "5",
        "<strong>The program says why.</strong> Our package on a computer without a Vulkan driver. SDL draws this window by itself, so it looks as old as it is reliable."),
    "FIG_REGISTERS": ("l912_fig6.svg", "6",
        "<strong>Two shaders that did not fit.</strong> The compiler leaves out what is not read, and what comes after it moves up."),
    "FIG_THREE": ("l912_fig7.svg", "7",
        "<strong>One picture, three cards.</strong> Made by the packages, on three machines that have never seen our source code."),
}

LISTING_META = {
    "cmake/Package.cmake": ("new", "new"),
    "packaging/split_symbols.cmake": ("new", "new"),
    "packaging/README.txt.in": ("new", "new"),
    "packaging/Info.plist.in": ("new", "new"),
    "packaging/old-linux.Dockerfile": ("new", "new"),
    "tests/package.py": ("new", "new"),
    "engine/include/engine/core/user_files.hpp": ("new", "new"),
    "engine/src/core/user_files.cpp": ("new", "new"),
    "engine/include/engine/core/log.hpp": ("modified", "modified"),
    "engine/src/core/log.cpp": ("modified", "modified"),
    "engine/include/engine/platform/platform.hpp": ("modified", "modified"),
    "engine/src/platform/platform.cpp": ("modified", "modified"),
    "engine/include/engine/platform/app.hpp": ("modified", "modified"),
    "engine/src/platform/app.cpp": ("modified", "modified"),
    "engine/include/engine/platform/main.hpp": ("modified", "modified"),
    "engine/src/gfx/gpu_device.cpp": ("modified", "modified"),
    "engine/src/gfx/world_renderer.cpp": ("modified", "modified"),
    "shaders/bloom_bright.frag.hlsl": ("modified", "modified"),
    "shaders/bloom_down.frag.hlsl": ("modified", "modified"),
    "shaders/bloom_up.frag.hlsl": ("modified", "modified"),
    "tests/shader_linkage.py": ("new", "new"),
    "cmake/Shaders.cmake": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "CMakeLists.txt": ("modified", "modified"),
    "demos/CMakeLists.txt": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "tests/unit/check.hpp": ("modified", "modified"),
    "tests/unit/core.cpp": ("modified", "modified"),
    "tests/unit/threads.cpp": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    ".github/workflows/ci.yml": ("modified", "modified"),
    "scratch/verify_912.py": ("new", "new"),
}

LISTING_LANG = {
    "cmake/Package.cmake": ("cmake", "CMake"),
    "cmake/Shaders.cmake": ("cmake", "CMake"),
    "packaging/split_symbols.cmake": ("cmake", "CMake"),
    "packaging/README.txt.in": ("text", "Text"),
    "packaging/Info.plist.in": ("xml", "XML"),
    "packaging/old-linux.Dockerfile": ("bash", "Dockerfile"),
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "CMakeLists.txt": ("cmake", "CMake"),
    "demos/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    "shaders/bloom_bright.frag.hlsl": ("hlsl", "HLSL"),
    "shaders/bloom_down.frag.hlsl": ("hlsl", "HLSL"),
    "shaders/bloom_up.frag.hlsl": ("hlsl", "HLSL"),
    "tests/package.py": ("python", "Python"),
    "tests/shader_linkage.py": ("python", "Python"),
    "tests/mutate.py": ("python", "Python"),
    ".github/workflows/ci.yml": ("yaml", "YAML"),
    "scratch/verify_912.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "where": ("cmake/Package.cmake", "Linux and Windows", "        # \"Look for libraries where I am.\" Without it, the loader looks where the system keeps its own,", "    install(DIRECTORY \"${PROJECT_SOURCE_DIR}/assets\" DESTINATION \"${data_dir}\" COMPONENT ${component})"),
    "split": ("packaging/split_symbols.cmake", "Linux", "        # The note says how the other file is called and what its checksum is. A debugger that has both", "        file(REMOVE \"${debug}\")"),
    "unbuffered": ("engine/src/core/log.cpp", "without_buffer", "void without_buffer(SDL_IOStream* io)", "}"),
    "window": ("engine/src/platform/app.cpp", "say_why", "    if (this_build().found() || cfg.draw_to == surface::headless) { return; }", "    (void)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, name, text.c_str(), nullptr);"),
    "look": ("tests/package.py", "one of six", "    secrets = {str(ROOT), str(pathlib.Path(args.build).resolve()), str(pathlib.Path.home())}", "    check(not told, \"nowhere does it say where it was built\", *told[:10])"),
    "fit": ("tests/shader_linkage.py", "comparing the two lists", "            for name, (register, mask) in signature(folder / f\"{pixel}.dxil\", b\"ISG1\").items():", "                    wrong.append(f\"{pixel} takes {name} from register {register}, and {vertex} puts it into {given[name][0]}: is there an input before it that is not used?\")"),
}


def _pin(path):
    return "scratch/l912_" + path.replace("/", "_")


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
    "A program that works on your computer goes to somebody who has no compiler, no terminal and another system. What it takes for granted, a box made with "
    "cmake install, why a program from today does not start on last year's Linux, debug information that is taken out and kept, a log that survives a "
    "crash, a window that says why, signatures, and a test that unpacks the box on a clean machine. It found a renderer that had never run on Direct3D 12. "
    "8 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.12 — Packaging and Distribution · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-11-gizmos.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.11 — Transform Gizmos</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.13 — Documentation (not yet written)</span>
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
        with open(f"scratch/l912_body_{name}.html") as fh:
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
