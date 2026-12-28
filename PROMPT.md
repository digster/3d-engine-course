# Prompt Log

A running log of the prompts that shaped this project, newest last.

---

## 2026-07-16 — Project inception

> Work on the following prompt and save it as is in the project's claude file for the future -

Followed by the full **Master Prompt — "Build a Professional 3D Game Engine" (SDL3 + C++)**.

The master prompt is stored verbatim in [CLAUDE.md](CLAUDE.md) and is the binding
specification for this project. It is not reproduced here to avoid the two copies
drifting apart — CLAUDE.md is the single source of truth.

**Response:** The §9 first response — curriculum, repository layout, course-wide
conventions, the reusable HTML lesson template, and the C++ style guide. Delivered as
real files under `docs/` plus the repo meta files. Stopped before Lesson 0.1 as §9
requires.

**Decisions ratified in this session:**

| Decision | Choice |
|---|---|
| World handedness | Right-handed, Y-up, −Z forward |
| Software rasterizer NDC | Matches SDL_GPU exactly (+Y up, z ∈ [0,1]) |
| First-response delivery | Real files + chat summary |
| Version control | `git init`, assistant never commits |
| SDL3 acquisition | CMake `FetchContent` at a pinned tag |

---

## 2026-07-16 → 2026-07-18 — Lessons 0.1 through 1.1

Not logged at the time. These sessions were driven by the §9 lesson-advance protocol
(`next` and equivalents) rather than by substantive new instructions; the record of what
each produced lives in `memory/2026-07-16.md` and in STATE.md's `completed` list.

---

## 2026-07-18 — Lesson 1.2

> use STATE.md and the project's claude instructions to work on the next.

**Response:** Lesson 1.2 — Input: State vs Events, produced as real files per §9. The
input subsystem (`src/core/input.{hpp,cpp}`), the `main.cpp` frame reorganisation, the
CMake change for a second translation unit, and the lesson page with five SVG diagrams
and an interactive level-versus-edge widget.

**Decisions made in this session (flagged for ratification):**

| Decision | Choice | Rationale |
|---|---|---|
| Where input lives | `src/core/`, not the `src/platform/` that ARCHITECTURE.md had planned | No platform layer exists until Module 5; input is a state cache, not a device driver. Revisit at the Module 5 refactor. |
| Code listings | Spliced from the real source files at publish time via `<!--INCLUDE:path-->` markers | A hand-copied listing is how a lesson drifts from `src/` — the §8 continuity bug. |
| Interactive widgets | First one introduced here (the CSS was already in the template) | §7 encourages them where they materially aid intuition; edge-vs-level is a timing idea that a still diagram can only half-show. |
| Deliberate defect retained | Demo movement stays per-frame, not per-second | It is exactly what 1.3 exists to fix, and it is more convincing on screen than in prose. |

## 2026-07-18 — Shared script region (tooling)

> The trailing `<script>` block in each lesson page under docs/lessons/ is duplicated per file
> (required — pages must be self-contained) but nothing propagates it, and it has drifted.
> [Details of the drift across 00-04 / 00-06 / 01-01 / 01-02, with 01-02 named as the canonical
> superset.] Task: (1) add the canonical script to lesson-template.html, reconciling to the
> superset; (2) extend apply-shared-css.py to stamp a SHARED-SCRIPT region, keeping --check and
> the inline-`fill=` lint, considering a rename to apply-shared.py; (3) add markers to the 8
> lesson pages plus index/conventions/cpp-style/math-toolbox and stamp; (4) verify over HTTP in
> a real browser (Playwright, not the preview pane) that cpp/cmake/bash highlighting still works
> on 00-04, 01-01 and 01-02, the theme toggle works, and no console errors appear.

**Response:** Renamed to `apply-shared.py` and generalised it to a `Region` dataclass covering
`SHARED-CSS` (unchanged extraction, byte-identical behaviour) and `SHARED-SCRIPT` (extracted from
the template's own markers). Stamped all 12 pages; verified in Chromium.

**Corrections to the brief, flagged for ratification:**

| Finding | Action taken |
|---|---|
| `lesson-template.html` already held a **richer** script than 01-02 — full C++20 keyword set, HLSL types, `lang-hlsl`/`lang-c`/`lang-sh` dispatch. 01-02 is not the superset. | Built the true union: template's breadth + 01-02's SDL `Uint*`/`Sint*` types, `defined`/`override`/`final`, and the `::` rule. |
| A **literal** union would regress 12 pages: 01-02 files `bool char int long unsigned void` as keywords, the template as types, and `kw` is checked before `ty`. | Kept the template's classification; folded in only genuinely-absent words. Verified in-browser that `int`/`bool`/`Uint8` still render `.tok-t`. |
| 01-02's `::` shell-comment rule is **unanchored**, so `--target SDL3::SDL3 --config Release` renders as a comment. | Re-anchored to line start, capture groups renumbered, unit-tested in `node` before stamping. |
| Lesson STATE-block manifests still name `apply-shared-css.py`. | **1.2's updated** on a follow-up "ok update it" — it is the live resume key, so a dead filename there is a hazard. 00-01…01-01 left as history: the rename postdates them. Rule: only the newest lesson's STATE block tracks reality. |

> what about STATE.md?

**Response:** The one-line rename was the smallest part of it, and the question surfaced a real
bug. `lesson-template.html` carried `SHARED-SCRIPT` markers but had **never** carried
`SHARED-CSS` ones — those were hand-added to the 12 pages. Since a lesson is authored by copying
the template, Lesson 1.3 would have inherited script propagation and silently missed CSS
propagation (reported only as a `skip` line). Wrapped the template's `<style>` in markers, which
made the tool's two extraction paths pointless: collapsed both onto one marker-based
`Region.find()`, deleting `STYLE_RE`, the `Callable` field and both `_extract_*` helpers.
`--check` staying clean across the refactor proves extraction is byte-identical.

STATE.md itself gained `docs-tooling` and `docs-verify` convention entries — it is the resume
key, so without them a session picking up 1.3 would have quietly reintroduced the drift this
session removed.

---

## 2026-07-18 — Lesson 1.3

> next

**Response:** Lesson 1.3 — Frames, Delta Time, and Why Naive Loops Lie. The `clock`
subsystem (`src/core/clock.{hpp,cpp}`), a demo rebuilt around three time-scaled
behaviours with runtime vsync and throttle controls, and the lesson page with five SVG
diagrams and an interactive explicit-Euler widget.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Clock ceiling | `dt()` clamped at 0.25 s by default, with `raw_dt()` and `was_clamped()` alongside | The clamp is a deliberate lie; a system that distorts reality to stay safe should be able to say so. A profiler reading the clamped value would report a healthy frame during a stall. |
| Absolute time type | `Uint64` nanoseconds; only the delta becomes `float` | Verified by compiling it: a `float` seconds counter stops advancing entirely after ~24 h of uptime. |
| Demo default | vsync **off** | Honest default for an instrument. With vsync on, only one frame rate exists and the bug under study is invisible. |
| Physics in the demo | Perfectly elastic bounce, explicit Euler | Restitution 1.0 means the integrator is the *only* thing that can change the ball's energy, so the error is unambiguous — and at 20 fps it throws the ball out of the window in three bounces. |
| Scope held back | Semi-implicit Euler shown numerically but not adopted; integrators deferred to Module 7 | It is still first-order and still frame-rate dependent, so it does not solve 1.3's problem and would pre-empt a lesson that does it properly. |

---

## 2026-07-18 — Lesson 1.4

> next

**Response:** Lesson 1.4 — The Fixed Timestep with Interpolation, Derived. The `fixed_step`
accumulator (`src/core/fixed_step.{hpp,cpp}`), the main loop's final form, a three-box
demo comparing variable-dt / fixed-raw / fixed-interpolated motion, and the lesson page
with four SVG diagrams and an interactive interpolation widget.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Lesson structure | Three broken attempts in sequence, each fixing what the last one broke | The sequence *is* the understanding. A reader who has felt attempt one run at half speed will not later mistake the fixed timestep for the whole answer. |
| Accumulator as a class | `fixed_step` owns the subtraction | The invariant is maintained by one line; inline, skipping it hangs the app inside a single frame with no output. |
| Step-cap behaviour | Drain the excess whole steps, don't just return | Returning leaves `alpha > 1`, so the renderer starts extrapolating exactly when the machine is already struggling. |
| Demo box motion | Bounces, never wraps | Wrapping is a teleport, and interpolating a teleport slides the box backwards across the screen. Kept as Exercise 1.4.4 rather than shipped as a bug. |
| Determinism claim | Explicitly scoped to same-binary/same-machine | Cross-platform float determinism needs far more (FMA, x87, libm, vectorisation). Overclaiming here is how people ship broken lockstep. |
| Figure 3 | Rebuilt to plot lag-over-time rather than position offset | The "one step behind" offset is ~7 px at honest scale and reads as noise; plotting the lag itself makes the identical claim unmissable. |

---

## 2026-07-18 — Lesson 1.5

> next

**Response:** Lesson 1.5 — The Framebuffer: Your First Owned Pixels. The `gfx::framebuffer`
CPU pixel buffer, streaming-texture presentation with row-wise upload, the demo redrawn
entirely into our own memory, and the lesson page with four SVG diagrams and an
interactive 2-D-to-1-D index widget.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Framebuffer size | 320×180, scaled 4× to the window | Every pixel becomes a visible 4×4 block, so `put_pixel` has consequences you can see — and fixed internal resolution is a real shipping technique that also makes window resize free. |
| Upload path | `SDL_LockTexture` + row-by-row copy | SDL's docs prefer locking for streaming textures, and it makes the pitch lesson concrete: the driver's row stride may exceed `width × 4`. |
| Pixel format | `ARGB8888`, built with shifts, never byte writes | Keeps us in the packed-integer view, so the format matches on big-endian too and endianness stays out of the engine until Module 6's image loader. |
| API shape | `put_pixel` bounds-checked, `row(y)` the documented fast path | Safe-only forces slow code; fast-only forces every caller to be perfect. Measured the gap (5–15×) rather than asserting it. |
| Performance claims | All measured, and one corrected | A first benchmark showed row/column order made no difference; the cause was measuring through `put_pixel`, whose overhead hid the 10.9× cache effect. Written up as a pitfall and an exercise. |

---

## 2026-07-18 — Lesson 1.6

> next

**Response:** Lesson 1.6 — Colour, and an Honest Teaser of sRGB. The `gfx::colour` module
(exact sRGB transfer functions, a 256-entry decode LUT, `mix_encoded` vs `mix_linear`),
`pack_argb` relocated from `framebuffer.hpp`, the demo rebuilt as a comparison board, and
the lesson page with three SVG diagrams and an interactive display-calibration test.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Scope | Correct mixing functions, but **not** a linear pipeline | §3.5 says so explicitly. A real linear renderer needs a float framebuffer, headroom above 1.0 and tonemapping — Module 6. Implying the problem was solved would be worse than leaving it open. |
| `pack_argb`'s home | Moved to `colour.hpp`; framebuffer includes colour | The dependency belongs that way round. It was in the wrong file for the honest reason that 1.5 had nowhere else to put it. |
| Demo construction | One `draw_ramp` taking the mix rule as a function pointer | The two sides of a comparison must differ in exactly one thing, or you are comparing code paths rather than rules. |
| Alpha | Never converted, in either mixing rule | Alpha is coverage — a fraction of area, already linear. Converting it makes 50% behave like 20%, and the bug can hide for months because nothing composites yet. |
| Numbers | Every figure derived in Python, then reproduced by a 24-assertion C++ harness | The engine prints the two headline numbers at startup, so a build disagreeing with the prose is a real signal rather than a rounding difference. |

---

## 2026-07-18 — Lesson 1.7

> next

**Response:** Lesson 1.7 — 2D Vectors, Geometrically. `src/math/vec2.hpp` (header-only),
a demo pairing a live dot-product visualiser with a normalisation race, and the lesson
page with five SVG diagrams and a drag-to-explore widget.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Dot-product derivation | Via projection onto the axes, **not** the law of cosines | The brief bans assumed trigonometry beyond basics. The chosen route needs only "shadows add" and "components are projections", and it explains *why* the formula looks like that. |
| `vec2` is header-only | Yes, with the argument made in the lesson | Small, hot, stable code must be inlinable. The recompilation cost is named, and it is explicitly not a general licence. |
| Zero-vector normalisation | Returns `(0,0)`, presented as a choice | There is no correct answer, only a safe one. `normalised_or()` exists for callers who need a direction to exist. |
| Worked numbers | 3-4-5 triangles throughout | Checkable by hand. Cost a Figure 4 redraw, since a 4.8 shadow on a length-5 arrow overlaps almost exactly — solved with an offset dimension bar rather than by changing the numbers. |
| Line drawing | Local to `main.cpp`, debt flagged | A vector lesson must draw arrows. Lesson 2.1 derives DDA properly and moves it into `gfx/`. |

---

## 2026-07-18 — Lesson 1.8

> Based on the STATE and the project's claude instructions, work on the next.

**Response:** Lesson 1.8 — Checkpoint: Pong, the last lesson of Module 1. A complete
playable game in `src/game/pong.{hpp,cpp}`, `reflect()` added to `vec2.hpp`, `main.cpp`
reduced to a host, and the lesson page with seven SVG diagrams. Module 1 complete: the
three living pages (index, conventions, math-toolbox) reissued at the boundary.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Where Pong lives | A new `src/game/` directory, three modules before Module 5 needs it | The refactor's difficulty is decided entirely by how many wrong-way dependencies accumulate first. Zero of them makes it a rename. The test for engine-ness: *could a different game use this unchanged?* |
| The new idea for a "consolidation" lesson | Swept collision — collision as a fact about an **interval**, not an instant | A checkpoint still needs a spine. This is the first lesson where anything can *hit* anything, so it is the first place the discrete-sampling failure can exist at all — and it recurs as aliasing (M2), texture shimmer (M3) and shadow acne (M6). |
| The naive test | **Kept in the shipped code**, behind `state::swept_collision`, toggled with `[K]` | Pedagogy §5 requires showing the artifact. A bug you can summon on demand teaches more than one you can only describe — and the toggle makes the two rules differ in exactly one thing. |
| Demonstrating tunnelling | Reuse 1.4's existing `[1-4]` sim-rate keys | At 10 Hz the opening serve tunnels immediately; at 60 Hz it is unreachable. No new controls, and it makes the fixed timestep the *cause* rather than a separate topic. |
| The headline claim | `\|v_axis\|·h < size_a + size_b`, tabulated per sim rate | At 60 Hz the safe ceiling is 480 px/s and the ball caps at 260 — the bug is not merely untested but **unobservable**, which is a sharper statement about test suites than any amount of exhortation. |
| Paddle bounce | Angle from hit position, **not** an honest `reflect` | A mirror paddle conserves `v.y` for the whole match, so no player can place a shot and there is no game. Exercise 1.8.1 has the student break it and diagnose it. The lie is documented, which is what separates a design decision from a bug. |
| Wall bounce | The general `reflect()` even though a sign flip would do | Same cost (`constexpr`, folds to a negation), and it is the form that survives Exercise 1.8.4's angled wall. Worked example 2 shows a 45° wall turning a vertical drop horizontal — something no component negation can produce. |
| Randomness | Hand-rolled xorshift32 **inside the state**, not `SDL_rand` | `SDL_rand` exists and works (verified in `SDL_stdinc.h`), but keeps state in a hidden global — which would mean the simulation is not a function of its inputs, and replays and determinism die silently. |
| Code listings | Spliced from the real files by a script (`@@LISTING:path@@`) | §8 demands zero placeholders and that every listing compile at its point in the course. Splicing makes drift impossible rather than unlikely, and gets the HTML escaping right every time. |
| Verification | A throwaway harness in the scratchpad, not a test suite in the repo | Testing is Module 9's lesson; adding a framework now would spoil it. The harness proved every number in the lesson, and found that two of its own first assertions were wrong rather than the code. |

**Bug found and fixed along the way:** the KaTeX loader sat *below* `<!-- SHARED-SCRIPT:END -->`
in the template, so `apply-shared.py` never propagated it — every lesson shipped without a maths
renderer. It stayed invisible for six lessons because raw TeX is *also* the documented
CDN-unreachable fallback, and because lessons 1.1–1.7 contain no display math at all. 1.8 is the
first lesson with equations and the first to catch it. Moved inside the region; the duplicate
standalone copies in `conventions.html` and `math-toolbox.html` removed so those pages do not
load KaTeX twice.

---

## 2026-07-21 — Lesson 2.1

> next

**Response:** Lesson 2.1 — Lines: DDA, then Bresenham, the first lesson of Module 2.
`src/gfx/raster.{hpp,cpp}` with three line routines, `main.cpp` rebuilt as an octant-fan
demo with a magnified pixel inspector, and the lesson page with six SVG diagrams. Also
fixed a text-vs-shape defect class by adding `docs/_template/check-page.js`.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| The lesson's spine | Derive the midpoint decision, then **scale it into integers** | The scaling step ("the only uses are order-preserving, so multiply until the fractions vanish") is the transferable idea; it returns as fixed-point sub-pixel precision and depth encoding. Bresenham is the example, not the point. |
| The performance claim | **Measured, and it contradicted the textbook** | DDA is ~2.2× faster than the compact Bresenham on an M4 Pro. Isolated the cause: two data-dependent branches, not the floats — swapping `lround` for truncation changes nothing, and a one-branch Bresenham recovers most of the gap. Reported honestly rather than repeating folklore. |
| Which routine ships | **Bresenham anyway**, with the number written down | Exactness (integers are bit-identical across machines; 1.8 established floats are not), and its error term *is* 2.2's edge function. Modelling "we chose the slower one, here is why, disagree if you like" is worth more than being right about nanoseconds. Exercise 2.1.3 invites the opposite call. |
| Generalising to 8 octants | Derive octant 1 rigorously, present the compact form, then **verify** rather than re-derive | The fused sign bookkeeping teaches nothing. Flagged as a simplification per §10 and backed by an exhaustive check against a reflect-in/out reference over 1600 lines. Added a one-line termination proof, which *is* worth deriving. |
| Ties | Proved a small theorem: a tie exists iff `major/gcd` is even | Verified exhaustively (23,103 lines; 7,692 asymmetric; zero disagreements). It explains *why* 2.2 needs a fill rule, which turns a piece of trivia into the bridge to the next lesson. |
| Keeping the broken routine | `draw_line_naive` ships, switchable at run time | Same reasoning as Pong's naive collision test: a failure you can summon beats one you can only describe. The demo colours steep spokes differently so the artifact is *diagnosable*, not just visible. |
| Pong | Preserved on <kbd>Tab</kbd> rather than deleted | Losing a working deliverable would be a regression. Two demos in one binary is deliberately awkward — that awkwardness is the argument for Module 5's `demos/` split. |
| Demo construction | The inspector reads back the **real** routine's output | A diagram generated by different code from the thing it documents will eventually lie about it. |

**Tooling added:** `docs/_template/check-page.js` — highlighter round-trip, KaTeX *positive*
signal, and three SVG geometry checks. The new one is **text-vs-shape**: sample points along every
stroke and test them against text boxes. It caught this lesson's Figure 4 (threshold label sitting
on the sawtooth), and running it over the back catalogue found ten pre-existing instances
(1.5 ×2, 1.6 ×3, 1.7 ×4, conventions ×1) — reported, not silently folded into this lesson's scope.
Two false positives are designed out of it: `<defs>` arrowhead paths, and `.grid` graph paper
(whose class sits on the wrapping `<g>`, so `getAttribute` on the `<path>` returns null).

---

## Session — Clearing the back-catalogue diagram defects (2026-07-21, later)

**Prompt:** Fix the ten pre-existing text-on-shape defects that `docs/_template/check-page.js`
(added in 2.1) found in already-published lesson pages — each a label sitting on a line or curve.
Reproduce by serving `docs/` and running the checker in real Chromium (Playwright, not the preview
pane); require `pass: true` on `svgTextOnShape`. Fix by moving labels into clear space, adding a
short leader where a label must stay near what it annotates (see 2.1 Figure 1 for the pattern);
prefer the empty quadrant per `_template/README.md`. Do not move diagram geometry, hard-code
colours, or put `fill=` on an SVG `<text>`. Re-run `apply-shared.py --check`, re-verify each page,
and eyeball a screenshot of each edited figure — the checker cannot see a label on a filled
`<rect>`. Do not renumber or restructure any lesson.

