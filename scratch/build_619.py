#!/usr/bin/env python3
"""Assemble docs/lessons/06-19-rest-of-a-material.html.

Same pipeline as build_814.py: prose from scratch/l619_body_{a,b,c}.html, figures from
scratch/figs_619.py, listings PINNED (LISTING_SOURCE), snippets cut from the pins by
their first and last lines (SNIPPETS).

THE PINS ARE COURSE-STATE FILES, not the repository's. 6.19 was written after Module 8
and is read before Module 7 (README §17), so its gltf.hpp and gltf.cpp are the tree after
6.18b plus this lesson, with nothing of 7.7b's skins in them, and its gltf_view has none
of 7.5's or 8.4's changes. They were made once by a three-way merge, compiled in that
tree, and the harness was run there.

EVERY NUMBER IN THE PROSE IS FROM scratch/verify_619.log, the canonical run, on Mesa's
software Vulkan device for the GPU section. The log has 58 checks and the prose says 56:
the other two are `--big` and the skins, which a reader has from 7.7b on. The 127,073-vertex head is Blender's own
monkey, subdivided four times and exported; it is not in the repository.
"""
import os
import re

OUT = "docs/lessons/06-19-rest-of-a-material.html"

HOURS = "15"
CHECKS = "56"

FIGURES = {
    "FIG_BEFORE": ("l619_fig1.svg", "1",
        "<strong>One file, two engines.</strong> Left: what 6.18b's engine draws, with no error and no warning. Right: "
        "the same file after this lesson. The table is what the file says and what was read of it."),
    "FIG_MAPS": ("l619_fig2.svg", "2",
        "<strong>Five slots, four pictures.</strong> The four images inside <code>lantern.glb</code>, as Blender packed "
        "them. The third holds three measurements in its three channels: the glass has no metal in it, the iron under "
        "the chipped paint has, and the insides of the grooves are dark in the occlusion."),
    "FIG_CURVE": ("l619_fig3.svg", "3",
        "<strong>A measurement read as a colour.</strong> Left: the sRGB curve takes 0.5 to 0.2140. Middle: what that "
        "does to 6.3's highlight. Right: the lantern's three measurements, averaged over all 262,144 texels, read both "
        "ways."),
    "FIG_SKY": ("l619_fig4.svg", "4",
        "<strong>Two kinds of light, two questions.</strong> Left: a groove in cross-section; the sun is one ray and the "
        "sky is a wedge of them. Middle: the worked example. Right: the ledge under the lantern's glass, without the "
        "occlusion map and with it."),
    "FIG_ONE": ("l619_fig5.svg", "5",
        "<strong>One map at a time.</strong> <code>gltf_view --model lantern.glb --env --hdr</code>, as authored; with "
        "<code>--without mr</code>; with <code>--without emissive</code>; and with <code>--lights --bloom</code>."),
    "FIG_CUT": ("l619_fig6.svg", "6",
        "<strong>A draw is limited, a model is not.</strong> Left: a grid cut greedily with a ceiling of 12, so that the "
        "cuts can be seen. Middle: the second piece's table of names. Right: with the real ceiling, what is repeated, and "
        "what 32-bit indices would have added instead."),
}

LISTING_META = {
    "engine/include/engine/gfx/gltf.hpp":         ("modified", "modified"),
    "engine/src/gfx/gltf.cpp":                    ("modified", "modified"),
    "engine/include/engine/gfx/image.hpp":        ("modified", "modified"),
    "engine/src/gfx/image.cpp":                   ("modified", "modified"),
    "engine/include/engine/gfx/material.hpp":     ("modified", "modified"),
    "engine/include/engine/gfx/gpu_uniform.hpp":  ("modified", "modified"),
    "engine/include/engine/gfx/raster.hpp":       ("modified", "modified"),
    "engine/src/gfx/raster.cpp":                  ("modified", "modified"),
    "engine/include/engine/gfx/gpu_scene.hpp":    ("modified", "modified"),
    "engine/src/gfx/gpu_scene.cpp":               ("modified", "modified"),
    "engine/include/engine/gfx/instancing.hpp":   ("modified", "modified"),
    "engine/src/gfx/instancing.cpp":              ("modified", "modified"),
    "engine/include/engine/asset/asset_store.hpp": ("modified", "modified"),
    "engine/src/asset/asset_store.cpp":           ("modified", "modified"),
    "shaders/scene.frag.hlsl":                    ("modified", "modified"),
    "demos/gltf_view/main.cpp":                   ("modified", "modified"),
    "scratch/make_lantern.py":                    ("new", "new"),
    "scratch/verify_619.cpp":                     ("new", "new"),
    "scratch/build_verify_619.sh":                ("new", "new"),
}

