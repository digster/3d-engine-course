#!/usr/bin/env python3
"""Assemble docs/lessons/09-03-multithreading.html.

Same pipeline as build_92.py: prose from scratch/l93_body_{a,b,c}.html, figures from
scratch/figs_93.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_93.log (GCC 13.3 and Clang 18.1, four
hardware threads of an x86-64 virtual machine), with these exceptions: what an ARM
processor does is from CI's Mac, the run of 721ca19; and the 82 seconds and 1.3 of the
pitfalls were timed by hand.
"""
import os
import re

OUT = "docs/lessons/09-03-multithreading.html"

HOURS = "7"
CHECKS = "18"

FIGURES = {
    "FIG_COUNT": ("l93_fig1.svg", "1",
        "<strong>Adding one is three steps.</strong> Read each picture downwards. Nothing is wrong with either thread."),
    "FIG_STORES": ("l93_fig2.svg", "2",
        "<strong>A write takes time to arrive.</strong> Each core has written, and each sees its own write. Neither has seen the "
        "other's. Right, how often that happens, measured by <code>races</code>."),
    "FIG_ARROWS": ("l93_fig3.svg", "3",
        "<strong>One arrow between two threads.</strong> The gain is safe to read because there is a way to it along the "
        "arrows: down, across, down."),
    "FIG_INVERSION": ("l93_fig4.svg", "4",
        "<strong>Priority inversion, and what it costs.</strong> Left, how it comes about; not to scale. Right, the same "
        "mixer with the lock of Lesson 7.8 and with the queue of §9, both under the same fire."),
    "FIG_OWNERS": ("l93_fig5.svg", "5",
        "<strong>Who owns what.</strong> Blue is written by the main thread only, amber by the audio thread only. "
        "<code>mixes</code> is the one thing that both write, and §9.4 is about why."),
    "FIG_BROKEN": ("l93_fig6.svg", "6",
        "<strong>Tests need luck, and the sanitizer needs an order to be missing.</strong> No column finds everything."),
}

LISTING_META = {
    "engine/include/engine/core/spsc_queue.hpp": ("new", "new"),
    "engine/include/engine/core/thread_owner.hpp": ("new", "new"),
    "demos/races/main.cpp": ("new", "new"),
    "tests/unit/threads.cpp": ("new", "new"),
    "engine/include/engine/audio/mixer.hpp": ("modified", "modified"),
    "engine/src/audio/mixer.cpp": ("modified", "modified"),
    "engine/include/engine/ecs/registry.hpp": ("modified", "modified"),
    "engine/include/engine/engine.hpp": ("modified", "modified"),
    "demos/CMakeLists.txt": ("modified", "modified"),
    "tests/unit/check.hpp": ("modified", "modified"),
    "tests/unit/main.cpp": ("modified", "modified"),
    "tests/unit/assets.cpp": ("modified", "modified"),
    "tests/unit/audio.cpp": ("modified", "modified"),
    "tests/CMakeLists.txt": ("modified", "modified"),
    "tests/mutate.py": ("modified", "modified"),
    ".github/workflows/ci.yml": ("modified", "modified"),
    "scratch/verify_93.py": ("new", "new"),
}

LISTING_LANG = {
    "demos/CMakeLists.txt": ("cmake", "CMake"),
    "tests/CMakeLists.txt": ("cmake", "CMake"),
    ".github/workflows/ci.yml": ("text", "YAML"),
    "tests/mutate.py": ("python", "Python"),
    "scratch/verify_93.py": ("python", "Python"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "counter": ("engine/include/engine/ecs/registry.hpp", "component_id_counter",
                "[[nodiscard]] inline std::atomic<component_id>& component_id_counter()", "}"),
    "push": ("engine/include/engine/core/spsc_queue.hpp", "push", "    /// PRODUCER ONLY. False if it is full.", "    }"),
    "pop": ("engine/include/engine/core/spsc_queue.hpp", "pop", "    /// CONSUMER ONLY. False if it is empty.", "    }"),
    "obey": ("engine/src/audio/mixer.cpp", "obey", "    /// AUDIO: do what the main thread has asked since the last buffer.", "    }"),
    "wait": ("engine/src/audio/mixer.cpp", "wait_for_the_reader", "    void wait_for_the_reader()", "    }"),
}


def _pin(path):
    return "scratch/l93_" + path.replace("/", "_")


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
    "Two threads add one to the same number and half of it is gone; a compiler deletes a loop that waits for a flag; two "
    "threads each write and then look, and one time in ten neither sees the other. Three hazards, the arrows that put "
    "them in order (locks, release and acquire, sequential consistency), and six rules that keep an engine from needing "
    "many. The mixer's lock could make the audio thread wait 16 milliseconds with 5 to spare, so it gets a lock-free "
    "queue between two owners, with one careful handshake for stop_sound. ThreadSanitizer finds four of five planted "
    "races, one of which no test on x86 can see, and misses the fifth, which the tests catch. 18 checks.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>9.3 — Multithreading: Data Hazards and Safety Rules · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="09-02-testing-strategy.html">
      <span class="dir">← Previous</span>
      <span class="ttl">9.2 — A Testing Strategy for Engine Code</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="../index.html">
      <span class="dir">Next →</span>
      <span class="ttl">9.4 — A Job System (not yet written)</span>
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
        with open(f"scratch/l93_body_{name}.html") as fh:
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