**Outcome:** all eleven defects fixed (ten text-on-shape + conventions' `+y`/`up` overlap) across
`conventions.html`, 1.5, 1.6, 1.7 and 1.8. Diff is label coordinates, explanatory comments, and one
leader line. All six pages `pass: true`; `apply-shared.py --check` clean; every edited figure
eyeballed in light and dark. A full 19-page sweep surfaced further pre-existing defects (0.3, 0.6,
1.2 text-on-shape; 0.1/0.2 duplicated KaTeX block) — reported, not folded into this scope.

---

## 2026-07-21 — Lesson 2.2

> next

**Response:** Lesson 2.2 — The Triangle: Edge Functions. `edge_function` and `fill_triangle`
added to `src/gfx/raster`, a demo with a half-plane view and a coverage counter, and the
lesson page with five SVG diagrams. Also fixed a duplicate KaTeX loader in lessons 0.1 and
0.2 that my 2.1 change had created.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Framing | Not "how to fill a triangle" but **"inside = three independent yes/no questions"** | The independence is the whole point — it is why edge functions beat scanline filling, why this parallelises, and why GPUs do it. Stated up front in §1 and paid off in the exercises. |
| `fill_triangle` and winding | **Accepts either**; measures the area once and orients the test | Module 2 rasterises in framebuffer space where the y-flip reverses the sign relative to `CCW = front`. A fill that silently dropped backwards triangles would be indistinguishable from a bug. Culling is 3.4's, in NDC. |
| The sign convention | **Measured, then stated**, with the NDC-vs-screen reconciliation spelled out | `(5,0),(0,10),(10,10)` → −100. This is the single most likely place to ruin someone's next six months, and it is the exact case the master prompt §10 says to pin down rather than assume. Also recorded in conventions.html. |
| Showing the fill rule | A **coverage counter**, not colours | A pixel drawn twice looks identical to one drawn once — the defect is invisible *because* the second write lands on the first. Count the operation instead of inspecting the result. Generalised into a callout. |
| The demo's quad | **Axis-aligned, split by its 45° diagonal** — after the rotated version showed only 3 red pixels | Double-draws only hit pixels whose centres are exactly on the seam. A rotated seam loses 2–3 stray pixels (dismissible as noise); a 45° one loses all 40. And axis-aligned splits are what real geometry is made of, so the catastrophic case is the common case. Written up as a warning rather than hidden. |
| The all-important check | Not "it looks right" but **exactly-once coverage**, plus a half-open boundary of exactly 73 px | 37 + 37 − 1. When a harness assertion failed I checked which was wrong — it was my assertion ("the rule never drops a pixel"), not the code. The correct property is more informative than the one I first wrote. |
| Scope | Barycentric coordinates **foreshadowed, not taught** | They fall out of §3.3's area reading, and the sum-to-total identity is given as a debug assertion — but normalising them and taking the consequences seriously is 2.3's whole job. |

**Continuity note.** `main.cpp` was rewritten again, so `[Tab]` now cycles three demos rather than
two. Lesson 2.1's listing of `main.cpp` remains the correct snapshot *as of 2.1* — the codebase is
a single evolving tree and each lesson's listings are its historical record (ARCHITECTURE §1). The
growing awkwardness of three demos in one binary is deliberate and is called out in the lesson as
the accumulating argument for Module 5's `demos/` split.

**Bug fixed along the way.** Lessons 0.1 and 0.2 carried their own standalone KaTeX loader below
the `SHARED-SCRIPT:END` marker, so after 2.1 moved the loader *inside* the shared region they had
two — loading KaTeX twice and running `renderMathInElement` twice over the same body. Found by the
background task's sweep, fixed the same way as `conventions.html` and `math-toolbox.html`. All 20
pages now carry exactly one.

---

## 2026-07-22 — Lesson 2.3

> next

**Response:** Lesson 2.3 — Barycentric Coordinates from Signed Areas. `struct barycentric` and
`barycentric_at` added to `src/gfx/raster`, two new triangle views (weight ramp, iso-line grid)
with a mouse probe, and the lesson page with three SVG diagrams.

**Decisions made in this session:**

| Decision | Choice | Rationale |
|---|---|---|
| Framing | **"Derived, not defined"** — the rasterizer already computes these numbers and throws two thirds of the information away | Matches the curriculum's own blurb, and it is true: 2.2 uses the edge functions' signs and discards their magnitudes, which were areas. The lesson adds one division, not a computation. |
| The property to teach as central | **Reconstruction**, not sum-to-1 | A rotated pairing still sums to 1 — verified, it reconstructs (5.2, 5.8) instead of (5, 5). So the sum has almost no diagnostic power while reconstruction has complete power. Generalised into a habit: prefer the invariant that *determines* the answer over one that *constrains* it. |
| Scope against 2.4 | Coordinates only; **attributes deferred** | 2.4 owns "colour, then UVs, then anything". So 2.3's demo visualises the *coordinate* (a w0 ramp, an iso-line grid) rather than blending three vertex colours, which would be 2.4's job and would need 1.6's linear-light care. |
| Where the weights are computed | A standalone `barycentric_at`, **not** folded into the fill loop | Keeps 2.3 about the idea. Exercise 2.3.3 asks the student to make it incremental and to measure whether stepping floats drifts — which is 2.4's actual implementation problem, previewed. |
| Uniqueness | Stated and proved (3 coefficients, 3 conditions) | Students otherwise file barycentric interpolation under "a reasonable blend". It is the *only* affine one, and saying so changes how the next four lessons read. |
| Precision | **Measured, both halves reported** | Worst \|sum−1\| = 2.4e-7 *and* bitwise 1.0f only ~85% of the time. The first number alone would suggest "close enough to compare"; the second is why you must not. |

**Two things caught by tooling, both worth noting.** `apply-shared.py`'s lint caught an inline
`fill="var(--axis-z)"` on an SVG `<text>` — the exact trap LEARNINGS documents, where CSS silently
overrides the attribute. And `check-page.js` caught two Figure 2 labels sitting on the sub-triangle
boundaries; fixed by computing each region's **centroid** from its vertices rather than placing the
labels by eye, which is the same discipline 2.2's Figure 1 needed.

---

## 2026-07-23 — Lesson 2.4

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md` → `next: 2.4 — Interpolating Attributes Across a Triangle`, with the two
requirements 2.3 recorded: fold the weights into the fill loop while keeping **biased** (coverage)
and **unbiased** (interpolation) values apart, and blend in **linear light**.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| How to keep biased and unbiased weights apart | **One set of accumulators, one integer subtraction** | The bias is a known constant per edge (0 or −1) sitting in an *exact* integer, so `E = accumulator − bias` recovers the true value with no second walk, no re-evaluation and no drift to unwind. Coverage and interpolation then read the same three numbers one line apart, which is the clearest possible statement that they are different questions. |
| How to demonstrate the bias | **Derive its magnitude; show that the damage is unsamplable** | The displacement is `1/‖e‖` px — 0.088 on the demo triangle. Sweeping the stripe frequency gave wrong-pixel counts of 4, 0, 0, **15**, 4, 0 with the error never changing. So the demo sweeps the band count live rather than showing one fixed impressive number, and the lesson teaches *derive the magnitude, do not look for it*. |
| The float-drift argument | **Walked back after measuring** | I expected float-stepped weights to drift visibly. Measured 4.94e-6 over 4,000 adds = 0.0013 of a colour level. The honest case for integers is exactness, reproducibility and equal cost — not an artifact. Recorded in LEARNINGS.md: overselling a real principle with a symptom the student cannot reproduce teaches them to distrust the principle. |
| Where to put the attributes | **`struct vertex`, for correctness** | Reorientation swaps two vertices; swapping loose coordinates and forgetting loose colours yields the right shape in the right place shaded one corner out of step, for one winding only. A struct plus `std::swap` makes it unwritable rather than documented. |
| Shipping the wrong blend | **`blend_space::encoded`, defaulting off** | Third time this bargain has been made (2.1's `draw_line_naive`, 1.8's naive collision). The wrong option must be asked for by name; the right one is what you get by not thinking. |
| Generalising the loop | **Deliberately not yet** | The demo's uv fill is a second copy of the loop. Two copies is not evidence; four would be. Module 3 grows `vertex` as attributes earn their place, Module 4 hands it to GPU varyings — a general mechanism written now would be designed against guesses and deleted unread. |
| The `pow` cost | **Measured, bounded, deferred** | 232 µs/triangle = 11.2 ns/px = 11.5× the flat fill, nearly all in `linear_to_srgb`. A 4096-entry table is under 0.4 levels of error everywhere. Left as Exercise 2.4.3 — optimising 232 µs inside a 16.6 ms budget is optimising by reflex, which Module 3's profiling lesson exists to teach against. |

### Verification

A scratch harness produced every number in the lesson (18 checks, all passing), and the demo was
rendered **headlessly** by `#include`-ing `main.cpp` into a scratch translation unit — its helpers
live in an anonymous namespace — so the screenshots came from the shipped code. It printed the
predicted 156 and 85 before any of the prose was written.

Two mistakes `check-page.js` could not see, both caught by actually looking at the figures:
Figure 4's iso-lines sprawled outside the triangle (the exact defect 2.3's demo had to fix), and
Figure 1's value label crossed a dashed bar. Fixed by computing the iso-line endpoints **on the
triangle's edges** instead of eyeballing them.

---

## 2026-07-24 — Lesson 2.5

> next

Resumed from `STATE.md` → `next: 2.5 — Matrices as Basis Transforms`, honouring the two standing
instructions it recorded: derive the matrix from *where the basis vectors land*, and **do not**
introduce homogeneous coordinates.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| How to store a `mat2` | **Two `vec2` columns**, not `float[4]` | The columns are the images of the basis vectors — the whole lesson — so the type makes the idea structural. Column-major layout then falls out for free (which is what SDL_GPU and HLSL want, so no transpose at the Module 4 boundary), and the arithmetic can be written as its own derivation: `c0*x + c1*y` and `{a*b.c0, a*b.c1}`. The row-times-column form compiles the same and cannot be checked by reading it. |
| Whether to fix translation | **No — leave it broken, loudly** | `T(origin) = origin` falls out of the scaling rule with `c = 0`, so no 2×2 can translate. Stated, proved in one line, and left open on purpose: 2.7 earns the fourth component from this gap, and Exercise 2.5.3 has the student rotate about a point the painful way first. |
| How to demonstrate non-commutativity | **Draw both orders at once** | The demo ghosts the reversed composition as a gold outline, so turning the angle makes the two shapes visibly separate. A mode you flip between would make the reader hold two pictures in memory; overlaying them makes the difference the thing you are looking at. |
| Whether to trust the determinant | **Measure it with our own rasterizer** | Fill the transformed unit square with `fill_triangle`, count lit pixels, compare against `side²·|det|`. Identity/scale/shear exact, rotation −0.26%. Also forced an honest note about *why* the residual exists (pixel centres → error scales with perimeter → falls as ~1/side), which became Exercise 2.5.4. |
| The demo glyph | **An F** | A blob or a circle is symmetric and cannot show a reflection — and reflection is the entire point of the determinant's sign. |
| Where the y-flip lives | **One function, `to_screen`** | `mat2` is y-up (maths convention, rotation is CCW); the framebuffer is y-down. Baking the flip into the matrices would leave "which way does `rotation()` turn?" permanently ambiguous. One minus sign at the boundary, which 2.11 will name. |

### Verification

A scratch harness covered seven areas (all passing) and supplied every number in the lesson: the
worked example, `R(a)R(b) == R(a+b)` over 1,716 pairs, `det ≡ edge_function` over 28,561 matrices,
the pixel-counted areas, both composition orders, the zero-determinant collapse (all 1,681 sampled
inputs land on one line), and reflection reversing signed area. The demo was rendered headlessly by
`#include`-ing `main.cpp` into a scratch TU, so screenshots came from shipped code.

**A defect the tooling could not see, for the second lesson running.** The lattice loop skipped
`i == 0`, dropping the images of `x = 0` and `y = 0`, so the origin cell read as double size and the
unit square appeared not to line up with the grid — the exact opposite of what the figure argues.
`check-page.js` was green. Found by screenshotting the view. Now recorded in LEARNINGS.md as a
standing budget item rather than a thing to remember.

---

## 2026-07-25 — Lesson 2.6

> next

Resumed from `STATE.md` → `next: 2.6 — Building mat4 by Hand`, with its two standing instructions:
build `mat3` first so the idea carries over with nothing new to learn, and build `mat4` as "a `mat3`
plus a spare column", show the spare column does nothing, and **stop** — 2.7 is where `w` earns its
keep, and the payoff dies if the gap closes early.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| How much to re-derive in 3-D | **Almost nothing** | Lesson 2.5's argument never counted the axes, so every rule held. The lesson says so explicitly and spends its length on the two things that *are* new: rotation needing an axis, and the inert fourth column. Re-deriving would have implied the 2.5 proof was weaker than it is. |
| How to teach the three rotations | **From the cycle x → y → z → x** | Rotating about an axis turns the next two, one toward the other. That is why `R_y`'s minus sign sits below the diagonal while the other two have it above — the cycle wraps, but the matrix lists x's row above z's. Deriving it takes thirty seconds and is right; copying the shape of the other two is faster and wrong. |
| How to show non-commutativity | **Use a point lying on one of the axes** | `(1,0,0)` is unmoved by `R_x`, so doing `R_x` first provably wastes it and only the second rotation acts. One of the four steps doing literally nothing makes the asymmetry obvious rather than arithmetic. |
| How to verify "volume factor" | **Count lattice points inside the transformed unit cube** | The 3-D analogue of 2.5's pixel counting, and much tighter (0.00–0.01% at 120 steps/unit, since that is millions of samples). It also gave `inverse(mat3)` a real job — a point is inside iff `M⁻¹p ∈ [0,1)³`. |
| Whether to explain `w` | **No — diagnose and stop** | The lesson ends on the precise diagnosis: a matrix can only scale each column by a component of the input and add, so adding a *constant* needs a component that is always the same number. Naming the mechanism without assigning the value keeps 2.7's four questions (Exercise 2.6.4) intact. |
| Where to put the cube demo | **In `main.cpp`, making it five demos and 1,600+ lines** | STATE said the accumulating awkwardness *is* the Module 5 argument and should stay loud. The lesson now points at the file explicitly, so the listing's length is evidence rather than an accident. |

### Verification

A harness covering six areas, all passing, supplied every number: the worked example,
`rotation_z`'s top-left 2×2 matching `mat2` over 121 angles, the lattice-counted volumes,
`M * inverse(M) == I` over 300 matrices, the 4×4's exactly-zero displacement, and 500 matrices none
of which moved the origin.

**Two real defects.** `mat3::inverse` was wrong on first writing — transcribed straight into
column-stored members, two of nine cofactors used the wrong component. The rewrite names elements
in written notation first, fixing the class rather than the instance; the `M*inverse(M)==I` check
caught it immediately. And Figure 1's vector walk was drawn collinear with the x axis in dim grey,
making it invisible — the third lesson running where `check-page.js` was green over a diagram that
failed to make its argument. Both now in LEARNINGS.md.

---

## 2026-07-26 — Lesson 2.7

> next

Resumed from `STATE.md` → `next: 2.7 — Homogeneous Coordinates and What w Really Means`, which
specified the spine precisely: open with 2.6's diagnosis verbatim, answer four questions (set up by
Exercise 2.6.4), keep points-vs-directions as the through-line, and make the milestone "2.6's demo
starts working with no change to `mat4.hpp`".

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| How to justify `w = 1` | **As the multiplier on the translation column** | "Because the arithmetic works" is not an argument. Measuring what other values do — `w` of 0/0.5/1/2 applies none/half/one/two of the offset — shows 1 is *forced*: it is the only value that applies `t` exactly once. That reframes `w` from a convention to a quantity. |
| How to sell `w = 0` for directions | **Show the error scaling with distance** | 10.77 → 107.70 → 1077.03 as the object moves ×1/×10/×100. The error *equals* the translation, so the bug is invisible at the origin and ruinous in a real level — the worst possible detection profile, and a much stronger argument than "directions are different". |
| How far to go on perspective | **Name it, show four numbers, stop** | Bottom row `(0,0,−1,0)` gives `x/w` = 1.0, 0.5, 0.2, 0.1 at increasing depth. That is enough to show `w` is not bookkeeping. Deriving projection here would spend 2.10's lesson and skip the similar-triangles argument that makes it inevitable. |
| Named constructors vs separate types | **`point()` / `direction()`, not two types** | The type-safe design does eliminate the bug at compile time, but roughly doubles the maths library's surface and collapses at the GPU boundary anyway. Exercise 2.7.5 argues the other side properly rather than the lesson pretending it is settled. |
| What the demo should show | **Two cubes, opposite composition orders** | `translation(-p)*R` spins in place; `R*translation(p)` orbits. That is Exercise 2.5.3 answered on screen *and* Lesson 2.5's "order matters" with translation finally in play. `[W]` collapses both onto the origin — 2.6 reproduced in one keystroke — and `[N]` breaks only the direction arrows while leaving the cubes perfect, which is why that bug survives review. |

### Verification

Five harness sections, all passing, supplied every number: the `w` multiplier table, the direction
error scaling, 40 affine compositions leaving the bottom row exactly `(0,0,0,1)`, 2.6's failing case
now moving exactly 1.2, and rotate-about-a-pivot preserving the pivot and distances.

**A diagram defect, for the third lesson running.** Figure 1 drew a room before and after moving,
with a lamp that should move and an arrow that should not — but both rooms were drawn identically,
so relative to the room nothing changed and the reader had to trust the labels. `check-page.js` was
green. Fixed with an identical ruler under both copies. Generalised in LEARNINGS.md: a before/after
figure needs something in it that provably did not change.


## 2026-07-27 — Lesson 2.8

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md` → `next: 2.8 — The Space Chain: Model to World`. STATE specified the spine:
make the real subject a *discipline* (always know which space a coordinate is in), build the first
`model → world` link, introduce a `transform` struct, derive the `T·R·S` order rather than assert
it, and carry one vertex through by hand with a space-chain diagram annotated with real numbers.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| How to justify the T·R·S order | **Derive it from three sentences about meaning** | Scale is along the object's own axes, rotation about its own origin, translation is a world statement — each sentence forces one factor's position. A derivation the student can re-run beats a mnemonic they can transpose. |
| How to prove "deformed" vs "moved" | **Measure the angle between transformed axes** | The projection can make a rigid object look sheared. Transforming `x̂`/`ŷ` as directions and checking the dot product is zero is a test that reads off the matrix and cannot be fooled by the view. |
| Which objects to put in the scene | **One that breaks, two controls** | A uniform-scale post and an un-rotated plinth are *bit-identical* under the wrong order. Showing that two of three objects look perfect is the whole point: it is why the bug ships. |
| `parent_from_local` vs `world_from_local` | **`parent_from_local`** | Module 5's hierarchy widens "parent" without changing a character; naming for the world today would force a rename or leave a lie. Not speculative generality — no hierarchy machinery ships, only the name declines a known-temporary assumption. |
| How to write the model matrix | **Three scaled rotation columns, not `R*scale()`** | Identical floats, but it *states* "column k = axis k × size k" (Figure 5's claim) in code rather than leaving it to be re-derived — and it is 9 muls, not 27. |
| The ground plane's projection | **An oblique-z cabinet projection, flagged as a stopgap** | Dropping z (2.6) collapses the floor to a line; real perspective is 2.10. Naming the expiry date is the honest ninety-percent move. |

### Verification

Two scratch harnesses supplied every number the page prints: the worked vertex `(0.5,0.5,-0.5) →
(2.5,1.25,-5.0)`; T·R·S holding 90.000° and |x|=sx at all angles; T·S·R reaching 157.993° at 45°
with |x| sweeping 0.35–1.8; R·T·S orbiting (same 5.099 distance, wrong place); uniform/still controls
bit-identical over 360° (worst diff 0.000e+00); and a layout check confirming all three objects fit
the framebuffer panel in every order. The interactive widget's numbers were checked against the
harness in-browser at 45° and 90°.

**Three SVG defects, caught by `check-page.js`, missed by the eye.** First render had a label
spilling the right edge of Fig 1, a bottom-edge spill and colliding captions in Figs 2–3, and text
sitting on connector curves in Fig 5. Fixed by repositioning, shortening, and removing Fig 5's
connectors (colour already links each column to its axis). Re-ran to `pass: true` and verified both
themes. New LEARNINGS entries: the degenerate-case invisibility of transform-order bugs, proving
rigidity with a measurement rather than a picture, and naming for the code you are going to write.


## 2026-07-28 — Lesson 2.9

> next

Resumed from `STATE.md` → `next: 2.9 — The View Matrix: Deriving Look-At`. STATE carried an explicit
open question to settle first: look-at needs a cross product, but the course plan filed the cross
product in Lesson 3.4.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Cross product in 2.9 or 3.4? | **2.9** | There is no honest way to build an orthonormal camera basis without it, and hand-rolling it unnamed would violate "derive, don't decree". Introduced here; 3.4 still *deepens* it (triangle normal + signed area). Revised `vec3.hpp`'s deferral comment and the toolbox label. |
| Add a general 4×4 inverse? | **No** | A camera is rigid (no scale), so `look_at` writes the closed-form inverse `Rᵀ, −Rᵀeye` directly. The general inverse still waits for a genuine need — same discipline the cross product followed until now. |
| Where does `look_at` live? | **`mat4.hpp`** | It is a matrix factory taking eye/target/up, like `translation`/`affine` and (next lesson) `perspective` — not a `transform` operation, so not `transform.hpp`. |
| What happens to the projection? | **`to_screen3` → plain orthographic of view space** | 2.8's oblique hack was a fake-3D stopgap; a real movable camera replaces it. Dolly (`[-]`/`[=]`) is a deliberate no-op under ortho, HUD-labelled — and it sets up 2.10's "distance must matter". |
| Frame the camera how? | **Camera = object with a transform; view = inverse of placement** | Makes "move camera left = move world right" literally true, and reuses the whole `a_from_b` / rigid-inverse machinery instead of presenting look-at as a magic formula. |

### Verification

One scratch harness, every section passing, supplied every number: the cross product's algebra and
area magnitude; the worked camera's orthonormal basis; eye→origin and target→(0,0,−d); the worked
point `(0,3,0) → (0, 1.94, −7.76)`; **`V · world_from_camera == I`** (the inverse, confirmed by
arithmetic); the "+2 eye → −2 view-x" see-saw; scene fit at five camera angles; and the
look-straight-up singularity (degenerate `right`).

**Six SVG defects across three figures, caught by `check-page.js`.** A spilling caption, a label
overlap, and four labels sitting on vectors/lines — plus the interactive widget's readout clipping
the viewBox edge. Fixed by moving labels off lines, splitting Fig 1's divider around the bridge
label, and compacting the widget readout. Re-ran to `pass: true`, both themes verified in a real
browser. New LEARNINGS: introduce math where first needed (not where a plan filed it); a projection
can make a rigid thing look sheared, so verify frames numerically; and the left-handed-basis mirror
trap from a swapped `cross` argument order.


## 2026-07-29 — Lesson 2.10 (the keystone)

> next

Resumed from `STATE.md` → `next: 2.10 — Perspective from Similar Triangles`, with STATE carrying an
explicit open question: does `xyz()` start dividing, or does a separate `perspective_divide()` keep
drop-vs-divide honest?

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| `xyz()` divides, or a new function? | **Separate `perspective_divide()`** | Keeps 2.7's drop-vs-divide honesty; `xyz()` still drops. Two names mean a call site declares intent — a silent wrong choice is a bug that looks like a tuning problem. |
| Derive before the matrix? | **Similar triangles + a pinhole diagram first** | CLAUDE.md §4 is emphatic. The matrix is decreed nowhere: `x' = n·x/(-z)` comes from a picture, then "a matrix can't divide" motivates every remaining entry. |
| Show the artifact? | **A `[P]` perspective/orthographic toggle** | Reuses 2.9's now-orthographic demo as the "before". One matrix, one draw path, so the toggle isolates exactly what perspective adds — the same honesty as 2.4's coverage counter. |
| Which NDC target? | **SDL_GPU: `z ∈ [0,1]`, `+y` up, flip inside P** | The NDC-parity decision: target the GPU's clip space now so the Module 4 port is API-only. Flagged `⚠ VERIFY` against the SDL wiki. |
| Where does `perspective` live? | **`mat4.hpp`**, beside `look_at`/`translation`/`affine` | Matrix factories together. The orthographic comparison matrix stays demo-local — nothing else needs it until 2.11 owns viewport/ortho. |
| Near plane value? | **0.3** | Verified the orbit+dolly range never pushes a vertex closer than ~1.7 units, so no geometry crosses near — sidesteps clipping (3.3) honestly rather than pretending. |

### Verification

One harness, every section passing, supplied every number: the similar-triangles table reconnecting
to 2.7 (`1.0, 0.5, 0.2, 0.1`); the projection matrix entries (`f=√3`, `A=B=-1.0101`); depth
near→0/far→1 and its non-linearity (`z=-2 → 0.505`); the worked point `(2,1,-10) → ndc
(0.195,0.173,0.909)`; and the demo scene fitting the panel and staying in front (`min w = 1.74 >
near 0.3`) across the whole camera range. The default-frame probe chain became the Expected Result
HUD.

**Tooling note worth keeping:** the in-app Browser pane reported `clientWidth: 0`, which made
`check-page`'s layout checks fire ~17 false spills and a false `pageScrollsX`. Fix: `resize_window`
to a real size *after* each `navigate` (it does not persist). The pane's screenshots came out blank
(capture size ≠ DOM viewport), so real screenshots came from the **Playwright** MCP — consistent
with the standing memory to verify with Playwright, not the preview pane. New LEARNINGS: the matrix
can't divide so perspective defers (why `w` exists); depth is `1/z`-nonlinear and the near plane is
the precision knob; and A/B toggles should route both sides through one path varying one input.


## 2026-07-30 — Lesson 2.11

> next