LISTING_LANG = {
    "scratch/build_verify_619.sh": ("bash", "shell"),
    "scratch/make_lantern.py": ("python", "Python"),
    "shaders/scene.frag.hlsl": ("hlsl", "HLSL"),
}

# name: (path, label, first line, last line) — both inclusive, matched whole.
SNIPPETS = {
    "images": ("engine/src/gfx/gltf.cpp", "describe_images",
               "        if (img.buffer_view != nullptr)",
               "        if (d.embedded()) { ++report.embedded_images; }"),
    "ref": ("engine/src/gfx/gltf.cpp", "texture_ref_of",
            "[[nodiscard]] gltf_texture_ref texture_ref_of(const cgltf_data* data, const cgltf_texture_view& view)",
            "    return ref;"),
    "fetch": ("engine/src/asset/asset_store.cpp", "load_model",
              "        const auto fetch = [&](const gltf_texture_ref& ref, texel_space space) -> texture_handle {",
              "        if (m.emissive_map.valid()) { ++out.emissive_maps_loaded; }"),
    "cut": ("engine/src/gfx/gltf.cpp", "cut_into_pieces",
            "    std::vector<std::uint32_t> local(from.vertices.size(), k_unnamed);   // this piece's names",
            "    close();"),
    "raster": ("engine/src/gfx/raster.cpp", "fill_triangle, once per fragment",
               "        microsurface surface = style.surface;",
               "                emitted = {emitted.r * t.r, emitted.g * t.g, emitted.b * t.b};"),
    "open": ("engine/src/gfx/raster.cpp", "fill_triangle, after the lights",
             "        if (style.env == nullptr)",
             "                direct.b - removed.b + ibl.b * reach + emitted.b};"),
    "hlslmr": ("shaders/scene.frag.hlsl", "main",
               "    const float3 mr = metallic_roughness_map.Sample(metallic_roughness_sampler, input.uv).rgb;",
               "    const float metal = metallic * mr.b;"),
    "hlslao": ("shaders/scene.frag.hlsl", "main, the ambient term",
               "    const float open = occlusion_map.Sample(occlusion_sampler, input.uv).r;",
               "    ambient_term *= 1.0f + occlusion_strength * (open - 1.0f);"),
    "hlslem": ("shaders/scene.frag.hlsl", "main, last",
               "    lit += emissive * emissive_map.Sample(emissive_sampler, input.uv).rgb;",
               "    lit += emissive * emissive_map.Sample(emissive_sampler, input.uv).rgb;"),
}


def _pin(path):
    return "scratch/l619_" + path.replace("/", "_")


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
    "Load a lantern straight out of Blender and Lesson 6.6's engine draws a black lump, because its four pictures are "
    "inside the file and only paths were read. This lesson reads the rest of a glTF material on both renderers: images "
    "from a buffer view or a data URI; a metallic-roughness map, which read through the sRGB curve makes highlights "
    "thirty times too bright; an occlusion map, which dims the sky and must not dim the sun; an emissive map with "
    "KHR_materials_emissive_strength; the base colour factor and the normal scale. A primitive over 65,536 vertices is "
    "cut into pieces a 16-bit index can name, for 0.33 % more vertices on a 127,073-vertex head, and a mesh without "
    "normals no longer wraps its indices past 21,845 triangles. The CPU and GPU agree to 1.5e-4 at the worst of 4,096 "
    "materials. 56 checks. Module 6 is complete.")

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>6.19 — The Rest of a Material · Build a Professional 3D Game Engine</title>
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
    <a class="prev-l" href="06-18b-compute-particles.html">
      <span class="dir">← Previous</span>
      <span class="ttl">6.18b — Compute Shaders: GPU Particles</span>
    </a>
    <a class="idx-l" href="../index.html">
      <span class="dir">Index</span>
      <span class="ttl">All lessons</span>
    </a>
    <a class="next-l" href="07-01-euler-angles.html">
      <span class="dir">Next →</span>
      <span class="ttl">7.1 — Euler Angles and Their Pathologies</span>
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
        with open(f"scratch/l619_body_{name}.html") as fh:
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
