#!/usr/bin/env python3
"""Assemble docs/lessons/09-09-hot-reloading.html.

Same pipeline as build_98.py: prose from scratch/l99_body_{a,b,c}.html, figures from
scratch/figs_99.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_99.log (GCC 13.3 on four hardware threads of an x86-64
virtual machine, ext4, lavapipe for E and F). The 0.9 s of S8 are the sum of Figure 4's last bar.
"""
import os
import re

OUT = "docs/lessons/09-09-hot-reloading.html"

HOURS = "8"
CHECKS = "9"

FIGURES = {
    "FIG_WAIT": ("l99_fig1.svg", "1",
        "<strong>Two ways to wait for a file.</strong> Large dots are readings: red of half a file, green of a whole one."),
    "FIG_HANDLE": ("l99_fig2.svg", "2",
        "<strong>One entry changes, and seventy-four things have a new mesh.</strong> Only who has a copy must be told."),
    "FIG_SHADER": ("l99_fig3.svg", "3",
        "<strong>What happens to a shader that you save.</strong> Whatever goes wrong, the lower row is where it ends, and the picture goes on."),
    "FIG_TIME": ("l99_fig4.svg", "4",
        "<strong>From saving to seeing.</strong> On average; for a scene and a model almost all of it is waiting."),
}

LISTING_META = {
    "engine/include/engine/core/file_watcher.hpp": ("new", "new"),
    "engine/src/core/file_watcher.cpp": ("new", "new"),
    "engine/include/engine/core/build_tree.hpp": ("new", "new"),
    "engine/src/core/build_tree.cpp": ("new", "new"),
    "engine/include/engine/scene/live_reload.hpp": ("new", "new"),
    "engine/src/scene/live_reload.cpp": ("new", "new"),
    "engine/include/engine/asset/asset_store.hpp": ("modified", "modified"),
    "engine/src/asset/asset_store.cpp": ("modified", "modified"),
    "engine/include/engine/asset/search_path.hpp": ("modified", "modified"),
    "engine/src/asset/search_path.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/renderable.hpp": ("modified", "modified"),
    "engine/src/gfx/renderable.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/world_renderer.hpp": ("modified", "modified"),
    "engine/src/gfx/world_renderer.cpp": ("modified", "modified"),
    "engine/include/engine/gfx/gpu_shader.hpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "engine/CMakeLists.txt": ("modified", "modified"),
    "cmake/EngineHelpers.cmake": ("modified", "modified"),
    "demos/world/main.cpp": ("modified", "modified"),
    "tests/unit/core.cpp": ("modified", "modified"),
    "tests/unit/assets.cpp": ("modified", "modified"),
    "tests/gpu/renderer.cpp": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    "scratch/verify_99.py": ("new", "new"),
}

LISTING_LANG = {
    "engine/CMakeLists.txt": ("cmake", "CMake"),
    "cmake/EngineHelpers.cmake": ("cmake", "CMake"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_99.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "spread": ("engine/src/core/file_watcher.cpp", "update", "    owed_ = std::min(owed_ + static_cast<double>(files_.size()) * static_cast<double>(now - before_) / static_cast<double>(every_), static_cast<double>(files_.size()));", "        if (!files_[next_].moving) { look_again(files_[next_], now); }"),
    "look": ("engine/src/core/file_watcher.cpp", "look_again", "    if (const state s = look(f.path); s != f.last)", "        if (s.there) { changed_.push_back(f.path); }   // gone is not a change that anybody can read"),
    "reload": ("engine/src/asset/asset_store.cpp", "reload", "    asset_store fresh(paths_);", "        out.ok = fresh.load_model(name).ok();"),
    "compiler": ("engine/src/scene/live_reload.cpp", "start_compiler", "    const char* const command[] = {here.cmake.c_str(), \"--build\", here.build.c_str(), \"--config\", here.config.c_str(), \"--target\", here.shaders.c_str(), nullptr};", "    compiler_ = SDL_CreateProcessWithProperties(how);"),
    "listen": ("engine/src/scene/live_reload.cpp", "look_at_compiler", "    const auto listen = [&] {", "    if (!SDL_WaitProcess(compiler_, false, &code)) { return; }   // still at work"),
    "swap": ("engine/src/gfx/world_renderer.cpp", "reload_shaders", "    std::unique_ptr<shader_programs> fresh = st_->make_programs();", "    st_->programs = std::move(fresh);"),
    "level": ("demos/world/main.cpp", "load_level", "        engine::ecs::registry fresh;", "        world_ = std::move(fresh);"),
}


def _pin(path):
    return "scratch/l99_" + path.replace("/", "_")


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
    "Save a level, a model, a picture or a shader, and a quarter of a second later the running program has it. How to notice that a file has "
    "changed, and why the first sign of life is the wrong moment to read it; new data behind old handles, and who holds a copy all the same; "
    "shaders that are swapped between two frames, or not at all if they do not work; starting the build from a running program without waiting "
    "for ever; and what cannot be reloaded. 9 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.9 — Hot Reloading · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-08-scene-format.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.8 — Serialization and a Scene Format</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.10 — The Editor: Hierarchy and Inspector (not yet written)</span>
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
        with open(f"scratch/l99_body_{name}.html") as fh:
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