Resumed from `STATE.md` → `next: 2.11 — The Viewport Transform`, which had already framed the job:
the demo had been mapping NDC to pixels with three hand-picked constants and a `-ndc.y`, underived
and homeless, and STATE left one decision open — engine type or demo-local for one more lesson.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Engine type or demo-local? | **Engine — `src/gfx/viewport.hpp`** | 2.11 is literally the viewport's lesson, and the type is what gives the y-flip one home. Header-only, so no CMake churn (same precedent as `math/transform.hpp`). Placed in `gfx/` because it is the framebuffer boundary. |
| Mirror `SDL_GPUViewport`? | **Yes, field-for-field** | Module 4 then copies fields rather than translating, and any convention mismatch surfaces now. **Verified against the fetched `SDL3/SDL_gpu.h`** (x/y are the left/top offset) rather than assumed, and flagged `⚠ VERIFY` in the text. |
| How to write the flip? | **`(1 - t_y)`, not `-ndc.y`** | Algebraically identical; the first *states* that it reverses a fraction, the second just looks like a mysterious negative. The lesson's whole point is that this sign gets derived, not carried. |
| HUD room for a sixth space? | **Drop 2.9's R/U/B camera-axis rows** | The panel was full. The complete six-space chain is the module's climax and earns the space; the camera is still identified by eye + orbit params. |
| Should the picture change? | **No — and prove it** | Swept an NDC grid through both the old constants and the new viewport: worst difference `0.000e+00`. For a "give this a name" refactor, an unchanged image *is* the acceptance test. |

### Verification

The harness covered the teaching viewport (800×600: NDC top-left → pixel (0,0), centre → (400,300),
worked point → (600,225,0.9)), the bit-identical refactor, the default probe's full chain to
`screen(81.78, 75.47, d=0.959)` with y above centre because `ndc.y > 0`, and the min/max-depth
pin-in-front trick. The interactive widget was checked in-browser at four NDC points.

One real diagram defect caught by `check-page.js` (a caption line starting at x=392 spilled the
viewBox); moved to the left margin, re-ran green. Two standing environment notes reconfirmed: the
static server dies between turns, and the Playwright viewport must be resized to 1280×900 *after*
each navigate or the layout checks fire false spills. New LEARNINGS: a convention living in twelve
places will eventually be wrong in one (and the tell is that each copy needs a comment); and design
types to shadow the API you will port to.


## 2026-07-31 — Lesson 2.12 (Module 2 milestone)

> next

Resumed from `STATE.md` → `next: 2.12 — Milestone: A Spinning Wireframe Mesh`, which had left the
mesh choice explicitly open and warned off the OBJ loader (CLAUDE.md reserves it for 3.5).

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Which mesh? | **A hand-derived icosahedron** | Exactly derivable from φ, so "derive, don't decree" holds; tiny (12 verts / 20 faces); 5× vertex reuse makes indexed geometry concrete; and unlike a cube it is not axis-aligned, so rotation reads richly. A UV sphere would have been rote trig; the OBJ loader belongs to 3.5. |
| Store triangles or edges? | **Triangle indices** | A triangle list is what a mesh *is* — 3.x fills them, 3.4 culls them, Module 4 uploads them. An edge list would discard face data and need rebuilding two lessons later. Cost: each shared edge drawn twice (60 draws / 30 edges), named honestly rather than hidden. |
| Owning or non-owning? | **`std::span` — non-owning** | Correct for `inline constexpr` geometry with program lifetime, and *incorrect* the moment meshes load at runtime — which is exactly the pressure that justifies Module 5's asset system. Said so explicitly rather than pretending the design is final. |
| Mesh inside `transform`? | **No — a separate `scene_object`** | A transform is a placement, not a thing. Keeping them separate is the shape Module 5's ECS formalises (transform component + mesh component, attached independently). |
| How much new theory? | **Almost none; consolidation is the content** | It is a milestone. One new idea (indexed geometry), then the φ derivation, mesh validation, a six-space walk of one real vertex, and an honest "What Is Still Missing" section handing each gap to its Module 3 lesson. |

### Verification

The harness validated the shipped mesh data rather than trusting it: icosahedron `V=12, E=30, F=20`
→ Euler 2, every undirected edge in exactly two faces, every *directed* edge exactly once, **all
twenty faces wound outward**, degree uniformly 5, radius exactly `1.000000`, all thirty edges
`1.051462` (= `2/√(1+φ²)`, as derived). The cube's `8 − 18 + 12 = 2` also checks out — 18 edges, not
12, because triangulating each square face adds a diagonal. A camera sweep (az 0–360 × elevation
±1.4 × radius 4/7/14) set the dolly minimum to 4.0, the point at which the whole scene stays inside
the viewport. The in-page widget was confirmed to emit exactly 60 lines.

`check-page.js` caught two Figure 2 labels sitting on the connector curves; moved clear and re-ran
green. New LEARNINGS: hand-authored geometry is *data*, so validate it mechanically (and note that a
winding error is **invisible** in a wireframe until 3.4 turns on culling — the cheapest moment to get
a convention right is before it has a consumer); and the saving from indexed geometry is *work*, not
bytes, which is why the loop order (transform all vertices, then walk indices) is the load-bearing
part.

**Module 2 is complete** — the geometry pipeline is finished and every hop derived.


---

## 2026-08-01 — Lesson 3.1 (Module 3 opens)

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md` → `next: 3.1 — The Painter's Problem and the Z-Buffer`, which left **two
decisions explicitly open**: where the depth buffer lives, and whether 3.1 connects `fill_triangle`
to the 3-D pipeline or stays wireframe-plus-depth.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Depth buffer inside `framebuffer`, or beside it? | **Beside it, as `engine::depth_buffer`** | Decided by the hardware, not by taste: `SDL_BeginGPURenderPass` takes colour targets as an *array* and the depth-stencil target as a *separate, nullable* parameter (verified in `SDL3/SDL_gpu.h`). Also: 2-D demos, Pong, the HUD and Module 6's post-process intermediates are colour-only and would each pay 8 MB at 1080p for nothing; and the two have different formats and unrelated clear values. |
| Should the buffer own the depth test? | **No — the rasterizer compares** | `SDL_GPUDepthStencilState` carries `compare_op`, `enable_depth_test` and `enable_depth_write` as three independent pipeline knobs, because a shadow pass writes depth and no colour while a transparent pass tests depth and does not write it. A `test_and_set()` would bake one policy into storage and make those unexpressible. |
| Wireframe + depth, or fill? | **Fill** | A wireframe writes almost no pixels, so depth-testing one is a half-measure; and `fill_triangle` had existed since 2.2 without ever meeting the coordinate pipeline. Filling also makes the z-buffer's own demonstration possible: with depth testing and *no* culling, front faces beat back faces and a correct solid appears — which is precisely the point that culling (3.4) is an optimisation while the z-buffer is the correctness mechanism. |
| Two overloads, or a nullable pointer? | **`fill_triangle(fb, depth_buffer*, …)`** | Two overloads would duplicate the fill's set-up — the bias, six steps, three starting values — and `raster.cpp` already argues that duplicating something *subtle* is how one bias ends up wrong in one of three places. The nullable non-owning pointer is not a breach of the no-raw-owning-pointers rule: that rule is about ownership, and what a reference cannot express is *optionality*. It is also literally the shape `SDL_BeginGPURenderPass` uses. |
| Where does `z` go in `vertex`? | **Before `colour`, breaking every call site** | `Uint32` → `float` is narrowing in list-initialisation, so the old three-argument form is a **compile error** rather than a colour landing silently in the depth field. Aggregate initialisation earning its keep; a constructor taking `(int,int,Uint32)` would have compiled and produced garbage. |
| Model depth *formats*? | **Yes — `depth_format {f32, unorm24, unorm16}`** | §3.6 is not an aside; precision is a decision the type should be able to express, and it mirrors `SDL_GPU_TEXTUREFORMAT_D32_FLOAT / D24_UNORM / D16_UNORM`. Storage stays `float` and we round to the format's grid on write — the *behaviour* (z-fighting) is exact, the memory saving is the part not modelled, and the lesson says so. |

### Verification

Two harnesses, both under `scratch/`. `verify_31.cpp` checks the mathematics: over 199,273
well-conditioned random triangles, interpolating **device depth** is wrong by at most
`8.2 × 10⁻¹³` (double-precision noise) while interpolating **view-space z** is wrong by up to
**5.73 units — 243.6%** of the true depth. The worked example checks out exactly: `near = 1`,
`far = 100`, `A = B = −100/99`; the screen midpoint of a near-to-far edge is at `w = 1.980198`,
where linear interpolation of device depth gives **exactly** the true `0.5`, and linear
interpolation of view z gives `−50.5` against a truth of `−1.98` — **25.5× too far**.

`verify_31_render.cpp` links the real rasterizer and measures what the demo actually draws: the
cycle scene's three planks sit at exactly `±0.55` at each shared corner (A over B over C over A,
determinant `+1.000000`); painter-vs-z-buffer disagreement is **144 px** on the cycle and **162 px**
on the intersecting pair; the near-coplanar panels lose **478 of 875** covered pixels (54.6%) at
`D16_UNORM` and **zero** at `D24_UNORM` and `D32_FLOAT`; and the milestone scene occupies
`[0.95032, 0.96200]` — **1.17% of the depth range**.

Two things the harness changed. The cycle scene originally disagreed on only **7 pixels** — correct
geometry, invisible artifact — and a parameter sweep moved it to 144. And the disagreement counter
never read zero on the *solids* scene; the silhouette-tie explanation was plausible, so it was
tested rather than believed: culling back faces gives `6 of 12 tris kept, 0 px differ`, which is now
stated as fact in the pitfalls and handed to 3.4 by name.

`check-page.js` returned `pass: true`, but caught nothing that eyes did not: **Figure 2's near/far
labels were inverted relative to its own geometry** (the eye is at the bottom, so the *lower* line
is the nearer one) — a correctness bug in a diagram, found by reading the screenshot against the
coordinates. The lint also surfaced a genuine shared-CSS gap: widget SVGs are not `figure.dia`
SVGs, so their `<text>` fell back to black and vanished in dark mode. Fixed in the template and
re-stamped across all 31 pages, which repaired 2.12's widget too.

**Module 3 is open**, and the geometry pipeline now produces solids.

---

## 2026-08-02 — Lesson 3.2

> next

Resumed from `STATE.md` → `next: 3.2 — Perspective-Correct Interpolation`, which had flagged one
open decision (whether `vertex` should carry `w` or `inv_w`) and one free regression test (depth
must not move).

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| `w` or `inv_w` on the vertex? | **`inv_w`, pre-divided** | The inner loop interpolates `1/w`, so storing `w` would mean a divide per vertex *and* the same divide again per pixel; and the divide-back at the end becomes a multiply by a reciprocal we had to compute anyway. Defaulting it to `1` also makes the 2-D path exactly correct with no special case — `w = 1` is the orthographic case, where the correction is the identity. |
| Two loops, or one? | **One, with affine as `inv_w = 1`** | Affine interpolation *is* the correct arithmetic with every `1/w` forced to 1 — a perspective renderer doing orthographic interpolation. Writing it that way is shorter than duplicating the fill's subtle set-up and it says the thing. Cost: a redundant divide in a mode that exists only to be shown failing. |
| Where do the growing knobs go? | **A `fill_style` struct** | `blend_space` (2.4) was about to be joined by interpolation and shading, with a lighting term due in 3.6. Not merely tidiness: it is the pipeline-object shape, and `SDL_GPUGraphicsPipelineCreateInfo` is this struct several times over. Every field defaults to the correct value, so the short call is the right call. |
| How does a uv become a colour with no textures yet? | **`shading::uv_checker`, admitted to be a placeholder** | A procedural debug pattern — which every engine ships, because it is how you check a uv layout before there is art. The header says outright that the enum stands in for a fragment shader, that 3.6 will strain it, and that Module 4 replaces it. Introduce the crude thing and let the strain motivate the right thing, the same arc `main.cpp` is on toward Module 5. |
| Interleaved or parallel uvs on `mesh`? | **Parallel span, empty = none** | Lets the cube and icosahedron carry no uvs and store none. Interleaving is what the GPU wants and what Module 4 revisits with the memory-layout diagram the decision deserves. |
| The floor spills outside the scene viewport | **Give the floor the whole framebuffer** | Measured rather than tuned: `scratch/fit_floor.cpp` swept every extent worth having and the near edge *always* projects outside the inset rect. That is geometry, not a tuning failure — a surface you stand on fills the bottom of your view, which is the same property that makes it a good subject. 320×180 is already 16:9, so no new projection is needed, and the change was to thread the viewport through as a parameter, which is what Lesson 2.11 built it to be. |

### Verification

`scratch/verify_32.cpp` links the real rasterizer. Over 199,241 random triangles carrying a random
attribute linear over their surface, perspective-correct interpolation is wrong by at most
`1.3 × 10⁻¹²` (double-precision noise) while affine is wrong by up to **9.89** on attributes whose
whole range is about ±13. The worked example checks out exactly: at the screen midpoint of an edge
running from `w = 1` to `w = 100`, the true `u` is `0.00990099`, affine gives `0.5` — **50.5× too
far** — and `0.005 / 0.505` gives the truth to every digit.

Two controls, both green. **Depth must not move:** over a triangle whose colours change on 20,590
pixels, the depth buffer differs on `0`. **The 2-D path must not move:** 17,275 covered pixels,
`0` differences between the two interpolation modes.

The tessellation sweep produced the lesson's best number and its most instructive mistake. The
pixel-difference count read 48.5%, 48.2%, 51.2%, 46.7% and then collapsed to 4.9% — which looks
like the error behaving oddly and is actually the *metric* saturating: two scrambled two-colour
images differ on about half their pixels no matter how much worse one gets. Measuring the worst uv
error instead gave `4.23 → 1.83 → 0.76 → 0.29 → 0.10 → 0.03`, from which second-order convergence
is obvious — and at 2,048 triangles the floor is still wrong on 381 pixels. Convergence is not
termination.

Both floor renders were dumped to PPM and looked at, which is how the widget's hairline gaps along
the split diagonal were caught: piece-based drawing straddled the two triangles' differing maps.
Rewritten with a `clipPath` per triangle — no gaps, fewer polygons, and the perspective path now
emits 13 elements regardless of subdivision, which demonstrates the lesson's point in the DOM.

`check-page.js` returned `pass: true` after four label collisions were fixed. It could not catch
the one that mattered: **Figure 5's caption still described a dashed line I had removed**, found by
reading the rendered figure against its own text.


## 2026-08-03 — Lesson 3.3

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md` → `next: 3.3 — Near-Plane Clipping`. The block had already named the
artifact (orbit the floor and it vanishes, because `project()` returns invisible for `w ≤ 0.05`),
the fix (Sutherland–Hodgman in clip space at `z_clip ≥ 0`, *not* `w ≥ 0`), and one open decision:
whether the clipper needs its own vertex type.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Does the clipper need its own vertex type? | **Yes — `clip_vertex`** | `engine::vertex` is a *screen-space* type: integer pixels, device depth, a pre-divided `inv_w`. Every field assumes the divide has happened, which is exactly what makes it the wrong type to clip with. One struct with a "divided yet?" flag would compile and silently produce nonsense; two types make that call a compile error. Third time this move has paid — `point()`/`direction()` (2.7), `xyz()`/`perspective_divide()` (2.10). |
| Clip triangles only, or segments too? | **Both** | The demo draws a great many lines — world grid, object axes, every wireframe edge — and a line crossing the near plane is exactly as broken as a triangle that does. It is also the honest way *in*: three cases you can hold in your head at once, before the polygon loop. Walking over a gridline no longer makes it blink out. |
| A new scene for the artifact? | **No — the existing floor** | STATE said the 1×1 floor *is* the wall-you-walk-into case, and the measurement agreed: dropping loses 31,747 of 57,600 pixels at the demo's default tessellation, and 100% at some camera angles. Adding a corridor scene would have been a larger diff for a weaker reason; it is Exercise 3.3.3 instead, with the harness numbers to compare against. The floor's dolly limit moved 4 → 1 so the camera can actually walk past the ground's near edge. |
| How do the three near modes travel through six drawing functions? | **A `projector` struct** | `proj` and `vp` were already a loose pair threaded through `line3`, `line3_world`, `draw_world`, `draw_mesh`, `draw_axes3` and `collect_triangles`, and this lesson was about to make it three. Same argument `fill_style` made in 3.2, one level up — and note the direction of the win: adding a knob made every call site *shorter*. |
| Where does the divide go now? | **Inside the triangle loop, after the clipper** | Costs a divide per triangle *corner* rather than per vertex — 60 instead of 12 on the icosahedron. Paid knowingly: the two-pass alternative (divide the unclipped, re-divide the clipped) is more code, more state, and wrong in ways easy to miss. Real hardware pays it too — vertex shader, clip, *then* divide. |
| The `none` mode can produce NaN inside the rasterizer | **Harden the engine, not the demo** | `float → int` is undefined out of range, and an interpolated `1/w` passing through zero reaches it. Three guards: `to_pixel` (clamp ±8000 — which also keeps `edge_function`'s products inside int32), `checker_at` (magenta on a non-finite uv), `linear_to_srgb_u8` (`!(linear > 0)`). The last is not demo scaffolding: Module 6's HDR pipeline pushes floats through the same function, and `std::clamp` *cannot* remove a NaN. |

### Verification

`scratch/verify_33.cpp`, nine sections, all green. The near plane is `z_clip = 0` to `1e-9` and
`−B/A = −0.30000001` against `near = 0.3`. Over 68,594 random straddling edges the clip-space
crossing parameter matches the view-space form `(z_a + near)/(z_a − z_b)` to `4.8e-7`, the new
vertex lands on the plane to `1.6e-6`, its uv matches an independently computed ray–plane
intersection to `2.3e-6`, and its `w` equals `near` to `1.7e-6`. All four Sutherland–Hodgman
configurations check out: 3 in → 3 out *bit-identical*, 2 in → 4, 1 in → 3, 0 in → 0.

The regression that mattered most: over **405** camera-and-tessellation combinations with nothing
straddling, clipping and dropping produce **0** differing pixels. A fix that changes the image
where there was no bug is not a fix.

Two things the harness corrected rather than confirmed. The winding check failed first, and the
clipper was innocent — the "before" area was computed from a triangle with a vertex behind the eye,
whose projection is exactly the garbage the lesson exists to prevent. Replaced with a continuity
test: slide a triangle through the plane and assert the sign never changes (502 clipped steps, both
windings, 0 flips). And the draft's claim that "no amount of subdivision removes the artifact" was
simply **false** — at 8×8 on a ground plane, dropping and clipping give bit-identical frames,
because the straddling strip is the one under your feet. The measured replacement is a better
argument: 2 triangles lose the whole frame, 512 still lose 51%, and it takes 8,192 before the hole
is finally pushed off every reachable view.

`check-page.js` returned `pass: true` after twelve label collisions and two spills were fixed. It
could not catch the one that mattered: **Figure 6's text said "the gold dot" about a marker that is
green**, found by rendering the figure and reading it against its own prose. Also caught by eye —
the widget's view frustum was drawn far outside its panel (fixed with a `clipPath`) and its "eye"
label sat underneath a draggable handle.


## 2026-08-04 — Lesson 3.4

> next

Resumed from `STATE.md` → `next: 3.4 — Back-Face Culling`. The block carried a measured debt from
Lesson 3.1 (29 px of painter-vs-z-buffer disagreement on the solids scene, with "cull back faces and
it reads 0" already *tested*), two named traps (which sign, and where to ask), and a verification
list.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Where does the cull test live? | **In `fill_triangle`, between the area measurement and the reorientation** | The swap to positive area *destroys* the facing, so there is exactly one window and this is it. It is also where hardware runs it — after clipping and the divide, before rasterization — so the Module 4 port stays a rename. |
| Inline `area < 0`, or a named function? | **`is_front_facing`, in the header** | The rule now has two readers: the rasterizer that acts on it and the demo that counts it. Same argument `is_top_left` got in 2.4. And taking *screen-space* vertices makes the view-space bug unwritable against this API. |
| How does the HUD count culled triangles? | **In the caller, via the same `is_front_facing`** | `fill_triangle` could return a bool, but that puts a value at 100% of call sites that 99% ignore. Counting in `draw_triangles` costs one edge function per triangle and keeps the *rule* in one place — instrumentation may duplicate the question, never the answer. |
| Default for `fill_style::cull`? | **`none`** | Breaks 3.2's "every field defaults to correct" rule, deliberately: there is no universally correct cull mode. `back` is right for a closed mesh and destroys a ground plane. SDL_GPU lands identically — a zero-initialised `SDL_GPURasterizerState` is `CULLMODE_NONE`. |
| Per-object cull modes? | **No — a `closed` bool and a HUD warning** | The scene is one batch with one `fill_style`; per-object culling means splitting the draw. That friction *is* the lesson, and the answer is a material system (Module 6), not another parameter. |
| Where to put the wrong test? | **In `collect_triangles`, in view space** | Not for convenience — that is exactly where the bug lives in codebases that have it, because it looks like a sensible early-out. Seventh keep-the-wrong-thing bargain in this engine. |

### Verification

`scratch/verify_34.cpp`, eight sections, all green. The headline: **29 px → 0 px**, exactly as
Lesson 3.1 predicted, from an explanation it could only guess at.

The sign was measured rather than argued: a triangle that is provably counter-clockwise in NDC
(signed area `+0.18`) comes through the real viewport as pixels whose `edge_function` is
`−5184`. The determinant identity `dot(n,a) == det[a,b,c]` holds to `1.06e-6` over 399,935
triangles, and the ray test and the *unrounded* screen-area test disagree on **zero** of them —
768 (0.19%) disagree after rounding to integer pixels, every one a sliver at most **1.71 px** wide,
and **zero** among triangles at least 4 px wide. The forward-axis test misjudges 15.46% of triangles
at 55° fovy, 32.43% at 120°, and **0 of 200,000** under an orthographic projection.

### Three things the harness corrected

**"Exactly half the triangles" was folklore.** Measured: a cube shows **2 to 6** of its 12 (mean
5.55), an icosahedron **7 to 10** of 20 (mean 8.80). Never more than half, usually fewer — the eye
can lie *between* a parallel face pair's planes and see neither. Look a cube square in the face and
you see one face, not three.

**"Culling is invisible on closed geometry" was also false.** It changes up to 44 px over 1,008
camera/rotation combinations. Rather than tune a geometric threshold, I found the claim that needs
none: **100% of the changed pixels are pixels a back face had been drawn on**. Drawing front faces
first drops the worst case to 29 px (the tie), and the residue is quantisation (the two outlines
round independently). So culling is an optimisation *and*, marginally, a correctness improvement.

**And a test-design error of my own.** The identity check "failed" at 1.1e-4 because I normalised
by the magnitude of the *result* — and the triple product is a cancelling difference, so that ratio
is unbounded near degeneracy. Normalising by `|a||b||c|`, the size of the terms, gives 1.06e-6.

The timing is reported honestly: 54.8% of triangles removed bought 31.6% of the frame
(19.95 → 13.64 µs), because back faces were the ones the z-buffer was already rejecting cheapest.

`check-page.js` returned `pass: true` after nine label overlaps and nine labels-on-strokes were
fixed. It could not catch the one that mattered: **Figure 6 had the front and back arcs on the wrong
sides** — the eye is drawn on the left, so the solid front surface must bulge left, and my SVG arc
sweep flags said otherwise. Found by rendering the figure and reading it against its own labels.

---

## 2026-08-05 — Lesson 3.5

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md` → `next: 3.5 — A Hand-Rolled OBJ Loader`. The block was unusually explicit:
parsing is an afternoon and must not be the lesson; the **index problem** is the spine; and two
debts were named for collection (3.3 §3.9 — you cannot subdivide your way out of a bug in geometry
you did not author; 3.4 §3.6 — you cannot assume its winding either).

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Ship a third-party model? | **No — author our own, and ship the generator** | `make_torus()` in `mesh.cpp` plus `save_obj()` produces `assets/torus.obj`, so the course ships no third-party geometry, every number in the lesson is reproducible, and the writer buys a **round-trip test** a reader alone cannot have. A torus is also the right subject: non-convex, self-occluding, has a uv seam by construction, and its Euler characteristic is 0 rather than 2. |
| Which model does the demo compare against? | **The in-memory `make_torus()`, every frame** | `assets/torus.obj` *was* written from that call, so "loaded == generated" is an end-to-end check of writer and reader together, in the currency this module has used for every claim it makes: **0 px differ**. |
| Return `Result<T,E>`? | **No — an enum, a line number and a counts struct** | Building a general result type here would be inventing a language feature for a problem we have exactly once. Module 5 has ten loaders wanting the same shape; that is when the shape earns a name. |
| Fatal or forgiving on bad input? | **Malformed is fatal, silly is counted** | `f 1/x/2` is not an OBJ file and guessing helps nobody; a zero-area face is a perfectly good file describing a silly triangle, and real files contain them. Both halves appear in the report. |
| `try_emplace` for the de-dup map? | **`find` then `emplace`, two lookups on a miss** | `try_emplace` needs the new index as an *argument*, so `uint16_t(65536)` — a silent 0 — is computed before the ceiling test can run. The value is never used, but correctness resting on "we return before that matters" breaks on the next edit. |
| Parse floats with `SDL_strtod`? | **No — `std::strtof`** | Checked the header: SDL's is documented to make *fewer* guarantees than the C runtime's, with scientific notation explicitly unspecified. Exporters emit `1.0e-5` constantly. `from_chars` is the principled answer and is guarded behind `__cpp_lib_to_chars` as Exercise 3.5.4. |
| Load normals nothing reads yet? | **Yes** | The file has them, re-parsing later is worse, and — the real reason — a normal *participates in deciding what a vertex is*. Without them the cube would not split into 24 and the lesson would have no evidence. |

### Verification

`scratch/verify_35.cpp`, eight sections, all green, plus `scratch/render_35.cpp` for offscreen
renders. Headlines: cube.obj **8 positions → 24 vertices (16 splits, 0 reused)**; the round trip is
bit-exact corner for corner and **0 px** on screen; the torus's χ is **0** and its signed volume
converges to `2π²Rr²` from below with clean second-order error; `twisted.obj` reports **4 reversed
edges** and volume `+0.667` instead of `+1.0`, and culling changes **2,459 px** on it versus **2 px**
on the correct cube.

### Three things the harness corrected

**My hand arithmetic on `quirks.obj` was wrong** — I predicted 15 unified vertices and the program
said 14, because I had mis-mapped the base quad's position indices. The program was right.

**Two normals genuinely coincide in `torus.obj`** — 1,152 `v` lines but only 1,150 `vn`. Not a bug:
on a torus the normal at `(u,v)` is *exactly* the normal at `(u+π, π−v)`, and in `float` the
identity survives to the last bit in two of the 576 pairs. A good reminder that the three index
streams are independent and their lengths mean nothing to each other.

**The seam nearly did not weld.** Computing the wrap angle as `sin(1.0f * τ)` gives `1.75e-07`
rather than 0, leaving the two copies of the seam an ulp apart — so a watertight torus would have
reported 48 boundary edges. Fixed by wrapping the *index* (`i % nu`); measured in §E rather than
left for a student to discover.

### And two figures that lied while `check-page.js` said `pass: true`

Figure 5's two cones were drawn at angles where the cancellation was invisible, so the picture
demonstrated nothing; rebuilt so the near cone nests exactly inside the far one and "green minus
amber is the solid" is literally what you see. Figure 4 was worse — it captioned a fan triangle
"leaves the polygon" and a point-in-polygon test put its centroid firmly *inside*. Rebuilding it
produced a better statement than the wrong one had: a fan is correct **iff the anchor corner can
see the whole polygon**, with convexity as the sufficient condition everyone quotes. The prose and
the `obj.cpp` comment were both sharpened to match.

Also caught by eye and then disproved by measurement: the rendered cube's silhouette looked
concave. Testing every row for contiguity and both edges for unimodality proved it convex — the
"notch" was Lesson 3.1's per-*triangle* debug palette shading the two halves of one face
differently. The eye was wrong and the measurement was right, which is the opposite of the usual
lesson and worth the same attention.

---

## Session — docs: extract the shared CSS/JS (not a lesson)

> why is the css copied over in the html files and not a common css file? Check the feasibility
> for a common file. Do not change anything in the repo yet.

Answered from the repo: the duplication was **deliberate** — `CLAUDE.md` §7 ("one fully
self-contained `.html` file … no external assets"), restated in `README.md` and
`ARCHITECTURE.md`, with `apply-shared.py` already keeping the 36 copies identical (zero drift at
the time of asking). Measured the cost: 26.6 KB CSS + 8.0 KB script × 36 pages = **1.18 MB, 18%
of the 6.7 MB tree**. Verified that `file://` does *not* block a relative stylesheet or classic
script, so extraction was feasible; recommended against it on the portability trade, and flagged
that the only unenforced gap was `--check` running on discipline alone.

> ok, since it's feasible lets extract the common css/js.

The user overrode §7. Two decisions taken up front: shared files at `docs/shared/` as a **single
copy** but gated on cross-browser verification first (fall back to per-directory copies if any
engine refused the upward `../shared/` traversal), and **no** inline-for-distribution escape
hatch — single-file portability dropped outright.

The gate passed in Chromium, Firefox **and WebKit**, so the single-copy layout shipped. Extracted
`docs/shared/course.css` + `course.js` byte-identically, rewrote all 36 pages to link them,
repurposed `apply-shared.py` from *propagating content* to *computing and verifying each page's
depth-relative link*, and added a positive-signal shared-asset check to `check-page.js`. Proved
no visual change by diffing computed styles against a pristine `HEAD` worktree — 25 selectors ×
11 pages, identical. 6.7 MB → 5.6 MB.

---

## 2026-08-06 — Lesson 3.6

> next

Resumed from `STATE.md` → `next: 3.6 — Normals and Lambert's Cosine Law`. The block named the
spine (derive the cosine law from a spreading beam, not a formula sheet), flagged the normal
matrix as the genuinely surprising part, and recorded a constraint that turned out to be
**wrong**: it said `mat3`/`mat4` have no `inverse()`. `mat3` has had one since Lesson 2.5, built
from cofactors and the adjugate — so the normal matrix needed no new machinery at all. Checking
the claim before designing around it saved a whole detour.

### Judgement calls

| Question | Decision | Why |
|---|---|---|
| Flat or per-vertex first? | **Both, with per-vertex as the default** | STATE planned flat as the starting point. Per-vertex costs the same code, uses the normals 3.5 loaded, and produces the lesson's best beat: `cube.obj` renders **pixel-identically** either way, because 3.5's split already gave each of its 24 vertices its own face's normal. A faceted mesh is faceted because of the split, not the shading model. |
| Store which light direction? | **The direction light TRAVELS**, plus `to_light()` | Physical description, and the negation gets a name so it cannot be silently skipped. The classic sign error. |
| Where does lighting live? | **`collect_triangles`, per vertex, in world space** | World space because lights are authored there, and it makes "orbiting the camera must not change the shading" a testable claim. Per vertex because shared vertices shade once — 12 evaluations instead of 60 on the icosahedron. |
| Extend `fill_style` with a light? | **No — the rasterizer is untouched** | Lighting's output is a vertex colour, and interpolating those is 2.4's job. That `fill_style` cannot host lighting is the pressure that produces a material system, and it is worth naming rather than working around. |
| Ambient term? | **Yes, and labelled a fudge in the header** | Without it the unlit half is exactly the background colour and the silhouette vanishes, which would make the lesson's own pictures worse. |
| Generate smooth normals for meshes without them? | **No — fall back to the face normal** | Correct, honest, and free. Generation needs adjacency and a smoothing-group policy, which is Exercise 3.6.4 with a pointer at `validate()`'s edge map. |

### Verification

`scratch/verify_36.cpp`, eight sections, all green, plus `scratch/render_36.cpp` for the
comparison renders. The numbers the lesson is built on: the footprint at 60° is exactly 2.00 and
the brightness 0.50; unclamped shading reads **−0.740**; the slab's scale tilts a 45° normal by
**47.50°** (137.50° to the tangent instead of 90°), with a worst case of **67.99°** over 20,000
random normals; rotation gives `5.96e−08`; uniform scale `0.0000°`; moving the light changes
6,104 px while moving the camera leaves the brightest lit pixel bit-identical; and flat vs
per-vertex is **0 px** on `cube.obj` against 5,576 on `torus.obj`.

Rendered, the normal-matrix bug costs **97.5% of a squashed torus's covered pixels**, worst
channel delta 135/255 — and the naive version does not look like noise, it looks like a correctly
lit *round* tube. It is lighting the shape the object had before the squash.

### Three figures that lied while `check-page.js` said `pass: true`

Figure 1 was drawn at 30° and labelled 60°. Figure 2 shaded the wrong half of the disc as unlit,
put the terminator on the wrong diagonal, and mislabelled a cosine as 0.28 where the geometry
gives 0.10. Figure 3 and the interactive widget disagreed with the worked example, because the
figure squashed one axis and the example squashed two.

All three are now generated from computed coordinates — a short script prints each sample point's
normal, its dot product with the light and its arrow endpoint, and the SVG carries those numbers.
The widget was changed to use the slab's full `(1.8, 0.35, 0.9)`, so dragging it to 0.35
reproduces the prose's 137.5° / 90.0° exactly, and dragging to 0.90 makes the scale uniform and
the whole problem disappear — which is §3.6 in one gesture.

A clean rebuild also caught a `-Wmissing-field-initializers` warning in `floor_geometry::view()`
that the incremental build had hidden, because `mesh` grew a fourth member in 3.5 and that file
had not been recompiled since.


## Session — docs: migrate 03-06 to the shared stylesheet (not a lesson)

Found by running `apply-shared.py --check` before adding a new page. It reported drift on exactly
one file: `docs/lessons/03-06-normals-and-lambert.html` still carried an 881-line inline copy of
the stylesheet and page script.

Not an oversight in the extraction run. The extraction branch was cut **before** 3.6 landed on
`main`, so the page did not exist on that branch and the merge had nothing to convert. Two correct
changes, and the gap opened between them.

Fixed by running the tool without `--check`; the page dropped 881 lines and gained the same
ten-line link-and-comment block every other page carries. Re-verified over HTTP in Chromium:
`check-page.js` → `pass: true`, 49 equations rendered, highlighter round-trip clean, no listing
corrupted.

The workflow note that comes out of it: this drift is **introduced by merging, not by editing**,
and it fails silently — a wrong shared link throws nothing and renders an unstyled, inert page that
reads as unfinished rather than broken. `docs/_template/README.md` said to run `--check` when a
page is added or moved; it also has to run after any merge that brings pages in from a branch cut
at a different time.


## 2026-08-07 — Lesson 3.7

> Based on the STATE and the project's claude instructions, work on the next.

`next: 3.7 — Specular and Blinn-Phong`. The first view-dependent term in the course, and the
first one whose *evaluation point* is visibly wrong — which is what 3.8 exists to fix.

### The claim that had to be re-derived

The first draft repeated, in five places including a figure and its alt text, that Phong's
highlight is cut off because **the mirror ray dips below the surface**. It cannot. `R` is `l`
mirrored about `n`, so `dot(n, R) == dot(n, l)`: if the light is above the surface, so is `R`,
always. The real condition is that `cos^p` answers only over the hemisphere *around* `R`, which is
not the *visible* hemisphere — the visible wedge it misses is exactly as wide as the light's angle
from the normal, so the trigger is "light and eye on the same side", which on a floor means the
sun is behind you.

Every measurement had passed while the explanation was wrong, because the numbers are equally
consistent with either story. What forced the correction was adding the **control**: rendering the
sun-*ahead* arrangement too, where Phong highlights all 30,806 pixels and there is no cut-off at
all.

### What the harnesses settled

`verify_37` (nine sections) and `render_37` (six) produced every number the lesson quotes.
`mirror_direction(n,l) == -reflect(l,n)` to 0.000000 over 20,000 pairs; `halfway` fed back through
`mirror_direction` returns `v` to 6e−6; `β = α/2` to 0.000018°; the 4× exponent rule *fitted* at
4.38× (p=4) falling to 4.01× (p=128); the hemisphere integrals `2π/(p+1)` and `2π/(p+2)` confirmed
by quadrature; and a default `specular` reproducing Lesson 3.6 in 100,000 random configurations
with **0 differing**.

Three of those checks passed on the first run while measuring the wrong thing — the per-vertex
peak on a mesh too dense to show the defect, the grazing comparison on a torus that already
contains every incidence angle, and an `n·l` leak test whose geometry drove the term to zero for
an unrelated reason. All three are written up in `LEARNINGS.md`.

### The figure that passed every check and still hid its claim

Figure 5 was a polar lobe plot on a linear radial scale. `check-page.js` said `pass: true`; no
label overlapped; the geometry was exact. And the one thing it existed to show — Blinn returning
0.063 at 90° where Phong returns nothing — was a dot fifteen pixels from the origin. It is now a
Cartesian plot of value against angle, where 0.063 is 6% of the height. The lobe view stays in
Figure 1, where the question is the *shape* of the spray rather than the size of the tail.

Two smaller ones, also invisible to the checker: the lobe was drawn *below* the surface line in
both Figure 1 and the widget (the function is defined there; the surface is not), and the widget's
default exponent was high enough that both models read 0 in the cut-off region — refuting the
widget's own caption if you dragged it.

### What the code did and did not gain

`raster.cpp` was untouched for the third lesson running: lighting still produces a vertex colour,
and interpolating those has been the fill's job since 2.4. What *did* change is structural — the
composed `view_from_model` is gone, because a highlight needs a world *position* and the two hops
have to come apart. That optimisation existed because the shading was view-independent; a feature
bought it out.


## 2026-08-08 — Lesson 3.8

> next

`next: 3.8 — Flat, Gouraud and Per-Pixel Shading`. Lesson 3.7 did not argue for this lesson, it
measured it: three tables of a highlight flickering, vanishing and arriving in the wrong shape,
none of which was a defect in the shading equation.

### The split

Lesson 3.6's `shade_mode { palette, flat, smooth }` could not be extended, and the reason was not
a missing value — it was holding two independent questions whose combinations form a grid. Where
a normal comes from is a property of the mesh; where the equation is evaluated is a property of
the pipeline. Two enums, six cells, and the cells have predictable behaviour a list could never
have expressed.

### Three predictions the harness overturned

- **`face × gouraud` is not unconditionally degenerate.** With a face normal the normal is
  constant, so all three evaluation points agree — but only while the shading is
  view-independent, and 3.7 ended that. Measured: 761 differing pixels with the highlight on. The
  corrected rule is *shorter* than the wrong one.
- **Per-pixel does not fix `cube.obj`.** The plan said 157 blank frames out of 180 would go to
  zero. They went to 157. Per-pixel fixes an interpolation error; a cube has six normals and no
  evaluation point invents a seventh. The 12×8 torus, which has smooth normals, went 58 → 0. That
  contrast is a better lesson than the one I planned, and it is the strongest argument for having
  two axes.
- **Per-pixel is cheaper than Gouraud below three pixels per triangle.** 0.91× at 320×180, rising
  to 2.15× at 4K. The folklore's unstated assumption is that a triangle covers many pixels; ours
  covers 2.8, so there are more vertices than covered pixels.

### The engine change

First change to `raster.cpp`'s inner loop since 3.2. `vertex` gained two varyings and stopped
being just a position; the clipper had to learn to carry them; `raster.hpp` now includes
`light.hpp`, which is a real layering violation shipped on purpose and written down, because the
clean fix is a caller-supplied fragment function and that is Module 4's answer.

### A figure that refuted its own caption

Figure 4 was captioned "continuous but not smooth", plotted correctly, and passed `check-page.js`
— and the Gouraud chord hugged the true curve so closely that it appeared to show the opposite.
The content was in the derivative. Adding a slope panel underneath made it immediate: the true
slope is a curve, Gouraud's is a staircase. Second lesson running where a figure passed every
automated check while hiding its claim.

---

## 2026-08-10 — `next` (Lesson 3.9: Texture Mapping and Bilinear Filtering)

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md`'s `next: 3.9`, following its planning notes. Delivered
`docs/lessons/03-09-textures.html` (11,389 words of prose, 6 computed figures, an interactive
sampler widget, 19 listings, 7 pitfalls, 5 exercises), `src/gfx/texture.{hpp,cpp}`,
`flip_uv_v` on `mesh_data`, `shading::textured` + `fill_style::albedo` in the rasterizer, five
new demo keys, and `scratch/verify_39.cpp` (9 sections, all pass).

### What the lesson turns on

**A texel is a sample, not a square.** Everything else is a consequence: the half-texel offset,
which of two texels a point lies between, why a 1:1 blit can be bit-identical, and why nearest
filtering cannot see the offset at all.

### The three things I did not expect

- **Three of `verify_39`'s first five failures were the test, not the code.** The loudest was the
  1:1 blit failing while its *control passed* — impossible if the test is sound. Cause: this
  rasterizer samples attributes at integer pixel coordinates, so the half-texel question exists at
  **both ends** of the pipeline and a 1:1 quad needs its uvs offset too.
- **The obvious benchmark measured the sRGB encode, not the fetch.** Rule-vs-textured read 5.04×,
  which should not be believable for an array lookup that fits in L1. `uv_checker` encodes
  nothing; `textured` re-encodes through three `std::pow` calls. Holding the encode constant gives
  1.12× for a nearest fetch and 1.41× for bilinear. Both tables are kept and labelled.
- **Aliasing is not caused by a large footprint.** All four test images are 64 texels wide, so the
  footprint is identical at any given screen row — 62.46 texels per pixel near the horizon — yet
  the sparkle still ran 8.0% → 64.8% as the checker got finer. What changes is the *contrast*
  inside the footprint.

### The convention this settles

The uv origin, open since Lesson 3.5. Settled by quoting `SDL_gpu.h`'s "Coordinate System"
section rather than by trying both, and the flip lands at the **import** step — not the parser
(3.5: a loader must not alter its input) and not the sampler (which must match hardware). New
rule for the codebase: *a loader must not alter its input; a pipeline may.*

### The debt this adds, deliberately

`raster.hpp` now includes `texture.hpp` as well as `light.hpp`, and "textured **and** lit" is not
an enum value — it is `lit` plus a binding, so `shading` has stopped describing a fragment on its
own. 3.8 fixed the previous instance by splitting one enum into two; this one cannot be fixed that
way, because the combinations are a program rather than a grid. Fifth pressure pointing at Module
4's programmable fragment stage.

---

## 2026-08-12 — `next` (Lesson 3.10: Profiling, and the Module 3 Capstone)

> Based on the STATE and the project's claude instructions, work on the next.

Resumed from `STATE.md`'s `next: 3.10`, following its planning notes. Delivered
`docs/lessons/03-10-profiling-capstone.html` (6 computed figures, an interactive Amdahl explorer,
30 listings, 7 pitfalls, 6 exercises), `src/core/profile.hpp/.cpp`, the fitted sRGB encode in
`src/gfx/colour`, `fill_style::encode`, six instrumented zones and a budget panel in the demo, and
`scratch/verify_310.cpp` (9 sections, all checks pass). **Module 3 complete** — 36 of 94 lessons,
and Stage A of the two-stage spine is finished.

### The lesson's spine

Three instruments for three different questions — a frame budget for phases, a differential
benchmark for lines, a counter for work — and the discipline that keeps each honest. The
measurements are the content, and three of them contradict what the code looks like:

- **The 2-triangle floor costs 8× what the 2,304-triangle torus does.** 1,390 µs against 172.
  Rasterization is paid per pixel; ns/px are 45.01 and 64.14, while ns/triangle differ by 9,300×.
  The prediction was written into §1 first, so getting it wrong is on the page.
- **The perspective divide is free** (−0.018 ns/px, below the noise) and the **sRGB encode costs
  6.09 ns/px** — 2.1× coverage, interpolation, the divide and the depth test combined. The
  hotspot is a one-line call nobody has thought about since Lesson 2.4.
- **The clock ticks more slowly than it is expensive to read**: 41.667 ns per tick against 5.42 ns
  per read, so the *cheap* operation is the limiting one and nothing under 4.17 µs can be
  instrumented. The profiler calibrates itself and logs the number at startup.

### The optimisation, and the two arguments that were wrong

A four-term fit in nested square roots, coefficients derived in `scratch/fit_srgb.py` rather than
copied: 1.88× on the function, **1.30× on the fill, 1.29× on the frame**, checked against Amdahl's
law (ceiling 1.284×, measured 1.287×), costing 0.56% of pixels one code out of 255.

Two claims in the first draft did not survive their own harness, and both are kept with their
results rather than deleted:

- **The cache argument against the faster candidate is false on this machine.** A 16 KiB table
  measured a 0.98–1.04× penalty with four megabytes of framebuffer streaming past it. The real
  reason the polynomial ships is the *un-rounded* error — 0.0115 codes against 0.4022, which
  becomes 3.0 against 103.4 at a 16-bit target, i.e. the moment Module 6 stops being 8-bit.
- **A texture fetch is 2.27× more expensive in situ, not 6.40×.** The first figure came from
  adding an encode and two stores alongside the fetch and attributing all three to it. A control
  that removes only the fetch fixed it. Second sighting of the pattern 3.9 §5.1 found.

Also measured and rejected: an *exactly correct* sRGB encode built by tabulating the 255 output
thresholds and binary-searching them. It is **slower than `std::pow`** — eight dependent L1 loads
is a longer latency chain than a modern `powf`. Timed rather than shipped on the strength of the
argument for it.

### The debt this adds, deliberately

`encode_mode` is a per-fragment branch on a value that is constant for an entire draw — a
compile-time shader variant in a runtime disguise, and the **sixth** pressure pointing at Module
4's programmable fragment stage. `fill_style::encode` nevertheless defaults to `exact`, because
every measured claim in 3.1–3.9 was made against it and a default that moved 0.60% of those pixels
by one code would falsify nine lessons' arithmetic.

---

## 2026-08-12 — `next` (Lesson 4.1: How GPUs Actually Work)

> next

Resumed from `STATE.md`'s `next: 4.1`, following its planning notes. Delivered
`docs/lessons/04-01-how-gpus-work.html` (6 computed figures, 14 listings, 5 pitfalls, 5
exercises), a 2×2 quad traversal in `src/gfx/raster`, `[5]` and a lane-efficiency row in the demo,
and `scratch/verify_41.cpp` (7 sections, all checks pass). **Module 4 opens** — 37 of 94 lessons.

### The lesson's spine

A GPU is not a fast CPU: per lane it is *slower*, and it wins anyway. Three reasons, each measured
on the software rasterizer rather than asserted:

- **Wide, not fast.** One dependent sqrt chain runs at 3.124 ns/step; eight interleaved at 0.443
  (7.05×) and 32 at 0.112 (27.88×). Same arithmetic — only the amount of independent work changed.
  That is occupancy.
- **Lockstep.** A warp runs every side of a branch any of its lanes takes. Measured against a warp
  that never diverges: 1.00× at 1024 px of coherence, **1.93×** at 8 and below, with the step
  falling exactly at the warp width of 32.
- **2×2 quads.** The fragment shader runs on lanes the triangle misses, because `ddx` is lane 1
  minus lane 0. Efficiency falls from 96.3% (r = 64 px) to **25.0%** (r = 1 px), and 1/efficiency
  predicts the measured slowdown to within 0.09× across a 560× range of triangle counts.

### The code

`fill_style::traverse {scanline, quad, quad_debug}` plus `quad_stats`. Extracting the fragment
body into a lambda so both traversals could share it revealed what it had been since 3.6 — a
function from barycentrics to a colour with pipeline state captured, i.e. a fragment shader whose
only defect is that the caller cannot supply it. It also had to become *total*, since it now runs
outside the triangle; it already was, because of guards written in 3.3 and 3.9.

The quad walk is **bit-identical in colour and depth** over 2,306 triangles while shading 21,005
lanes whose results go nowhere. That pair of facts is the lesson.

### Two findings that contradict the received wisdom

- **The usual justification for immutable pipeline objects is false.** "State is baked in so the
  inner loop need not branch on it" — hoisting our per-pixel branch on draw-constant state measured
  **0.93×**, i.e. nothing. The real reason is driver validation and shader compilation, which SDL's
  header states directly by calling pipelines "precalculated rendering state". `fill_style` already
  spans 96 combinations; a GPU compiles the one you asked for.
- **`fill_style` has 10 top-level fields and `SDL_GPUGraphicsPipelineCreateInfo` has 9.** Counted
  from the pinned headers. We did not approximate a pipeline object; we built one.

### The mistake this lesson records

Extracting the fragment appeared to make the fill 10% faster than 3.10's published figure. Two
binaries differing only by the extraction, run alternately in one session: minimums say 2.5%
faster, medians say 1% slower — no measurable difference, and the 10% was session drift visible in
the data as both columns warming up. That broke 3.10's own pitfall ("never compare two numbers
taken hours apart") within a day, on the code that lesson was written about. 3.10's numbers stand.

## 2026-08-15 — "Based on the STATE and the project's claude instructions, work on the next."

Resumed from `STATE.md`, whose `next:` named **4.2 — The SDL_GPU Mental Model**. Produced the
lesson, four new source files, and the measurements behind every claim in it.

### The sentence the lesson turns on

**A call records work; it does not perform it.** Measured: 0.1879 ms of CPU calls describe
4.7815 ms of GPU work — **25.45×** — so the processor that issued the work is free for 96% of the
time it takes. Every object that is new in SDL_GPU exists to manage that one fact: the device is
the connection to a second processor, the command buffer the message, the transfer buffer the
shared ground, the fence the acknowledgement. The other five of the nine are renames of things
Modules 1–3 already built, and `verify_42` §G *tests* that claim rather than asserting it.

### The result that contradicts the advice

A full GPU sync every frame — the thing every guide forbids — costs **nothing measurable** when the
frame is display-bound: fence 0.761 ms, acquire falls 16.002 → 15.272, frame unchanged at 16.667.
On a GPU-bound workload the same sync costs **1.60×**. So the rule is neither "syncing is slow" nor
"syncing is free": **a sync costs the overlap you gave up**, and which regime you are in is a
measurement. The first version is why the bug reaches production — it measures perfectly until the
GPU becomes the limit.

### Settled three modules before Module 6 argues it

An `SDL_FColor` clear of 0.5 lands as byte **128** into a `_UNORM` target and **188** into a
`_UNORM_SRGB` one, and the second matches *our own* `linear_to_srgb_u8` at all five test values.
The encode reaches RGB only — one clear of (.5,.5,.5,.5) gives R=188, A=128 — and out-of-range
values are clamped, not wrapped. Hence the rule: **the clear colour is always linear light and the
format decides what is stored**, which is also why `gpu_present_target` picks its texture format to
match the swapchain's sRGB-ness. Get that wrong and the picture is washed out.

### The benchmark that could not be true

The first bandwidth figure was **763 GB/s on a machine whose bus is 273**. Two independent causes,
found in that order: the driver elided 48 identical blits (fixed by ping-ponging so each depends on
the last), and both textures were cleared *flat*, which lossless render-target compression squeezes
to nearly nothing (fixed with xorshift noise). After both, 4096² measures **277.6 GB/s** against a
published 273 — a benchmark landing on a number nobody in the experiment chose. Kept in the lesson
with both reasons, because "check that the number can be true" is the transferable part.

### The mistake this session records

An unchanged binary measured **120 fps and then 60 fps** minutes apart, briefly producing the very
exciting and completely false conclusion that fencing halves the frame rate. The window had opened
on a different display. That is 3.10's rule about comparing numbers taken hours apart, on a new
axis — and the fix was the same one 4.1 used: three binaries, run alternately in one session,
twice. It is now a pitfall in the lesson and an entry in LEARNINGS.md.

### What was built

`src/gfx/gpu_device.{hpp,cpp}` and `src/gfx/gpu_present.{hpp,cpp}` (new), `src/main.cpp` and
`CMakeLists.txt` (modified). `engine --gpu` runs a second program in the same binary — forced, not
chosen, because a window cannot be owned by both an SDL_GPU device and an `SDL_Renderer`, and every
HUD in Modules 1–3 is `SDL_RenderDebugText`. It puts the software rasterizer's picture on screen
carried entirely by SDL_GPU, with no shader anywhere, plus a live frame graph drawn with
`fill_rect` because text needs a font and a shader and both are later lessons.

## 2026-08-15 — `next` (Lesson 4.3: The Shader Toolchain)

Resumed from `STATE.md`. Built the shader pipeline into the build, four HLSL sources, a shader
loader, and the measurements behind every claim.

### What the lesson turns on

**One source, three binaries, and SPIR-V in the middle.** The pipeline has two stages and only
the first is a compiler: HLSL→SPIR-V (12.3 ms) then SPIR-V→MSL/DXIL/JSON (1.5 ms each). Because
everything right of the hub is a *translation from SPIR-V*, losing the front end costs the whole
toolchain rather than one backend — which is not a hypothetical: the machine this was written on
has a shadercross built without DXC, and it cannot read HLSL at all.

### The correction this session made

LEARNINGS.md said shadercross "ships as 3.0.0-preview". Checked: the header macros, the pkgconfig
file and upstream's own CMakeLists all say a plain **3.0.0**, and upstream has **no tags and no
releases**. So the note was imprecise and, more usefully, the rule it implied is impossible —
`CMakeLists.txt` pins SDL to `release-3.4.12` with a comment saying "never a branch name", and
there is no tag here to name. Corrected in place: **pin a commit SHA**.

### Three failures, measured, with opposite temperaments

- **A wrong register space** compiles, translates, loads and runs, then reads whatever is bound at
  the slot it named. Verified the correct mapping on our own output — `space1`→set 1,
  `space2`→set 2, `space3`→set 3 — with `spirv-dis | grep DescriptorSet`.
- **A wrong entry point is refused at creation**, with a message. Our HLSL says `main`; the
  generated MSL says `main0`, because `main` is reserved in MSL. `"main"` → REFUSED.
- **Wrong resource counts are accepted, all of them** — including 99 samplers on a shader with
  one. SDL's own FAQ names this as the commonest cause of a broken shader and nothing in the
  creation path catches it. Hence: read them from the reflection JSON, and *refuse to load* when
  it is missing rather than defaulting to zero.

So the API **checks the name and not the numbers**, and the two need opposite defences.

### The number that could not be true

`SDL_CreateGPUShader` measured **0.008 ms cold** — identical to the ninth call, so not a cache —
against 61.2 ms of build-time compilation. Eight microseconds cannot be MSL → machine code. The
first version of that measurement took the minimum of eight runs and reported 0.005 ms, which was
measuring the driver's cache by construction: the same error class as 4.2's flat-texture
bandwidth, caught by the same habit. Rewritten to report cold and repeat side by side.

**The prediction is published in the lesson rather than resolved in it:** the compile happens at
pipeline creation, because only there does the driver know the formats and layout the code must be
specialised to. 4.4's STATE entry requires that to be answered either way.

### What was built

`shaders/{triangle,textured}.{vert,frag}.hlsl` (new), `cmake/Shaders.cmake` (new — the first file
in `cmake/`, which ARCHITECTURE has listed as planned since Module 0), `src/gfx/gpu_shader.{hpp,cpp}`
(new), `src/gfx/gpu_device.{hpp,cpp}` (modified — `create(nullptr, …)` now gives a windowless
device, which SDL supports and a shader harness wants), `src/main.cpp` and `CMakeLists.txt`.

The CMake module **probes the tool at configure time** and prints which of three routes it got, a
technique worth keeping: when behaviour depends on how a tool was built, run it rather than reason
about it. Also recorded: an `add_custom_command(OUTPUT)` with nothing depending on its output never
runs, and the build succeeds with an empty directory.

## 2026-08-17 — `next` (Lesson 4.4: The First Triangle)

Resumed from `STATE.md`. Built the pipeline, the vertex buffer and the draw, and paid off the
prediction Lesson 4.3 published.

### The debt, settled — on the third attempt

4.3 predicted the compile happens at pipeline creation. **Confirmed**: `SDL_CreateGPUShader` is
~0.031 ms in every run and configuration, and pipeline creation never is — ~32 ms for the first in
a process, ~2.4 ms per new state permutation, 0.01–0.6 ms for one already compiled.

### The two wrong conclusions I nearly published

Timed one pipeline then the same description again and called the difference the compile; then
compared release (0.5 ms) against `debug = true` (33.5 ms) and called the difference the
**validation layer, at 66×**, with a figure and three paragraphs. Both were the same confound:
**Metal caches compiled pipelines on disk**, so the second measurement of anything is warm and a
"cold" run is only cold once per machine. Measured with a run-unique blend permutation in both
configurations, validation costs almost nothing (31.8 vs 34.5 ms).

Caught by running the engine again and seeing 0.077 ms where the log had said 42.376. Both wrong
versions are kept in the lesson, because the confound is more instructive than the conclusion.

### What creation does and does not catch

A colour format the target does not have: **created**, and the frame drew. An attribute the
shader never declared: **created**. No vertex layout while the shader has inputs: refused, with
an excellent message. And a shader in the wrong slot is worse than an error — vertex-in-fragment
leaves Metal's compiler service broken so the *next* creation crashes, fragment-in-vertex
segfaults outright. Both reproduced three times in an isolated one-trial program, then removed
from the harness, because a test that destabilises the process is not a test.

### The comparison Module 2 was for

The same triangle through `engine::fill_triangle` and through the GPU, rendered offscreen,
downloaded, compared per pixel: both 20,808; GPU-only **0**; ours-only 102; **disagreements
strictly inside the triangle: zero**. Our coverage is a strict superset and every extra pixel is
on one edge, one per row — a fill rule, not a bug. Figure 5 is drawn from that actual comparison,
via a patch the harness dumps, and the first attempt at that dump sampled a stretch where the two
agree exactly and produced a rectangle of solid agreement that argued nothing.

Also: coverage matched the geometry's area to 0.9922, and the centroid read 85/86/85 where a third
of 255 is 85 — Lesson 2.4's barycentric interpolation, in silicon, to one code.

### Verified in pixels rather than by eye

Screen capture is unavailable on this machine, so the engine's frame composition — clear, blit,
then a second pass that LOADs and draws over it — is checked by rebuilding it offscreen and
counting: 22,364 + 22,364 + 20,808 = 65,536 = 256². Every pixel attributable to one operation.
That is a better test than a screenshot anyway.

### What was built

`src/gfx/gpu_pipeline.{hpp,cpp}` (new) — `pipeline_desc` is a *class* because
`SDL_GPUGraphicsPipelineCreateInfo` holds pointers and a function returning one by value returns a
struct aimed at dead stack. `src/gfx/gpu_buffer.{hpp,cpp}` (new), `src/main.cpp` and
`CMakeLists.txt` modified. `[5]` toggles the triangle.

---

## 2026-08-18 — "Based on the STATE and the project's claude instructions, work on the next."

Lesson 4.5 — Vertex Buffers and Layouts. Real geometry on the device: `assets/torus.obj` through
an interleaved vertex buffer and a 16-bit index buffer, drawn seven times from one call.

### One scope decision, taken and recorded

The STATE block's plan for 4.5 asked for index buffers here; `docs/index.html` still listed them
under 4.6, "Index Buffers and Uniform Data". Followed the STATE note — porting a real mesh without
indices would have meant deliberately uploading 5× the data and undoing it a lesson later — and
retitled 4.6 to "Uniform Data and the Matrix Upload", which is a full lesson on its own (push
constants versus buffers, the alignment rules, the column-major payoff). No published lesson was
renumbered.

### The lesson's spine: nothing checks a vertex layout

Six deliberately broken layouts through `SDL_CreateGPUGraphicsPipeline`, and **it refuses exactly
one** — a shader input nothing supplies, which is also the one that would have been obvious
anyway. A pitch four bytes wrong in either direction, swapped offsets and a bogus attribute are
all created without a word.

So exercise 4.4.4 was promoted to a feature: `parse_shader_inputs` reads the `inputs` array out of
the reflection JSON the build has emitted since 4.3, and `pipeline_desc::check_layout` compares it
against the C++ layout. It catches three of the five, and the lesson says which two it cannot see
(a too-long pitch, swapped offsets) — a checker that implies total coverage is worse than none.

### Failure modes photographed rather than described

Three pipelines differing in one integer, rendered offscreen and downloaded. Pitch 32 draws a
torus in 3,696 px; 28 and 36 each draw a shattered cloud of about 5,000 — coverage goes *up*. The
error is *i* × (pitch error), so it accumulates, and **vertex 0 is always right**, which is how
this bug passes a three-vertex test. A wrong *offset* is diagnostically different: every vertex is
read from its own record, so pointing position at the normal collapses the mesh onto a unit
sphere. Scattered means the pitch; coherent but wrong means an offset.

### Numbers the lesson is built on

- **Indices:** 53,024 bytes against 221,184 expanded — 4.17×, and the index buffer removes 13× its
  own size. **0 differing pixels** between the two, max channel delta 0.
- **Invocations are a range**: 1,225–6,912 indexed against 6,912 exactly expanded.
- **A format answers two questions.** `UBYTE4_NORM` is 4 bytes and a `float4`. Cashed in by
  shrinking 4.4's vertex 28 → 16 bytes with the shader untouched: same 47,124 px covered, 22,494
  of them differing by at most 1 code of 255.
- **Widening measured, not assumed**: `FLOAT3` into a `float4` fills w with **1** on Metal —
  proven by making the missing component the instance scale, so coverage reads the answer (9,944
  px, exactly equal to a scale-1.0 reference).
- **Cache lines, both directions**: one vertex costs 1 line interleaved and up to 5 separate; a
  positions-only sweep costs 613 interleaved against 230 separate. Both true, which is why the
  production answer is a hybrid.
- **Instancing**: 196 bytes a frame against 53,024 that never move again — 0.370%.

### What was built

`src/gfx/gpu_mesh.{hpp,cpp}` and `shaders/mesh.{vert,frag}.hlsl` new; `gpu_buffer` gains
`gpu_stream_buffer` (persistent staging, `cycle = true`), `gpu_pipeline` gains `instance_buffer`,
`check_layout`, `size_of` and `shader_type_of`, `gpu_shader` gains the input reflection. Keys
`[6]`–`[9]` in `engine --gpu`. Harness: `scratch/verify_45.cpp`, eight sections, all pass.

### Two things worth remembering

`line` is a reserved word in HLSL and the parse error points at the semicolon. And the figure
pipeline needed a palette-snapping quantiser before run-length encoding did anything: quantising
channels independently across a smoothly shaded surface produces hundreds of near-identical
colours and no runs at all — 185 KB of SVG became 45 KB once the snap matched hue first and
brightness second.

---

## 2026-08-22 — `next` (Lesson 4.6: Uniform Data and the Matrix Upload)

Data that is the same for every vertex of a draw. The camera stops being seven `static const`
floats inside `mesh.vert.hlsl` and becomes something the program decides per frame.

### Two findings measured before a word was written

Both were checked first because both could have made the lesson wrong.

**The SPIR-V says `RowMajor` where the course has claimed column-major since Lesson 2.6.** Rather
than reason about it, I wrote a probe shader that reports one matrix element per pixel, pushed a
matrix whose element at *(row, col)* is `16·row + col + 1`, and read the 4×4 patch back. Every
element landed where our storage put it — **no transpose** — so 2.6's claim survives and the
`RowMajor` decoration is DXC's vocabulary rather than a statement about the bytes. That became
Figure 4 and a callout about not believing intermediates.

**SDL's header says uniform data "must respect std140", and our toolchain does not.** The
`Offset` decorations in our own compiled SPIR-V put a `float3` at 68 where std140 requires 80.
The rule in force is HLSL's constant-buffer packing — a vector may not *straddle* a 16-byte
boundary, but need not *start* on one. SDL's advice is still worth following because std140 is a
superset, and that is what the lesson recommends, with the reason.

### The failure, measured

A C++ struct with the same fields in the same order puts the trailing `float3` at 92; the shader
reads it at 96. Wrote (241, 242, 243), got **(242, 243, 0)** — shifted one float, zero on the
end, and every earlier field intact. A uniform layout bug corrupts the **tail**, which is the
mirror image of 4.5's pitch bug where vertex 0 was always right.

### A revision to 4.3

4.3 inferred that a wrong register space would be silent. Half right: `glslc` accepts it and the
JSON reflection is *byte-identical*, so 4.5's cross-check cannot see it — but SPIR-V → MSL
**refuses** it outright ("Descriptor set index for graphics uniform buffer must be 1 or 3!"). So
the build catches it, which is 4.3's own "compile offline" argument paying off from a direction
it did not anticipate. A deliberately-broken shader was written to measure this and then deleted,
because it cannot live in a build that must succeed; `verify_46` §D instead parses the
`DescriptorSet` decorations out of the shipped `.spv` files directly — twenty lines, no
dependency — so 4.3's advice now runs rather than being remembered.

### One measurement I published wrong and caught

The push-cost table first said 16 KB pushes ran at 43 GB/s and 4 KB at 3.8 — an elevenfold
difference in the throughput of a `memcpy`. That cannot be true, which is 4.4's rule. Fixed with
a fixed repetition count and best-of-seven; the honest numbers are ~14 ns of call overhead plus
~65 GB/s, and the comment in the harness records the wrong version and why it was wrong.

Separately: repeating a *large* push kills the process with no message at all, non-deterministically
between 24 and 32 pushes of 64 KB. Measured in an isolated program and deliberately kept out of
the harness — 4.4 settled that a test which destabilises the process is not a test — and handed
to the student as exercise 4.6.5 with the same warning.

### What was built

`src/gfx/gpu_uniform.hpp` (new) — two blocks and `packed_offset`, HLSL's packing rule as a
`constexpr` function so every block `static_assert`s against the rule rather than remembered
numbers. **No wrapper class**, deliberately, against the pattern every other GPU resource follows:
there is no handle and no lifetime. `shaders/uniform_probe.{vert,frag}.hlsl` (new) — the
instrument, with no vertex buffer at all so it cannot be measuring a layout by accident.
`mesh.{vert,frag}.hlsl` rewritten; `main.cpp` gains `probe_view` and the orbit camera it has had
since 2.9 but could not reach from the GPU path.

Also: giving the camera freedom immediately exposed the missing depth test, which 4.5 had hidden
by arranging the scene so nothing overlapped. That is in the expected-result section as something
to go and look at, and it is what 4.7 opens on.

---

## 2026-08-22 — `next` (Lesson 4.7: Textures, Samplers, and Depth)

The two ports Modules 3 were written for, plus the one piece of theory in Module 4 that is not a
port of anything.

### The ports landed as promised, which is the point

`depth_buffer.hpp` said in Lesson 3.1 that SDL_GPU keeps colour and depth as separate attachments
and that modelling the split then would make Module 4 a rename. `texture.hpp` said in Lesson 3.9
that its sampler enums matched SDL's enumerator for enumerator for the same reason. Both held: the
depth test is three pipeline fields plus an attachment, and the sampler port is two
`static_cast`s with a regression test (`verify_42` §G) that has been guarding the claim since
Module 4 opened. A lesson whose main content is "the plan worked" would be thin, so the length
went elsewhere.

### The depth-precision derivation, and two measurement bugs

Derived `z = (f/(f−n))(1 − n/d)` and `dz/dd ∝ n/d²` from 2.10's matrix, which gives **70% of the
depth range spent in the first metre** and `Δd = (f−n)d²/(f·n·N)` for the smallest resolvable gap.
Then measured it with a probe shader that writes clip position directly, and the measurement
matches to a few per cent from 0.05 mm at one metre to 412 mm at ninety.

Getting there took two wrong tables, both kept in the lesson:

1. The answer at a *single* distance is not a property of the format — it depends where that
   distance falls between two codes. The first table went **down** between ten and twenty-five
   metres, which is the tell that the experiment is being measured rather than the hardware.
2. The fix (sample nearby distances, take the max) then aliased: evenly spaced offsets were almost
   exactly one code wide at 25 m, so sixteen samples measured one situation sixteen times.
   Golden-ratio offsets fixed it. Third aliasing bug in the course.

### Reversed-Z, with its own control

Measured at **180× on D32_FLOAT** (2.2 mm → 0.012 at ninety metres) and **exactly nothing on
D16_UNORM** — which is what makes it believable, because the theory predicts no effect on evenly
spaced codes. Measured and deliberately *not adopted*: it touches the projection, the compare op,
the clear value and every later pass that reads depth, so it belongs with Module 6's shadow maps.
Exercise 4.7.4.

### stb_image, and the test for hand-rolling

First non-SDL dependency, pinned at a commit SHA (no tags — same as shadercross in 4.3). The
justification the master prompt requires is stated as a test: *is the hard part the subject?* For
OBJ yes, so we wrote it; for PNG no, so we did not. Containment: implementation macro in one
`.cpp`, no third-party type in any header, warnings suppressed at the boundary rather than by
editing the library, `STBI_NO_STDIO` so there is one notion of where files live.

### Also measured

`D24_UNORM` **is not supported on this machine** — the format a desktop renderer would hard-code.
An `_SRGB` texture returns byte 222 as 186, exactly the sRGB decode, free and before the filter.
And `assets/uv_grid.png` (generated, with a distinct colour per corner) let the uv-flip question be
answered byte for byte instead of by eye: 3.9's import-time flip stands.

### One build failure that was the right answer

A second `name_of(SDL_GPUTextureFormat)` in `gpu_texture.cpp` failed to link against Lesson 4.2's.
Extended the existing table instead of starting a second one.

---

## 2026-08-25 — "Based on the STATE and the project's claude instructions, work on the next."

Lesson 4.8: Porting the Module-3 Scene. The payoff of Module 4 — every piece existed, and what was
missing was the scene — followed by an audit, because two modules of convention work were done on
the promise that this would be an API change and not a maths change.

### The port, counted

Fifteen pipeline stages laid side by side. **Two are literally the same C++ function called from
both sides** (`parent_from_local`, `normal_matrix` — neither knows a GPU exists), eight became
fixed-function hardware, one was translated line for line, two were folded into a single per-frame
matrix, and **two could not cross at all**: the cull mode and the material, both of which are
pipeline state. That is Lesson 3.8's predicted bill arriving, and it is what turns one loop into N
draw calls. Everything structural in `src/gfx/gpu_scene.{hpp,cpp}` follows from those two rows.

### Two findings the port forced out, neither planned

**A vertex shader sees one vertex.** Three of the four built-in meshes carry no normals, and
`collect_triangles` had been quietly computing a face normal per triangle whenever it found none.
A vertex shader cannot — so the fallback moved into the importer as `engine::with_normals`, and
Lesson 3.8's flat/smooth *key* became a property of the vertex buffer (a cube's 8 positions become
36). First time in this course that moving to the GPU has taken something away, and it is named
rather than glossed.

**The naive normal matrix is invisible on boxes by construction.** The `[J]` toggle ported and
changed *zero* pixels, which looked like a broken experiment and is a theorem: a box's model-space
normals are its own axes, and a diagonal scale sends an axis to a multiple of itself, so the two
matrices differ only in a length that `normalize()` discards. Squash the icosahedron instead and
2,160 pixels change by up to 143 codes. The general lesson is about testing: **choose geometry that
is able to fail.**

### The audit, and a wrong hypothesis kept in the lesson

Both renderers, one scene description, compared per pixel. 86.99% byte-identical; the shading
equation itself within **one float ULP** across 12,288 comparisons; the disagreements each with a
cause (sub-pixel coverage on silhouettes, texture undersampling under minification).

The one that took work: a flat untextured floor reported **100% of 39,202 pixels differing**. The
obvious suspect was the sRGB encode, and a fourteen-point sweep *refuted* that — the two encoders
agreed everywhere, including at the floor's own value. A float-target probe then showed the GPU
fragment bit-identical to `shade()`. Only a fine sweep across 0.0044–0.0050 found the actual gap:
the 14/15 boundary is at 0.004580 for our `powf` and between 0.0045148 and 0.0045186 for the
hardware. One flat colour landing in that gap, 39,202 times. **A sweep is only evidence where it
has samples**, and the ten minutes that refuted the first hypothesis are in the lesson.

### Three harness bugs, all kept

A software reference written without near clipping (the floor's near edge is behind the camera, so
it skipped both triangles and the port looked catastrophic — *a reference that has been simplified
is not a reference*); a render pass whose attachments disagreed with the bound pipeline, which
produced an entirely plausible table; and the sweep resolution above.

### Also

The `--gpu` flag inverted as Lesson 4.2 said it would — `engine` is now the GPU scene,
`--software` is the reference, `--probe` is the old instrument. The HUD was **given up**, because
text needs a font atlas and a shader; `[V]` runs both renderers side by side instead, which is a
better instrument than the HUD was. And `verify_48` had to transcribe the demo's scene by hand
because `build_scene` lives in an anonymous namespace — the fourth harness in a row to want a
piece of the demo it cannot have, and the strongest argument yet for Module 5's engine/demo split.

---

## 2026-08-25 — `next` (Lesson 4.9: Debugging a Frame with RenderDoc)

The last lesson of Module 4, and the one where the tooling catches up with the renderer. Also the
lesson with the most honest-failure content of any so far, because three separate things went
wrong and all three are in the published text.

### The awkward fact, in the first paragraph

**RenderDoc does not support Metal** — quoted from its own front page — and this course is written
on a Mac, so the lesson is named for a tool the authoring machine cannot run. Said in §3.1 and
again in a callout at the top of §5 rather than buried ten paragraphs in. The RenderDoc walkthrough
is assembled from its Quick Start (panel names quoted verbatim); the Xcode walkthrough from
`SDL_gpu.h`'s own Debugging section, which turns out to be a page long, on disk, and exactly what a
Mac reader needs.

### A comment this codebase carried for four lessons was wrong

`gpu_shader.cpp` explained why shaders are named through a creation property while buffers have a
setter: "because a shader is immutable the moment it exists". Tidy, plausible, memorable, false.
`SDL_SetGPUBufferName`'s own docs say to prefer the property *for buffers too*, "to avoid thread
safety issues". There was no asymmetry to explain.

Fixed in four files (all naming now goes through creation properties, and the four transfer buffers
got names for the first time ever) and the comment is rewritten to **quote the wrong version
first**, which is the only form of correction that inoculates a reader. The transferable rule went
into LEARNINGS.md: *a confident explanation of why somebody else's API is shaped as it is, is a
hypothesis* — and it survived four lessons and a published listing because **nothing depends on a
comment being right**.

### The measurement took three attempts

1. No noise floor: reported a **negative cost for adding work**.
2. A two-run floor: still let −541.7 ns through, because one difference is itself a noisy sample.
3. A five-run spread and a 2× threshold — and then scaling the group count until the effect cleared
   the floor: 183.6 ns and 182.0 ns from two independent estimates. **The convergence is the
   evidence**, not either number.

All three are in §3.5, including the printout of the wrong one. Also paid off a promise
`src/main.cpp` has carried since Lesson 4.2: the validation layer costs 1.17× *on a three-draw
frame*, which is a per-call figure wearing a misleading ratio and the lesson says so.

### A debt declared unpayable

`gpu_mesh.hpp` has promised since 4.5 that "4.9's RenderDoc capture is where the real number finally
shows up" for vertex-shader invocations. It does not. Rather than inventing a number, §3.6 models a
FIFO post-transform cache, states every assumption, and names the exact counter to read on each
platform — and the model turned up something better than the original number would have been:
**reuse is a property of the index ORDER**. Shuffling the triangle order costs 2.83× with the
geometry untouched, which is why index optimisers exist.

### What got built

`gpu_debug.{hpp,cpp}`: `scoped_properties`, three named-create wrappers, `debug_group` (RAII and
deliberately **not movable**, because Metal scopes a group pushed inside a pass to that pass), and
`frame_log`. Four debug groups a frame, `[P]` to dump one, and `--trace` to dump one headlessly and
exit — which exists because a keypress-armed log cannot be tested without a GUI, and turned out to
be the genuinely useful artifact: a deterministic frame dump that runs in CI and diffs between
commits.

The log is recorded **from the statements that issue the calls**, and `verify_49` §D asserts it
against `draw_stats` — two counters from the same statements, which is a test a capture cannot give
you.

**Module 4 is complete.** Next is 5.1, the refactor, and the pressure for it is fully accumulated:
`main.cpp` is ~7,800 lines and four harnesses in a row have had to transcribe the scene by hand.

---

## 2026-08-25 — "Based on the STATE and the project's claude instructions, work on the next."

Lesson 5.1 — **The Refactor: Engine, Demos, and the Public API**. Module 5 opens.

The first act was not moving code. `main.cpp` gained `--shot PATH`: seven pinned frames (fixed
time, camera, light, every mode) rendered to one binary PPM and exit — 1,209,600 bytes, hash
`905BF27E`, captured from the **pre-refactor** binary. A refactor's whole claim is that nothing
observable changed, and a claim nothing can falsify is not a claim. The seventh frame was added
after the log admitted that the first six all reported `straddle = 0`: the near-plane clipper,
several hundred lines about to move, was never being called.

Then two passes, verified separately. **Move without changing:** 57 files renamed into
`engine/include/engine/…` and `engine/src/…`, 2,425 lines lifted out of `main.cpp` into four new
public headers (`projector.hpp`, `scene.hpp`, `soft_renderer.hpp`, `debug_draw.hpp`) and a demo
content library (`demos/common/demo_scene.{hpp,cpp}`), `src/game/pong.*` finally landing in a
directory for games. `cmp` → byte-identical. **Change without moving:** `collect_triangles` from
fifteen parameters to eight — `render_options`, `camera_view`, `collect_stats`, `std::span` — with
seven throwaway `clip_stats ignored;` variables deleted along the way. `cmp` → byte-identical
again.

The boundary is the include path, not the style guide:
`target_include_directories(engine PUBLIC include PRIVATE src)`, so a demo writing
`#include "gfx/raster.hpp"` now gets *file not found*. `stb_image` is PRIVATE and stops at the
boundary; `SDL3::SDL3` is PUBLIC, which is an admission rather than a choice and is named as
residue. `demos/hello_cube` is the standing acceptance test: 160 lines, public headers only, a lit
cube, and `--shot` so a build server can check it.

`verify_50` is the receipt the lesson opened by demanding — it **links** `demo_common` instead of
transcribing it, and reproduces the sandbox's picture to the byte (1,209,616 compared, 0 differ).
Two of its own probes turned out to be worthless (a normal-matrix bug is invisible on boxes by
construction; `normal_source` cannot matter on meshes carrying no vertex normals — `fell_back =
132` said so), and both failures are in the lesson.

Measured rather than asserted: private-source rebuild 0.42 s against a public header's 0.97 s;
37/37 headers compile alone; the umbrella costs only 22% because SDL already dominates the
preprocessed volume. §7 names the four things still on the wrong side of the line and which lesson
pays each. Module 4 closed; `index.html`, `conventions.html` (new §10b) and `math-toolbox.html`
reissued at the boundary.

---

## 2026-08-26 — Collapsible code listings

> some of the inline code files can be long, so they should have the ability to be collapsible and
> collapsed by default.

Answered two design questions before building: a **12-line peek** rather than a fully-hidden
listing (the file-header comments in this codebase are real teaching content), and an
**Expand all** control persisted in `localStorage`, because find-in-page can match text inside a
clipped listing but cannot scroll to it.

Then, on seeing the out-of-scope badge bug reported at the end of the plan:

> add the out of scope change as well in a separate commit.

Shipped as two commits: the `.tag mod` → `.tag modified` badge fix plus its regression guard, then
the fold itself. No lesson prose was touched and no lesson was regenerated — the fold is one
`max-height` rule in the shared sheet, which is a no-op on the ~560 listings short enough to
ignore it.

> ok, work on the four failures.

Cleared all four, and the corpus reached **100/100 page-checks** (50 pages × 1280px and 390px) for
the first time. Two were SVG label collisions fixed in place. The other two turned out not to be
page bugs at all: bare `<pre>` outside a listing had **no** `overflow-x` rule, and `p.mono` had
never been given a declaration in the repo's entire history — 16 hand-aligned numeric walkthroughs
had been rendering in the body serif since Lesson 3.3. Both fixed in the shared sheet, which also
cleared latent breakage on three lessons that were not among the four.

> Based on the STATE and the project's claude instructions, work on the next.

**Lesson 5.2 — The Platform and Application Layer.** Built both arrangements of the fork STATE
named: `engine::platform` (a lifecycle layer — you keep the loop) and `engine::app` +
`ENGINE_MAIN` on SDL3's main callbacks (the engine keeps it), with `app` implemented *on*
`platform` so the library path stays first-class. Every SDL3 signature was read out of the
vendored `SDL_main.h` / `SDL_init.h` / `SDL_main_callbacks.c` rather than remembered, including
the three lines that prove Lesson 1.2's ordering contract survives the inversion.

The layer decided the seam 5.1 left open: **admit SDL, own its lifetime** — a wrapper that hides a
library you will never replace is cost with no benefit, and the argument is written into the
header. Three surfaces turn 4.2's window-claim rule into an enum and add `headless`, which
finally makes `--shot` runnable without a display (the pre-5.2 shot called `SDL_Init(SDL_INIT_VIDEO)`
and never used it, so the test built for CI could not run in CI).

Payoff, measured: **48 lifecycle SDL calls across the demos became 3**; `hello_cube` 160 → 96 code
lines; and **Pong left `sandbox` to become its own executable** — 87 lines, no `main`. `sandbox`
adopted `platform` and kept its own loop deliberately, with the reasons written down. Golden image
byte-identical, `hello_cube --shot` byte-identical, `--trace` unchanged, verify_45–50 all still
pass, and a new `verify_52` at 66 checks / 0 failures — one of which found a missing guard in
`iterate` that SDL's own loop would have hidden forever.

Page infrastructure found two latent bugs on the way: `nofold` was honoured by `course.js` and
ignored by `course.css`, and a Further Reading list without `class="reading"` pushed the page
sideways at 390px. Both fixed at the source; corpus back to **102/102**.

> next

**Lesson 5.3 — Logging, Assertions, and Errors Without Exceptions.** Opened by counting: 197
logging calls, every one of them `SDL_Log` — which `src/SDL_log.c` shows is
`SDL_LOG_CATEGORY_APPLICATION` at `SDL_LOG_PRIORITY_INFO` — so a fatal error and a curiosity
printed identically. And *five* different conventions for reporting failure, not the four the
resume note claimed.

The decisive fact came from reading SDL rather than designing: its default priority table is
`app=info, assert=warn, test=verbose, *=error`, and `SDL_LOG_CATEGORY_CUSTOM` is where
applications begin — so **moving the engine onto its own categories makes it silent by default,
free**. That made 5.2's "don't wrap a library you won't replace" policy pay out a second time:
`log.hpp` + `log.cpp` are 200 lines of names, a compile-time floor, a two-pass `--log` parser and
a chaining file sink, and nothing else.

76 call sites converted by a written rule rather than by hand (`convert_logs_53.py`, which prints
its classification for review; four were corrected). Demos deliberately keep `SDL_Log` — a demo
*is* the application. Assertions got three macros and an honest account of SDL's unusual ones
(the `while` loop that makes RETRY real, the `sizeof` that makes disabled conditions unevaluated,
and `SDL_GetAssertionReport` making assertions **testable**).

Two things worth keeping. **Measuring in four build configurations found a real bug in my own
`ENGINE_VERIFY`**: SDL gates on `__OPTIMIZE__`, I gated on `NDEBUG`, so at `-O2` it compiled to
4 bytes and stopped evaluating its expression — the exact bug the macro exists to prevent. And
the lesson **declined to invent an error type**, because the engine had already converged on one
twice a module apart; `image_status` became `image_report` and that was the whole conversion.

Golden byte-identical, verify_45–53 all pass (53 runs in three build configurations), corpus at
**104/104**. The visual pass caught two figures wearing each other's captions — invisible to
every automated check.

## 2026-09-02 — "Based on the STATE and the project's claude instructions, work on the next."

> Based on the STATE and the project's claude instructions, work on the next.

Lesson 5.4 — **Handles: Generational Indices**. The pressure was already written down in the
codebase, in three separate files, by me, at three different times: `hello_cube`'s "the data must
outlive every frame that uses it", `model_state`'s admission that it was "safe because of the
order two things happen in", and 4.8's mesh cache comparing **five things** to answer "is this the
same mesh?" while its own comment called four of them "the shabby version of" a handle. All three
survive for one reason — nothing in this engine is ever destroyed — and 5.5's asset system ends
that.

Derived rather than decreed, from the three ways a reference goes wrong: dangling, aliasing,
relocation. The turn is the middle one — a **bare index makes aliasing worse**, converting a
probable crash into a guaranteed silent wrong answer, which is what motivates the generation
instead of asserting it. 32-bit handle split 20/12 with the wrap arithmetic actually done
(68 s at one recycle per frame, 4.7 days at one per level load), generation 0 reserved so the null
handle is all-bits-zero for free, and a phantom template parameter making mesh and texture handles
uninterchangeable at zero runtime cost.

Chose **dense storage over a slot-indexed array**, at ~30 extra lines, because sparse iteration is
exactly what 5.6 is about to measure — and because swap-and-patch removal moves a *surviving*
object to a new address while its handle keeps working, which is the only real proof that a handle
is not a pointer with extra steps. `slot::dense == 0xFFFFFFFF` doubles as the occupancy flag.

Converted one subsystem end to end (meshes), as 5.3 did, and deliberately did **not** fold in
5.3's residue. Six owning geometry members in `demos/` became zero. `scene_object` 160 → 96 bytes.
The 4.8 cache key went five tests → two. A resolution costs **+0.13 ns** over a dereference,
measured five times, which is why the renderer resolves once per object and not once per vertex.
`collect_stats` gained an `unresolved` counter — a field that could not previously exist, because
a dangling span is not detectable.

Two things kept honest rather than hidden: §D of the harness **exhibits the wrap failure**
(4,095 recycles of one slot, then the original handle resolving to the new occupant), and the
lesson names the API cost — `collect_triangles` went 8 → 9 parameters, and a global pool was
refused because `sandbox` ends the lesson with two `mesh_pool`s in one frame.

Golden byte-identical for the fourth lesson running (`905BF27E`, 0 bytes differ), `hello_cube`
likewise, `verify_54` at 68 checks / 0 failures in two build configurations, page checks green at
both widths. The visual pass caught two figure collisions the automated checker passes over —
row labels running into the first column, and a divider rule striking through a line of prose.

> next

## 2026-09-02 — `next` (Lesson 5.5: The Asset System v1)

> next

The policy on top of 5.4's mechanism, and it answers the three questions a pool does not: where a
mesh comes from, how asking twice gives you the same one, and — **the word this module has been
building towards** — how to unload it. Worth stating plainly: *nothing in this engine had ever
freed anything*, in fifty-four lessons, which is why 5.4's whole argument had to be made in the
abstract.

`engine/asset/` is a new directory (not under `gfx/` — an asset system loads meshes, images and
Module 7's sounds). `search_path` makes **a name not a path**, with ordered roots where order
*is* the feature: mods, localisation packs, live editing and test fixtures are one mechanism seen
from four directions. It is also now the only caller of `SDL_GetBasePath()` in the engine; there
were two, the second written by copying the first, plus the demo assembling strings around them.

The design decision is a **refusal**. No reference counting, argued from what a handle *is* rather
than from taste: a count needs a copy constructor, a destructor and a pointer to the store, which
costs four bytes, trivial copyability, `memcpy` into a component, and fixup-free serialization —
every property 5.4 existed to obtain. So explicit unload, safe to get wrong *because* staleness is
detectable. The one unavoidable rule is **derived assets**: owned by their source, cascading
transitively, refused when the source is already gone. That closes the hole 5.4 left open on
purpose, and the sandbox mesh cache's eviction became one line — `contains(cpu)` — because a cache
keyed on a handle finds out by asking the question it was already asking.

Two bugs found and kept. **The first smoke run** double-logged a refused name — 5.3's rule broken
by the lesson after it; `resolved_path::refused` is the fix. **The first harness run** found a
real one: `insert_mesh("cube")` stored `"cube"` while `find_mesh("cube")` looked up
`"cube|flip=1"`. Two key spaces wearing one name, silent. General rule, and it is the same shape
as reserving generation 0: **the default configuration must serialise to nothing.**

And the measurement had to be corrected before it was true. The first version stacked `read`
beside `parse` (but `load_obj` opens the file itself) and stacked `validate` (which the store does
not do), totalling 6.20 ms for a 3.69 ms operation. Corrected: **the acquire is the parse**, 99.9%
of it; resolve + read 200 KB + uv flip + store are together 0.55%; the cache is 14,771×. A
finding fell out of the fix — the demo's `validate()` costs another 66% of the acquire and has
been quietly doubling load times since Module 3.

`[Bksp]` frees the model out from under a scene still drawing it: one object vanishes,
`unresolved = 1`, nothing else changes. Golden byte-identical for the **fifth** lesson running;
verify_45–55 all pass (three ported, one check updated to assert the new contract with the reason
written beside it); 85 checks in two build configurations; page checks green at both widths.

> next

## 2026-09-02 (c) — `next` (Lesson 5.6: Data-Oriented Design: Why Scene Trees Creak)

> next

The lesson that has to **earn** the ECS rather than assume it, so it is mostly an experiment.
Six scene layouts, two workloads, five sizes, on the engine's own `transform`. It changes no
rendering code at all — and the golden staying byte-identical is not an achievement this time, it
is the consequence of correctly deciding to change nothing.

Ships one header. `engine/core/bench.hpp` exists because 5.3, 5.4 and 5.5 each hand-rolled the
same A/B timing loop slightly differently — 5.5's own "three copies means the idea has no name",
turned on the course's own tooling. Four rules: alternate the arms, report median **and** spread,
store through a `volatile`, and **check both arms computed the same answer**. That last one is the
rule people skip and it caught two real problems here.

**Read the left half of the table first, because it is the half nobody publishes.** Below a
thousand objects every layout is within 13% of a flat array: scattering objects across the heap
costs nothing, walking a linked tree costs nothing. The knee is between 1,000 and 10,000, which is
where 96 B/object leaves L2 — a property of the cache, not of the design. Our scene is four
objects, so §5.5 says plainly that nothing here justifies changing the renderer.

Three results contradicted what I expected, and all three survived a correction to the experiment.
**SoA's win on the full-transform workload is vectorisation, not cache** — identical at 384 bytes
and 9.6 MB, and 1.00× at every size under `-fno-vectorize`. The cull workload's win *is* the cache,
in isolation. So the rule is not "use SoA": split the data a loop does not read away from the data
it does, and **the prize is the fraction you leave behind** — 60 of 96 buys nothing, 12 of 96 buys
5×. **A polymorphic virtual call costs the same as a monomorphic one** (within 4% at every N), so
it is not misprediction; flat across N, so it is not the vtable load; what is left is the inlining
it prevents. And **the heap fragmentation the benchmark carefully arranged is not controllable at
all** — matching the spacer size to the object size moved a headline from 1.09× to 1.98× and
looked like a fix, but the same code gives 0 adjacent objects in one process and 99,411 of 99,999
in another. Adjacency is a property of the process. The resolution is a protocol: the benchmark
reports its own allocation layout before it reports a timing.

Three ways a microbenchmark lies, all three hit here in order: a timer coarser than the work
(0.0000 ns/item), a loop the compiler deleted (0.166 ns for four matrix builds — 2.3 cycles for
nine multiplies and sixteen stores, which is not physically possible), and an accumulator that
*was* the bottleneck. Every one was found by arithmetic, not suspicion. A fourth confound halved a
headline: the accumulator read 5 of a matrix's 16 entries, which let every **inlined** arm skip
work the virtual one had to do — `virtual` read 3.4× and actually reads 1.7×.

verify_56 at 36 checks / 0 failures, page checks green at both widths, all eleven harnesses pass.
The figure pass caught the 5.3 trap again — figures numbered by authoring order rather than page
order — plus a label sitting on two shapes that no automated check looks at.

> next

---

## 2026-09-04 — "Based on the STATE and the project's claude instructions, work on the next."

> Based on the STATE and the project's claude instructions, work on the next.

Lesson 5.7 — An ECS from Scratch: Storage Design. A design lesson, so the deliverable is a
**decision with its evidence attached**: no engine code changes, no CMake change, and the golden
stays byte-identical for the seventh lesson running. 5.6 produced three constraints and then
refused to choose between archetype and sparse set, because both satisfy all three; 5.7 takes the
measurement that does separate them — and takes it **before either is built**, which is possible
because the designs differ in exactly two operations and both are access patterns that
`scratch/ecs_probe.hpp` simulates in three hundred lines with no entity manager, registry or type
erasure in the way.

**The query result is not one number.** Identical source code spans 0.96× to 2.40× at 100,000
entities depending only on how much work the loop body does and whether the pools happen to share
a dense order — so any comparison quoting one figure for "sparse set overhead" is quoting
whichever its benchmark happened to build. The lesson therefore measures both ends of both axes
and says so. Rebuilding with `-fno-vectorize` did two jobs, as it did in 5.6: it killed the n = 4
anomalies (the archetype's *cheap* query was non-monotonic in K — 2.58 ns at K=3, 0.87 at K=4,
which is a compiler and not a cache), and it exposed the mechanism. **On a real body with codegen
held still the redirect costs 1.00× — nothing at all — up to a thousand entities on the
worst-case world**, because it is latency in the shadow of arithmetic already in flight. It only
bites when the working set leaves cache **and** the orders have diverged; either alone is free.

**What decides the lesson is the other operation.** Widening an entity from four components to
twelve — eight the operation never reads or writes — takes an archetype from 13.10 ns to 58.48 ns
per structural change and leaves the sparse set at 4.25 → 4.23. The byte count predicts 2.3× and
the truth is 4.5×, and the correction generalises: the cost is *independent memory streams
touched*, two per column per move, because a column is a separate allocation.

Then the arm that made the recommendation confident rather than grudging. A **group** sorts two
pools into a common dense order so index *i* means the same entity in both; the query then reads
no sparse entry at all and walks something byte-identical to an archetype chunk — measured at
**0.99×** of a real archetype on the archetype's own best case. So **the migration only runs one
way**: a sparse set can be given an archetype's query later, one group at a time; an archetype
cannot be given O(1) structural change at any price. That asymmetry, not any ratio, is the
argument.

Counterweights kept because they argue the other way: archetype fragmentation costs only 1.12× at
worst even at two entities per chunk; the sparse set pays 12.8 MB of index at 32 component types
and 10⁵ entities, ~80% of it meaning "absent"; every archetype number is an upper bound because
the probe's columns are statically typed and a real one's cannot be; and the strongest unmade
argument for archetypes — *batched* structural change — is stated as exercise 10.5 along with
what it would take to change the answer. The lesson also refuses to let `pool<T>` decide it:
5.4's pool *is* a sparse set, and choosing an architecture because we own something shaped like
one is choosing by accident. Convenience is admissible as a tiebreaker and inadmissible as
evidence.

verify_57 at 54 checks / 0 failures at both `-O0` and `-O2 -DNDEBUG`; verify_45–57 all green;
page checks `pass: true` at 1280 and 390. §E caught a real bug and is why it churns 200 frames:
the archetype's row map has to be written **after** the source chunk is re-packed, because when
the moved entity was the last row, re-packing patches that entity's own row entry. The figure
pass caught three more things no automated check looks at — a colour pattern carried by fill
alone that rendered as 32 identical outlines, two adjacent text runs with no space between them
(the 5.5 defect, again), and an annotation that contradicted its own caption.

> next

> why do all the current and past html files have the STATE block at the end? we already have the
> STATE.md file which is supposed to be the definite state reference.

**Answer:** because the per-lesson block is **older than `STATE.md`**, and nothing retired it.
CLAUDE.md §9 mandated it when there was nowhere else to put one; 0.1 shipped with a block on
2026-07-16, `STATE.md` appeared five lessons later at 0.6 (`cba92f1`, 2026-07-17) and took over
the resume-key job, and §9 was never amended. Both ran for 46 more lessons. By 5.7 that was
**3.97 MB — 22.2% of `docs/lessons/`**, worse than the 18% CSS duplication that forced the
shared-asset extraction; 5.7's own block was 60% of its page and byte-identical to `STATE.md`'s
(4,433 lines each, verified after unescaping). The user chose "strip all, amend §9".

| Decision | Choice | Why |
|---|---|---|
| Strip all 52, or keep Modules 0–3's small ones as period snapshots? | **Strip all** | The standing rule was already "only the newest lesson's STATE block tracks reality" — 51 of 52 were stale *by design*. §6's Recap & Next, present in every lesson, already does the reader-facing job. Git keeps the history. |
| Replace with a 3-line stub pointing at `STATE.md`? | **No** | A stub is a fourth place to forget to update. The lesson ends at Further Reading. |
| How to verify a 53-file mass deletion? | **`--numstat`: 0 insertions** | 54,907 deletions and *zero* additions proves no regex over-matched, ate a `<nav>`, or re-indented anything — a stronger guarantee than reading the diff. Then a tag-balance parse, `apply-shared.py --check` (57/57 pages), and real Chromium over HTTP. |
| Amend §9 how? | **In §7's house style** | §7 already documents its own amendment with a "what was knowingly given up" note. §9 now matches, and records that **`STATE.md` is append-and-merge** — which until now lived only in a memory file. |

Also removed, because deleting a rule means deleting its scaffolding: three dead `.state` rules in
`course.css`, the template's orphaned `SECTION 12 — STATE BLOCK` banner, two checklist lines (§11
and `docs/_template/README.md`), and a `course.css` rationale comment that named `.state pre` as a
co-restater of `pre { overflow-x: auto; }` — a selector that would no longer exist. Grep the class
name, not just the markup.

Net: **56 files, 7 insertions, 54,945 deletions.** No lesson, no engine code, no CMake change;
still 52 of 94, `next:` still 5.8.

> why are you appending a letter to the memory files for the same day? i had explicitly asked to
> merge in the same date file, just fix it for today's file.

Correct. `memory/2026-09-04-b.md` merged into `memory/2026-09-04.md` as a second `##` section
(H1 broadened to name both items; `## Next` kept last, since it is the resume pointer) and the
`-b` file deleted. The suffix came from copying the older `2026-09-02{,-b,-c}.md` files, which
predate the instruction — history, not a pattern. Older dates left untouched as asked. Recorded
as a standing convention so it does not recur.

> Based on the STATE and the project's claude instructions, work on the next.

**Lesson 5.8 — The ECS Runtime.** Built what 5.7 chose, in four header-only files under
`engine/include/engine/ecs/` (public headers 47 → 51, no CMake change to the library):
`entity.hpp` (the id + a generational allocator with a LIFO free list), `pool.hpp` (`pool_base`
with four cold virtuals + `pool<T> final`, the sparse set), `registry.hpp` (the world, plus
`component_id_of<T>()` type erasure with no RTTI), `view.hpp` (the query, leading with the
smallest pool). Plus `demos/ecs_swarm/` — 121 entities, six component types, four systems, one
new target — and `scratch/verify_58.cpp`, 101 checks in seven sections.

Opened by throwing away the expected argument: 5.6 measured that below a thousand objects every
layout is within 1%, and the demo has 121, so **speed is not the reason**. The reason is that
`scene_object` has been accreting fields since 3.1 and a struct is a promise that every instance
has every field. Twenty-four entities in the demo are invisible because they have no `geometry`
component, not because anything hid them.

Five decisions recorded rather than assumed: the entity reuses `handle`'s bit layout but is its
own type; `dense_` stores the full entity word so the staleness test is writable at all; the
`static_cast` behind type erasure is safe *because the id created the pool*; every `pool_base`
virtual is cold, by design, because 5.6 measured 1.5–1.7× at every world size; and
`entities()` returning `span<const entity>` for every `T` is what makes "lead with the smallest
pool" five lines with no metaprogramming.

**101 checks / 0 failures** (99 in debug, 2 skipped and said so); `verify_45`…`57` still green;
golden byte-identical for the **eighth** lesson — nothing renders through the ECS yet, and the
lesson says so. Measured: 200 frames of churn create 518 entities and end at **220 slots**
(rule 4's premise); a 60/30/12 view walks 12 candidates, not 60.

Also fixed `scratch/build_57.py`, which still stamped the retired STATE block — re-running it to
repoint one navigation link would have re-added 331 KB. Amended and proved by rebuilding 5.7 to a
temp file and diffing it against the shipped page.

`next:` is now 5.9 — Transform Hierarchy and the Camera System.

> next

**Lesson 5.9 — Transform Hierarchy and the Camera System.** Two header-only files under
`engine/include/engine/ecs/` (public headers 51 → 53, no CMake change anywhere):
`hierarchy.hpp` (`parent` and `world_transform` components, `set_parent` refusing cycles,
`destroy_subtree`, and a level-order resolver) and `camera.hpp` (`camera`, the `active_camera`
tag, `look_along`, and the three functions that read a camera entity). Plus `rigid_inverse` and
`is_rigid` in `math/mat4.hpp` — Lesson 2.9's derivation extracted now that a camera has a
placement to invert.

The maths cost nothing: `parent_from_local` has been called that since Lesson 2.8 *precisely so
this day would change nothing*, and it did not change by a character. **The order was the
lesson.** A parent must be resolved before its children and a pool hands entities back in
insertion order — churn a 48-entity tree the way a running game churns it and twelve sit ahead of
their own parent. Three visit orders were measured on a probe of plain arrays (5.7's method) before
one was shipped: recursion runs 3.34 → 13.55 ns/entity from depth 1 to 32 while level order runs
3.39 → 4.94, with a control row at depth 1 where the ratio must be and is 1.01×.

Two optimisations measured and **refused**, each with its number: packed rows (~1.6 resolves per
topology change to buy ~30% at a scale this engine has not got) and dirty flags (crossover at ~25%
moved, **1.29× slower** at 100%, which is what an animated scene does). The amplification is the
part nobody quotes — moving 10% of a depth-8 tree dirties 36% of it.

`ecs_swarm` is now three levels deep — sun → planet → moon — with a camera entity that can be
parented onto a moving planet. **73 checks / 0 failures**; `verify_45`…`58` still green; golden
byte-identical for the **ninth** lesson.

Also caught and fixed a pipeline bug of my own making: re-running `build_58.py` to repoint one
navigation link spliced 5.9's demo into 5.8's listings, because listings are read from the live
repo. Fixed with a pinned snapshot, verified byte-identical to the file at commit `dfbdb0f`.

`next:` is now 5.10 — Input Mapping, ImGui, and Debug Draw.

> next

**Lesson 5.10 — Input Mapping: Actions, Not Keycodes.** The curriculum grouped input mapping,
Dear ImGui and debug draw into one lesson; that is three engine subsystems with three separate
design arguments, and §3.8 forbids truncating to fit. **Split**: 5.10 is input mapping, 5.11 is
the ImGui + debug-draw tooling pair. Module 5 goes to 11 lessons, inside its stated 9–11, and the
course total to 95.

Shipped `engine/core/actions.hpp` + `actions.cpp` (53 → 54 public headers; first new *source*
file since 5.5, so `engine/CMakeLists.txt` gained a line) and the `on_input()` hook in
`platform/app.{hpp,cpp}`.

The lesson **measures nothing and says so** — the alternatives differ in what they can express,
not in cost, and manufacturing a benchmark would attach a number to a decision the number did not
make. One mechanism covers buttons and axes: every binding contributes a signed float and an
action's value is the sum, so holding both halves of an axis gives exactly zero with no rule
anywhere saying so.

Two decisions that are invisible until they bite, both tested on purpose. **An edge is a change
in the action, not in a signal** — bind one action to a key and a mouse button, press the second
while the first is held, and a binding-derived edge fires twice for one intention. **A fixed step
needs a second kind of edge** — `on_fixed_step` runs 0..N times, so a frame edge read there fires
twice on a two-step frame *and* is lost on a zero-step one; a four-deep press queue closes both,
and the cap is a decision rather than an overflow.

`update` is templated on a C++20 `concept` — the course's first — because `input::update()`
samples SDL's live keyboard state and a test could not otherwise exist. **Declined to add gamepad
support**, out loud: it could not be run here, and untested device code is a liability that looks
like support.

**62 checks / 0 failures**; `verify_45`…`59` still green; golden byte-identical for the **tenth**
lesson. Pinned 5.9's `ecs_swarm` snapshot in `build_59.py` before touching the demo — the trap
that bit `build_58.py` last session.

`next:` is now 5.11 — Dear ImGui and the Debug Draw System.

---

## 2026-09-05 (b) — "Based on the STATE and the project's claude instructions, work on the next."

> Based on the STATE and the project's claude instructions, work on the next.

Lesson 5.11 — Dear ImGui and the Debug Draw System, which completes Module 5 at 11 lessons and
the course at 56 of 95 published.

Two subsystems, one lesson, because they are one thing: the tooling UI and the tooling in the
world. **The debug-draw rework was a design problem with one root** — two of `line3`'s six
parameters are renderer state, so only the renderer could call it, it worked on one surface, and a
line lived exactly one frame. Removing those two arguments fixes all three, and the fix ships as
*two headers whose include lists are the interface*: `gfx/debug_lines.hpp` includes maths, a
colour and the standard library and **nothing that can draw**, so a physics system can queue
without compiling a renderer. Nothing in `debug_draw.hpp` was deleted — it became the backend, and
`draw_debug_lines()` is a four-line loop over `line3_world`.

Lifetimes got the argument they are owed: **16.7 ms at 60 Hz against the ~250 ms a person needs**,
so a per-frame drawer can show state and never events. The expiry rule tests before it subtracts,
which removes a dependency on `dt` rather than getting it right — measured in `float`, the variant
with a strict `<` keeps a one-frame line *for ever* when `dt` is zero, which is a paused clock, a
`--shot`, or a breakpoint.

Dear ImGui went through the **public** boundary where `stb_image` was hidden entirely, and the
distinction is *concept versus vocabulary*. 41,385 lines not written against 182 that own the
lifecycle. `begin_frame()` goes first in `on_input()`, not beside the panels, because the capture
flags are computed inside `NewFrame` — one hook late costs exactly one frame of input leakage,
every time.

The input seam turned out to be the subtlest part. Two consumers of one keyboard, arbitrated on
**levels, never by routing events**, because a level is only corrected by the event that
contradicts it and a stolen key-up is a key held down for ever. 5.10's concept paid for itself:
`masked_input` is a new type satisfying it and `action_map` did not change by one character. And
**a delta cannot be masked by masking one of its endpoints** — the shipped virtual cursor gives
+10 on the release frame where freezing the position gives +70, which is the version that ships
and whips the camera round.

**60 checks / 0 failures** in debug and release; `verify_45`…`510` still green; golden
byte-identical for the **eleventh** lesson — this time across a signature change on the reference
render's own call path. Pinned `demos/ecs_swarm/main.cpp` *and* `actions.hpp` in `build_510.py`:
the demo was expected, `actions.hpp` was not, and it is the reason the rule is now "pin every file
the page lists that a later lesson touches".

`next:` is now 6.1 — Linear and sRGB: The Gamma Lesson, and Module 6 opens there because every
lighting result in the module is wrong until the colour space is settled.

---

## 2026-09-05 (c) — `next` (Lesson 6.1: Linear and sRGB — The Gamma Lesson)

> next

Module 6 opens, and it opens here because **every lighting result in the module is wrong until
the colour space is settled** — there is no point deriving a BRDF whose inputs are not quantities
of light.

The lesson turns Lesson 1.6's rule into a **pipeline**: two conversions, at the edges, with light
in between. The difference from 1.6's per-operation conversion is structural rather than a matter
of diligence — converting at the edges makes the middle a region where ordinary arithmetic is
valid *because there is nothing else there*.

Applying that as an **audit** — fifteen conversion sites, each given a job — left one row over.
**The GPU path had an input edge and no output edge at all.** SDL claims windows with
`SWAPCHAINCOMPOSITION_SDR`, whose own header says "pixel values are in sRGB encoding", and
`scene.frag.hlsl` has returned linear *light* into it since Lesson 4.8. Measured on real
downloaded pixels: **linear 0.5 stored as 128 where 188 was meant.** The error is a ratio — **13×
too dark in shadow, 1.1× near white** — which is the whole answer to how four modules of looking
at the picture missed it, and why 4.8's pixel-by-pixel comparison sat on top of it and reported
87% agreement: that harness built its own `_SRGB` target and tested a configuration the shipped
program does not use.

The theory is derived rather than quoted. The encoding is a **budget** (26 codes in the darkest
tenth spent evenly, against 90 under sRGB; 8 bits of linear light needs ~12 to look as smooth),
and the linear toe falls out of the slope of x^(1/2.4) being **infinite** at zero. `pow(x, 1/2.2)`
is a different curve and is off by **8 codes** down in the toe.

The fix is one call — asked, set, and then **read back** — with the answer stored as a
`gpu_report` field so a renderer and a harness cannot silently disagree again. A shader fallback
covers machines that refuse, and is explicitly the *second*-best answer, because hardware blending
happens after the fragment shader. Found a latent second instance on the way: `set_present_mode()`
passed a literal `SDR` and would have undone the fix on the first vsync toggle.

**34 checks / 0 failures**; `verify_45`…`511` green; and the golden **byte-identical for the
twelfth lesson** — which this lesson's own plan predicted it would not be. The prediction failed
for a statable reason, and the reason is the finding: the software renderer had been right since
1.6, and the whole defect was on a stage the reference render never touches.

`next:` is now 6.2 — Radiometry-Lite and What a BRDF Is, where the golden genuinely is at risk,
because the π currently hiding in the light's intensity belongs in the BRDF.

---

## 2026-09-06 — "Based on the STATE and the project's claude instructions, work on the next."

Delivered **Lesson 6.2 — Radiometry-Lite: What a BRDF Is** (58 of 95 published), and the shape of
the lesson was decided by a probe rather than by the plan.

The plan in `STATE.md` predicted the golden would break: "if the π lands in the BRDF, every shaded
pixel moves". It was right about the mechanism and wrong about the outcome, because it assumed the
light would keep its old value. Deriving the exposure — a white Lambertian square-on to irradiance
π renders at exactly 1.0 — makes the two parameterisations the same product, so the interesting
question became whether they are the same product *in floating point*. Measured: **154,240 of
342,225 sampled results move by one to two ULP, and zero 8-bit codes move**, through both
encoders. The golden is byte-identical for the **thirteenth** lesson, and here that is the
*measurement* — the negative control passing — rather than a survival.

The lesson's own content: four radiometric quantities with units; the steradian derived from the
geometry of a sphere; radiance invariance from the two 1/d² factors cancelling; the cosine
re-derived as **projected area** and therefore moved onto the light's side of the equation; a BRDF
stated as a ratio in **inverse steradians**, with the cone example (0.3183 against 2.7210, both
reflecting everything) that settles "but it is greater than one"; and **the π derived** — the
shadows of the hemisphere's patches tile the unit disc exactly once, so a constant BRDF returns
k·π and energy conservation forces k = albedo/π.

Then the audit: four lines of algebra give `intensity = E_perp / π`, so the engine's light scalar
has been an irradiance with the Lambert BRDF's own constant divided out of it, unlabelled, since
Lesson 3.6. Renamed `intensity` → `irradiance` deliberately, because the correct new value is π
and there is no diagnostic for "same type, new meaning".

**Two things the probes overturned**, and both are in the lesson because they were measured:
- The ambient term, called "a fudge" since 3.6, is **exactly right** for a uniform environment —
  its own π cancels against the hemisphere it is integrated over.
- Blinn-Phong fails energy conservation, but *not* where expected. The 1/π tames the raw lobe
  (2.6650 at shininess 1 without it). What survives is that diffuse and specular are **added with
  no coupling**: a white surface with a white highlight reflects **1.1386**. That is the door into
  6.4's Fresnel, and the first draft of that paragraph would have been confidently wrong.

**32 checks / 0 failures** in debug and release; `verify_45`…`61` green — after repairing
`verify_48` §F, which filled the GPU light uniform from the colour alone and had been silently
correct for four modules only because the scalar was 1. Same failure class as 6.1's `_SRGB`-target
harness bug; two occurrences make it a rule.

Also: pinned `build_61.py`'s six listings **before** editing anything (first time on time rather
than after a diff caught it); added §7b "Radiometry and BRDFs" to the Math Toolbox, since four
lessons will be written in that vocabulary before the module boundary reissue; and found two dead
prereq links by resolving every href on the page against the filesystem, which `check-page.js`
does not cover.

`next:` is 6.3 — Microfacet Theory, and the door into it is 1.1386.

---

## 2026-09-06 (b) — `next` (Lesson 6.3: Microfacet Theory)

Delivered **Lesson 6.3 — Microfacet Theory** (59 of 95 published). The lesson opens on 6.2's
1.1386 rather than on a distribution formula, because the question that number forces is the whole
subject: *if that light bounced off the surface, how can it also have gone into it?*

`shininess` is retired, and the case against it is that it is not comparable between models (3.7
fitted 4.38×), not measurable on any real material, and not transferable between renderers. In its
place, one sentence taken literally — a surface is a landscape of microscopic **perfect** mirrors
— which turns shading into a counting problem and makes the highlight a **histogram of surface
slopes**.

The payoff is that a histogram is a distribution, so it must satisfy `∫ D(h) cos θₕ dω = 1` —
**the first equation in this shading arc with a right-hand side a model can be held to.** Read
backwards it says the facets' projected areas total the flat area they stand on, so the cosine is
not a convention.

That test then found everything else:

- **Blinn-Phong was a microfacet distribution all along**, missing only `(s+2)/2π`. The engine
  ships `1/π`, wrong by `(s+2)/2` = **17× at the default shininess** — and nothing ever looked
  wrong, because `specular::colour` absorbed it. Deliberately *not* fixed here: the materials were
  authored against the wrong constant, so 6.4 changes both at once.
- **GGX vs Beckmann**: same peak, **456× the tail at 45°**, Beckmann numerically zero by 60°.
- **The folklore mapping `s = 2/α² − 2` matches only the peak** (to one ULP); a lobe fit lands
  0.80× lower. Both right, different questions.
- **Height-correlated vs separable Smith: 1.715×** at grazing on rough surfaces. "Either is fine"
  was measured and found untrue.
- **Single scattering loses 69%** at full roughness (R(v) = 0.3069 with F = 1) — why rough metal
  renders dark, and it is a fraction so a brighter light cannot fix it.

**And the test found a bug that has nothing to do with microfacets.** The first §A run failed at
1.83e−04 on the smoothest surface. Rather than widening the tolerance: refine the grid (no change)
and run the same formula in `double` (clean) — so the error is in `float`, in the formula. The
textbook GGX denominator `c²(α²−1)+1` is a catastrophic cancellation **losing 1.1% of the model's
energy at mirror roughness**; `(1−c)(1+c) + α²c²` is identical algebra and Sterbenz's lemma makes
`1.0f - c` exact for `c ≥ 0.5`. A **450×** improvement, and §A now asserts the comparison inline so
a tidy-up back fails loudly.

**27 checks / 0 failures** in debug and release; `verify_45`…`62` green; golden **byte-identical
for the fourteenth lesson**, because nothing is wired in — which is the design, not luck. 6.4
assembles and is where it breaks.

Also: pinned `build_62.py`'s four listings before touching anything (second lesson running that the
rebuild diff came out to exactly the nav lines meant to move); added **§7c "Microfacets"** to the
Math Toolbox; 56 → **57** public headers, header-only so no CMake change.

Two figure lessons worth keeping: a first draft counted 32 of 74 facets as aligned, which
contradicts the model the figure is drawing and no geometry check can see; and the masking figure's
light arrows pointed the wrong way until they were made to terminate on the facet they strike.

`next:` is 6.4 — Cook–Torrance, derived. The golden breaks there, deliberately.

---

## Session — 2026-09-06 (c) — Lesson 6.4

> Based on the STATE and the project's claude instructions, work on the next.

(Resolved to Lesson 6.4 — Cook–Torrance PBR, Derived, per `STATE.md`'s `next:` block.)

---

## Session — 2026-09-06 (d) — Lesson 6.5

> next

(Resolved to Lesson 6.5 — A Material System, per `STATE.md`'s `next:` block.)

---

## Session — 2026-09-07 — Lesson 6.6

> Based on the STATE and the project's claude instructions, work on the next.

(Resolved to Lesson 6.6 — glTF 2.0 Loading, per `STATE.md`'s `next:` block.)

---

## Session — 2026-09-08 — Lesson 6.7

> next

(Resolved to Lesson 6.7 — Normal Mapping and the TBN Derivation, per `STATE.md`'s `next:` block.)

## Session — 2026-09-08 (second) — Lesson 6.8

> Based on the STATE and the project's claude instructions, work on the next.

(Resolved to Lesson 6.8 — Shadow Mapping: Bias, Acne, and PCF, per `STATE.md`'s `next:` block.)

## Session — 2026-09-08 (third) — Roadmap reshape, not a lesson

> I got these two feedbacks from other LLMs about our syllabus. Go through it and tell me what you feel about it. Keep your feedback in a numerical list so that I can reference points easily. Do not change anything in the repo yet.
>
> (attached: `~/Downloads/feedback1.md`, `~/Downloads/feedback2.md` — two external reviews of the published `docs/index.html`)

Answered as 22 numbered points, after verifying every falsifiable claim in both
reviews against the repo. All of their arithmetic checked out; three findings
were stronger than the reviewers could see from outside the code.

> * make a plan on implementing the feedback from points 4 to 10 and update the roadmap accordingly in the claude file, state file, docs etc, that is wherever required.
> * instead of naming the limits for the physics, expand it to whatever's required.

Ratified in planning: full physics tier (contact dynamics + GJK/EPA + joints);
physics extracted as **Module 8** with Professional Polish & Capstone pushed to
**Module 9**; CLAUDE.md §5's size band raised to 100–115 lessons / 450–550 h;
and a new `docs/_template/check-curriculum.py` to stop the index drifting again.

## Session — 2026-09-10 — Lesson 6.9

> next

(Resolved to Lesson 6.9 — Cascaded Shadow Maps, per `STATE.md`'s `next:` block.)

## Session — 2026-09-10 (second) — Lesson 6.10

> next

(Resolved to Lesson 6.10 — Mipmaps, LOD, and Anisotropic Filtering, per `STATE.md`'s `next:` block.)

## Session — 2026-09-10 (third) — Lesson 6.11

> next

(Resolved to Lesson 6.11 — Transparency: Alpha Modes, Blending, and Draw Order, per `STATE.md`'s
`next:` block.)

## Session — 2026-09-11 — Lesson 6.12

> next

(Resolved to Lesson 6.12 — HDR and Tonemapping, per `STATE.md`'s `next:` block.)

## Session — 2026-09-11 — Lesson 6.13

> next

(Resolved to Lesson 6.13 — Bloom and the Post-Processing Stack, per `STATE.md`'s `next:` block.)

## Session — 2026-09-11 — Lesson 6.14

> next

(Resolved to Lesson 6.14 — Antialiasing: Geometric and Shading, per `STATE.md`'s `next:` block.)

## Session — 2026-09-12 — Builder reproducibility

> In /Users/ishan/lab/3d-engine-course, most lesson page generators (scratch/build_NN.py) can no
> longer reproduce the published page they created. A full audit on 2026-09-12 found:
>
> - 10 reproduce byte-identically
> - 11 CRASH with FileNotFoundError, writing nothing: build_37 build_38 build_39 build_42 build_43
>   build_44 build_45 build_46 build_47 build_48 build_49. Cause: their LISTING_META reads files from
>   `src/`, the directory Module 5's refactor deleted. (build_310 and build_41 had the same fault and
>   were fixed on 2026-09-11.)
> - 16 run but produce a DIFFERENT page: build_51 build_52 build_53 build_54 build_55 build_56
>   build_57 build_58 build_59 build_510 build_511 build_61 build_62 build_64 build_66 build_67
>
> There are two distinct causes and they need different fixes:
>
> CAUSE A — unpinned listings. Several builders read repository files LIVE (no LISTING_SOURCE entry),
> so every later lesson's edits leak into an earlier lesson's page. Files listed live by multiple
> builders include CMakeLists.txt, engine/CMakeLists.txt,
> engine/include/engine/gfx/soft_renderer.hpp, shaders/scene.frag.hlsl, shaders/scene.vert.hlsl. Fix
> by pinning each to a frozen copy taken from the commit that shipped that lesson
> (`git log --diff-filter=A -1 -- docs/lessons/<page>.html` gives it), the way build_66 onward already
> do. NOTE: the older builders (build_51, 52, 54, 48, 39, …) have no LISTING_SOURCE mechanism at all —
> the dict and the `LISTING_SOURCE.get(path, path)` lookup in `listing()` both have to be added.
>
> CAUSE B — stale body fragments. The 2026-09-08 "Module 8 -> Module 9" renumber was applied to the
> shipped HTML and never to the scratch/lNN_body_*.html fragments, so a rebuild REVERTS it. Confirmed
> in 5.1, 5.2, 5.4 and 5.11; likely in others. build_51.py's `next` nav link is stale the same way.
> This is the FOURTH time this drift class has been found (6.9's retrofit links, then 3.10 and 4.1 on
> 2026-09-11, now these). Fix by porting the shipped page's corrections back into the fragments.
>
> METHOD — this matters, and one wrong version of it caused this to be missed before:
> 1. Check exit status AND the diff. A crashing builder writes nothing, so "the file did not change"
>    wrongly reads as "the builder reproduces it". That exact mistake is why this was previously
>    scoped as two builders.
> 2. Work one builder at a time. For each: copy the shipped page aside, run the builder, compare. Fix
>    causes A and B until the rebuild is byte-identical to the SHIPPED page. Never accept a diff you
>    have not explained.
> 3. `git checkout -- docs/lessons/` restores any page a failed attempt overwrote; keep the working
>    tree clean between builders.
> 4. When all are green, re-run the whole-site check: serve docs/ over HTTP and run
>    docs/_template/check-page.js via Playwright/Chromium at widths 1280 and 390 (see
>    docs/_template/README.md §13), plus python3 docs/_template/check-curriculum.py.
>
> Finally, add a reproducibility check to the authoring tooling so this cannot silently recur — a
> script that, for every build_NN.py, runs it in a temp copy of the tree and asserts the output
> matches the shipped page, reporting crashes and diffs separately. Wire it into the pre-flight
> checklist in docs/_template/README.md and note it in CLAUDE.md §11's list.
>
> Then generate a git commit message (do not commit; never add Claude as author or co-author, per
> CLAUDE.md).

(Not a lesson. `STATE.md`'s `next:` is unchanged at 6.15.)

---

## 2026-09-12 — Lesson 6.15

> next

Produced Lesson 6.15 — Skybox and Image-Based Lighting. `STATE.md`'s `next:` advances to
6.16 — Frustum Culling and Instanced Submission.

---

## 2026-09-12 (session 2)

```
next
```

Produced Lesson 6.16 — Frustum Culling and Instanced Submission. `STATE.md`'s `next:` advances to
6.17 — A Frame Graph.

---

## 2026-09-12 (session 3)

```
next
```

Produced Lesson 6.17 — A Lightweight Frame Graph. `STATE.md`'s `next:` advances to
6.18 — Text and 2D Overlay Rendering.

---

## Session — 2026-09-12 (fourth session)

```
next
```

Produced Lesson 6.18 — Text and 2D Overlay Rendering, which closes Module 6.

---

## 2026-09-13 — `work on the pending module 5 capstone.`

Answered two scoping questions before starting, both with material consequences:

1. **The era gap.** Lesson 5.12 closes Module 5 but was being authored after 6.18, and 6.5 had
   removed the very fields a Module-5 program would use. Chosen: publish the 5.11-era program,
   proved by building it in a checkout of `9be6c96`, with the repository's copy ported forward and
   the delta recorded. (The alternative — write against today's API and note the continuity error —
   was declined.)
2. **Scope of the fixes.** Chosen: audit *and* close the gaps the game proves, leaving everything
   else named, measured and pointed at the module that owns it.

## 2026-09-13 — `next`

Resumed from `STATE.md`'s `next:` with no scoping questions — Lesson 7.1, **Euler Angles and Their
Pathologies**, the first lesson of Module 7. The planning notes in STATE named four things the
lesson owed (gimbal lock as a measurement rather than a metaphor; the twenty-four conventions; the
interpolation indictment; a golden that is structurally null and must be confirmed as such), and
all four were delivered.

Three decisions taken without asking, each because the alternative would have been worse rather
than merely different:

1. **`angle_between_rotations` ships the `atan2` form, not the textbook `acos` one**, with the
   textbook one kept beside it and called by nothing. Measuring the two was not in the plan; it
   became necessary once the path-length instrument needed accuracy at 0.004° steps, where the
   textbook form returns exactly zero.
2. **The header's first threshold justification was wrong and was rewritten rather than quietly
   kept.** Float error is relative, so on a freshly-built matrix there is no amplification at all;
   the argument only holds for a matrix carrying absolute error. Both are now measured, in two
   columns.
3. **Nothing in the engine stores a Euler angle.** `transform::rotation` stays a `mat3`. That was
   the outcome the measurements argued for, and the lesson says so as its conclusion rather than
   leaving it as an omission.

---

## 2026-09-14 — `next`

Produce Lesson 7.2 in full, per CLAUDE.md §6's twelve sections: the page, the engine code, the
figures, the harness, and the STATE merge. Resumed from `STATE.md`, whose `next:` read
**7.2 — Axis-Angle**.

### What the lesson turned out to be

Euler's rotation theorem proved from `det(R − I) = 0`, with the one line that mentions the
dimension (`(−1)³`) identified as the whole content — and the theorem then shown *false* in 4-D
with a measured counterexample, `det(R − I) = 0.25840`. Rodrigues derived from a picture and
verified against a separately transcribed closed form. The inverse, with both degenerate ends, a
threshold derived from `tan(θ/2) = √3` and then measured. And `rotation_slerp`, which answers 7.1's
worst finding on 7.1's own pairs with 7.1's own instrument: **0.00% excess turning** against
+14.10% and +209.5%.

**42 checks, eleven controls, nine figures, 45/45 builders reproducing, golden byte-identical
(`E917C06C`) for the sixth lesson running.**

### Three things the measurements changed about the code

1. **A hand-hoisted `sin`/`cos` was written, measured, and reverted.** It came out 11% faster in
   one harness and 3% slower in another, which is to say identical — CSE hoists pure functions
   whether or not you ask. An optimisation whose sign flips between measurements is not one, and
   paying for it in readability is a straight loss.
2. **The "3× slower" claim in the header was a guess and was wrong.** Measured 1.3–1.6×, because
   one `sin` plus one `cos` is half to two thirds of the cheaper spelling's entire runtime and both
   spellings pay it exactly once. Counting multiplies predicts nothing when a transcendental is in
   the loop.
3. **`k_axis_angle_identity_angle`'s justification was an estimate and the measurement moved it.**
   Predicted one degree of axis error at θ ≈ 2.9e-6; measured 5.2e-6, scaling as `1/θ` exactly.

### One finding that is the opposite of the previous lesson's

7.1 found the same cancellation bug three times. 7.2 found a fourth instance of the *identical*
pattern that is **benign**: `(1 − cos θ)/θ²` is destroyed in `float` — relative error 1.000 — and
the matrix it builds is wrong by one ULP, because the term it scales shrinks as `θ²` exactly as
fast as the error grows. The pattern cannot distinguish the two cases; only measuring what reaches
the output can.

### Flagged, not decided

The index still lists **7.5 as "Slerp"**. 7.2 has now built and measured `rotation_slerp` on
`mat3`. 7.5 is not redundant — quaternion slerp, the double cover and the shortest-arc sign choice,
nlerp vs slerp — but its one-line description is stale and its scope needs a decision that was not
taken unilaterally.

---

## 2026-09-15 — `next` (Lesson 7.3 — Complex Numbers Rotate the Plane)

> next

Produced Lesson 7.3 in full: `engine/include/engine/math/complex.hpp` (new), the `plane` demo
(new), `scratch/verify_73.cpp` (43 checks, 12 controls), eleven figures, and the published page at
`docs/lessons/07-03-complex-numbers.html`. Repointed 7.2's two forward links in the sources and
rebuilt it. Conventions gained §8d (and the §8c TOC entry 7.2 had omitted); Math Toolbox gained six
cards; ARCHITECTURE.md, STATE.md, LEARNINGS.md and `memory/2026-09-15.md` updated.

---

## 2026-09-15 (session 2)

> next

Produced Lesson 7.4 in full: `engine/include/engine/math/quat.hpp` (new, 719 lines), two new
`gimbal` modes (<kbd>C</kbd> commutation, <kbd>D</kbd> the double cover), `scratch/verify_74.cpp`
(42 checks, 10 controls), `scratch/golden_74.cpp`, ten figures, and the published page at
`docs/lessons/07-04-quaternions.html`. Repointed 7.3's two forward links in the sources and rebuilt
it. Conventions gained §8e; Math Toolbox gained seven cards; `docs/shared/course.css` gained
`.fill-shot`; `check-curriculum.py` gained check 8, which verifies STATE.md's lesson manifest and
found five missing entries on its first run. The storage swap of `transform::rotation` was
**deferred to 7.5 with a measured reason**, recorded in `transform.hpp`, STATE and the page.
ARCHITECTURE.md, README.md, STATE.md, LEARNINGS.md and `memory/2026-09-15.md` updated.

---

## 2026-09-15 (session 3)

```
next
```

## 2026-09-15 (session 4)

```
next
```

## 2026-09-15 (session 5)

```
next
```

---

## Session — 2026-09-16

```
next
```

(Lesson 7.8 — SDL3 Audio: Streams, Mixing, and 3D Sound. Closes Module 7.)

## Session — 2026-09-16 (session 2)

```
next
```

(Lesson 8.1 — Integrators: Why One Explodes. Opens Module 8.)

---

## 2026-09-16 (session 3)

```
next
```

---

## Session — 2026-09-16 (4), Lesson 8.3

```
next
```

(Continuation of the standing protocol: `next` produces exactly one complete lesson. Resumed from
CLAUDE.md + STATE.md, which named 8.3 — Angular Dynamics: Torque and the Inertia Tensor.)

---

## Session — 2026-09-17, Lesson 8.5

```
next
```

(Continuation of the standing protocol: `next` produces exactly one complete lesson. Resumed from
CLAUDE.md + STATE.md, which named 8.5 — GJK: Convex Distance from a Support Function.)

---

## Session — 2026-09-17 (2), Lesson 8.6

```
next
```

(Continuation of the standing protocol: `next` produces exactly one complete lesson. Resumed from
CLAUDE.md + STATE.md, which named 8.6 — EPA: Penetration Depth.)

---

## Session — 2026-09-18, Lesson 8.7

```
next
```

(Continuation of the standing protocol: `next` produces exactly one complete lesson. Resumed from
CLAUDE.md + STATE.md, which named 8.7 — Contact Manifolds and Persistence.)

```
next
```

(Continuation of the standing protocol: `next` produces exactly one complete lesson. Resumed from
CLAUDE.md + STATE.md, which named 8.8 — Broadphase: A Uniform Grid.)

---

## 2026-09-19 — `next` (Lesson 8.9)

> next

Produced Lesson 8.9 — Impulse Response: Restitution and Friction (Module 8, 9 of 13).

---

## 2026-09-19 — `next` (Lesson 8.10)

> next

Produced Lesson 8.10 — Sequential Impulses: Warm Starting, Islands, and Sleeping (Module 8, 10 of 13).

---

## 2026-09-22 — `next` (Lesson 8.11)

> next

(The session hit a usage limit part-way through and resumed on "I hit my usage limit while you
were working, but it has reset now. Please continue from where you left off.")

Produced Lesson 8.11 — Constraints and Joints: Hinge and Ball-Socket (Module 8, 11 of 13).

---

## 2026-09-23 — `next` (Lesson 8.12)

> next

> Try again

(The session was interrupted after the harness was complete and resumed on "Try again".)

Produced Lesson 8.12 — Ragdolls: Joints on a Skeleton (Module 8, 12 of 13).

---

## 2026-09-24 — `next` (Lesson 8.13)

> next

> Try again

> Try again

(The session was interrupted twice — once while the harness was being written, once while the
repository documents were being updated — and resumed each time on "Try again".)

Produced Lesson 8.13 — A Character Controller (Module 8, 13 of 13). **Module 8 complete.**

---

## 2026-09-26 — Course review after Module 8

> Give a feedback on the course we have worked on till now and mention any improvements or gaps. Do not make any changes yet.

> You can update the prompt and memory files.

(A read-only audit of the 96 published lessons, the engine and the authoring tooling; no course
content changed. The findings, and the order proposed for acting on them, are in
`memory/2026-09-26.md`.)

---

## 2026-09-26 — Planning the review's fixes, then implementing them

> Let's make a plan to work on your suggestions. Ask me for any clarifications if required.

(Answers given in planning: new engine capabilities go in as **b-lessons in their home modules**;
fill **all four gaps** — local lights and shadows, physics scene queries, glTF skins and clips,
compute shaders; **split** STATE.md/LEARNINGS.md into compact heads plus verbatim archives;
**re-estimate published hours**. The plan is `~/.claude/plans/let-s-make-a-plan-cozy-feigenbaum.md`.)

> implement the plan.

> continue

(After the usage limit, continuing the same plan: the CI warning fixes, Phase 2 — figure
legibility, cross-reference links, the index cards — and Phase 3, which split STATE.md,
LEARNINGS.md and README.md into short heads with verbatim archives in `state/`, `learnings/` and
`CHANGELOG.md`. Logged in `memory/2026-09-27.md`.)

> continue

(A second "continue" in the same session: Phase 1.5 — solution sketches for the 113 exercises in
the 20 lessons that had none — finished, verified and parked, then Phase 4.)

---

## 2026-09-28 — `next` (Lesson 6.17b)

> next

> Try again

> continue

> I hit my usage limit while you were working, but it has reset now. Please continue from where you left off.

(The first of the four inserted lessons, written after 8.13 by the authoring guide's §17
protocol. "Try again" and "continue" followed tool-classifier outages mid-lesson; the usage-limit
message came twice, and each time the work resumed where it stopped. Logged in
`memory/2026-09-28.md`.)

Produced Lesson 6.17b — Local Lights: Point and Spot, and Their Shadows (Module 6, inserted
between 6.17 and 6.18).

---

## 2026-09-28 — The four defects 6.17b found, fixed

> Explain simply what do you mean by this? *(a screenshot of the "Found but not fixed" list)*

> * ok, fix them as separate commits.
> * do the commits on my behalf.

(Four commits, one per defect, each starting from a test that shows it: 6.8's harness repaired
to build at HEAD (with 6.9's and 6.16's, same cause); 6.5's size checks; 6.8's fallback shadow
texture given the type its slot declares; the sun's GPU shadow bias sized for the sampler it
uses. Committed as the user, with no co-author line. Logged in `memory/2026-09-28.md`.)

---

## 2026-09-28/29 — The three defects found while fixing the four, fixed

> ok, fix these 3 issues and help them commit for me(individual commits for all three).

> Try again

(Three commits, one per defect, each from a failing test: a single sun map drawn without cascades
showed no shadow (verify_617b §L); the frame graph pooled a one-layer depth texture as plain 2D and
judged reuse by the request instead of the slot (verify_617); a spot wider than 80° had no shadow
beyond the cap and now shadows through a cube (verify_617b §M). "Try again" followed a turn that
stopped before the last commit. Logged in `memory/2026-09-28.md`.)

---

## 2026-09-29 — `next` (Lesson 6.18b)

> next

> Try again

> continue

(The second of the four inserted lessons, written after 8.13 by the authoring guide's §17
protocol. "Try again" followed a harness run whose per-step cycling probe failed two checks —
the probe reused one pool across modes, and a fresh pool per mode fixed it. "continue" resumed the
bookkeeping after a usage limit. Logged in `memory/2026-09-29.md`.)

Produced Lesson 6.18b — Compute Shaders: GPU Particles (Module 6, inserted between 6.18 and 7.1;
Module 6 complete again).

---

## 2026-09-30 — `next` (Lesson 7.7b)

> next

> Try again

> I hit my usage limit while you were working, but it has reset now. Please continue from where
> you left off.

(The third of the four inserted lessons, written after 8.13 by the authoring guide's §17
protocol. "Try again" followed a turn that stopped mid-harness, after the 36 checks first passed;
the second message resumed the bookkeeping after a usage limit. Logged in `memory/2026-09-30.md`.)

Produced Lesson 7.7b — Animated Characters from glTF: Skins and Clips (Module 7, inserted between
7.7 and 7.8; Module 7 complete again).

---

## 2026-12-28 — a second improvement review

> Do an in-depth analysis for any improvements.

(Read-only: findings in `memory/2026-12-28.md`, nothing in the course changed. Run on Linux, so it
could execute SPIR-V, compile DXIL and use the sanitizers, none of which had been done before.)

> work on everything one after the other.

(The seven reported defects and four more found while fixing them, each in its own commit; two CI
jobs that run the programs; headless runs at simulated time; search on every page; 6.19 and 9.5
planned for the gaps no lesson covered. Logged in `memory/2026-12-28.md`.)

> Open the pull request

(Pull request 2, the review's eighteen commits, opened and later merged by the author.)

> What do you mean by the next lesson is still 8.14?

(Answered in chat: 99 of 115 written; what is left, in order.)

> merged. Work on everything one after the other.

(The sixteen lessons that are left, in order: 8.14, 6.19, then 9.1 to 9.14, each finished and pushed before the
next. Logged in `memory/2026-12-28.md`.)

Produced Lesson 8.14 — Scene Queries and a Static Mesh Collider (Module 8, complete again).

Produced Lesson 6.19 — The Rest of a Material (Module 6, complete again; Modules 0 to 8 are done).

Produced Lesson 9.1 — Hardening the Build.

Produced Lesson 9.2 — A Testing Strategy for Engine Code.

Produced Lesson 9.3 — Multithreading: Data Hazards and Safety Rules.

Produced Lesson 9.4 — A Job System.

Produced Lesson 9.5 — The Renderer, Assembled.

Produced Lesson 9.6 — CPU and GPU Profiling: Case Studies.

Produced Lesson 9.7 — Custom Allocators: Arena and Pool.

Produced Lesson 9.8 — Serialization and a Scene Format.

Produced Lesson 9.9 — Hot Reloading.

Produced Lesson 9.10 — The Editor: Hierarchy and Inspector.

Produced Lesson 9.11 — Transform Gizmos.

Produced Lesson 9.12 — Packaging and Distribution.

Produced Lesson 9.13 — Documentation.

Produced Lesson 9.14 — Capstone: Lamplighter.

> Are these instructions in the README? Also, do I still need to back up the test harnesses on my machine?

Partly, and yes for the ones of Lessons 3.1 to 5.3.

> Update README & note

README has a section on playing Lamplighter; the note about the harnesses is corrected.

> Also this is a command you had shown me earlier - git add -f scratch/verify_*.cpp scratch/build_verify_*.sh scratch/shot_52.ppm

(Both commands stage more than is missing; an exact one is in `memory/2026-12-28.md`.)

> Open the pull request

(Pull request 3, the sixteen lessons that were left.)

> I added the harness files and pushed. You can check if you want.

(Checked; the notes say so now.)
