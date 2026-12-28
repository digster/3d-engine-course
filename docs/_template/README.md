# Authoring & Visual Style Guide

How to write a lesson for this course. `lesson-template.html` in this directory is the
canonical skeleton — copy it, fill it in, never restructure it.

Binding spec: [CLAUDE.md](../../CLAUDE.md). Where this guide and the master prompt disagree,
the master prompt wins.

---

## 1. The hard constraints

1. **No build step, no server.** A lesson must render by double-clicking it on a machine with no
   network. What it may *not* do is depend on tooling; linking a sibling file is fine, because a
   relative `<link>` resolves straight off the filesystem.
2. **One lesson = one `.html` file inside the `docs/` tree.** Styling and page behaviour come
   from `docs/shared/course.css` and `docs/shared/course.js` — **linked, one copy each, no page
   carries its own**. Edit the shared file and every page changes. The tree is the unit of
   portability: a lesson copied out on its own renders unstyled.
3. **The only permitted remote is the KaTeX CDN**, and the page must survive its absence
   (see §5).
4. **All 12 sections of the master prompt's §6, in order.** Not a menu. (It was 13 until the
   STATE block moved out to `STATE.md` alone; a page now ends at Further Reading.)
5. **Zero placeholders in code listings.** No `// ...`, no "rest of the file as before". A file
   that changed appears whole.

## 2. File naming

```
docs/lessons/NN-MM-slug.html     e.g. 02-07-perspective-projection.html
```

Zero-padded so they sort lexically. Inserted lessons take a `b` suffix — `02-04b-slug.html` —
and **approved lessons are never renumbered**.

## 3. Filling in the template

Search the template for these placeholders and replace every one:

| Placeholder | Becomes |
|---|---|
| `N.M`, `Lesson Title` | The lesson id and title |
| `Module N — Module Name` | The eyebrow |
| `PREV.html`, `NEXT.html` | Real filenames — **in both the top and bottom nav** |
| `N.M-1`, `N.M+1` | Real neighbouring lesson ids and titles |

Then delete any example content that survives (the dot-product worked example, the
`src/gfx/example.*` listings, the specimen pitfalls). They are demonstrations of the house
style, not content.

**Keep the four `SHARED-CSS` / `SHARED-SCRIPT` marker comments.** They are how `apply-shared.py`
finds and verifies the links to the shared stylesheet and script (§14). Delete them and the tool
stops checking your page — it reports `skip`, which is easy to read past — so a broken link will
sail through unnoticed.

The template lives in `docs/_template/`, one level below `docs/`, which is the same depth as
`docs/lessons/`. That is deliberate: its `../shared/…` links are already correct when you copy it
into `docs/lessons/`. **If you put a lesson anywhere else, run `apply-shared.py` afterwards** —
the correct prefix depends on depth, and getting it wrong fails silently (§14).

### The `<title>`

`N.M — Lesson Title · Build a Professional 3D Game Engine`. Keep the suffix; browser tabs are
narrow and the lesson id is what identifies it.

## 4. Section-by-section notes

**The Problem.** Never open with the solution. Open with the gap — something the student cannot
currently do — and where a concept exists to prevent an artifact, **show the artifact first**
(pedagogy §5). Z-fighting, swimming textures, gimbal lock: name the symptom precisely, then the
cause, then the fix.

**Building Intuition.** Pictures before symbols. No formalism at all in this section. If you
cannot draw it, you do not yet understand it well enough to write the section.

**The Theory.** Derive; never decree. Every formula is preceded by its intuition and followed by
a `.worked` numeric example. If a derivation is genuinely out of scope, say so explicitly, give
the intuition anyway, and name a reference that finishes the job.

**Implementation.** Short snippets interleaved with prose. This section is for *understanding*;
the Complete Code Listings section is for *copying*. Justify each design decision as it is made,
not in a retrospective summary.

**Exercises.** Two to five, ordered warm-up → open. Hints in one `<details>`, solutions in
another. Full solutions when short; a solution *sketch* — the shape of a good answer and the
tradeoff to weigh — when the exercise is open-ended.

## 5. Math

Wrap display math in `.eq`, and **always** provide the `.eq-plain` twin plus a prose statement:

```html
<div class="eq">
  <span class="katex-src">\[ \mathbf{a} \cdot \mathbf{b} = \|\mathbf{a}\|\,\|\mathbf{b}\|\cos\theta \]</span>
  <span class="eq-plain">dot(a, b) = length(a) * length(b) * cos(theta)</span>
</div>
```

**An equation must never be the only carrier of a fact.** If KaTeX's CDN is unreachable the raw
TeX stays on screen, and the `.eq-plain` twin plus the surrounding prose must carry the meaning
alone. Test this by loading the page offline.

KaTeX's auto-render ignores `pre` and `code` by default, so listings containing `\[` or `$` are
safe from being eaten.

**Verify every worked example's arithmetic before publishing.** §10 makes wrong arithmetic a
correctness bug, not a typo.

## 6. Code listings

```html
<figure class="listing">
  <figcaption>
    <span class="path">src/gfx/raster.cpp</span>
    <span class="tag modified">modified</span>       <!-- or: tag new -->
    <span class="lang" data-lang="cpp">C++</span>
  </figcaption>
  <pre><code class="lang-cpp">// ... source ...</code></pre>
</figure>
```

- Language classes the highlighter knows: `lang-cpp`, `lang-hlsl`, `lang-c`, `lang-bash`,
  `lang-sh`, `lang-cmake`. Anything else renders unhighlighted, which is fine.
- **Escape `<`, `>`, `&` as `&lt;`, `&gt;`, `&amp;` in the source.** The highlighter reads
  `textContent`, so entities round-trip back to real characters when copied. `#include <vector>`
  is written `#include &lt;vector&gt;` and copies out correctly.
- Add `class="shell"` to the figure for terminal transcripts.
- **Code never wraps.** It scrolls horizontally. Wrapped code lies about its structure.
- Every listing must compile at its point in the course.

The highlighter is ~60 lines of hand-written vanilla JS rather than highlight.js from a CDN,
because colour is not worth a dependency that can be absent. It reads `textContent` and rebuilds
escaped HTML, so the worst it can do is mis-colour a token — it can never corrupt a listing or
execute page content.

It lives in `docs/shared/course.js`, so **add a keyword by editing that file**. There is one copy
and every page links it; the change is live everywhere the moment you save.

### Folding

Listings longer than **14 lines fold automatically**, showing a 12-line peek above a
"Show all N lines" bar plus a chevron in the caption. **Author nothing — the markup above is
unchanged.** The clamp is a single `max-height` on `.listing pre`, and because `max-height` is a
no-op on anything already shorter than it, roughly 560 of the course's 798 listings are untouched
and only the ~230 whole-file ones fold. That is also why the threshold is safe to automate: listing
lengths are sharply bimodal (median 9 lines, p75 74), so almost nothing sits near the boundary.

- **Opt a listing out** with `class="listing nofold"` when the prose walks it line by line.
- **Retune the peek** with `--listing-peek-lines` in `course.css`. If you also change the listing
  font-size or line-height, update `--listing-line` beside it — a custom property cannot read
  another rule's computed type, so the two are coupled by hand and commented as such.
- The clamp is **CSS, not JS, and that is load-bearing**: `course.js` is a classic script at end of
  body, so it runs after the browser has painted. Clamping there would shrink the document under a
  reader who had already been scrolled to an anchor. The script only *adds controls*, and the
  bottom bar is `position: absolute` while collapsed so even that costs zero layout shift.
- **Nothing is ever unreachable.** With JS disabled no controls appear, but the clamped listing is
  an internal scrollbox. In print the clamp is released and the controls are hidden.
- Find-in-page can match text inside a clipped listing but cannot scroll to it, so the masthead
  carries an **Expand all** button (injected by the script, not authored) that opens every listing
  and remembers the choice in `localStorage` under `engine-course-listings`. A page can also be
  linked pre-opened with `#expand-all`.

Two things to know if you touch its word lists:

- `CPP_KEYWORDS` is consulted **before** `CPP_TYPES`, so a word in both renders as a keyword.
  Fundamental types (`bool`, `char`, `int`, `Uint32`, …) belong in `CPP_TYPES` **only**.
- The shell rule treats `::` as a Windows-batch comment **only at the start of a line**, because
  `::` is also a CMake target separator — an unanchored rule turns
  `cmake --build . --target SDL3::SDL3 --config Release` into a comment from `::` onward.

### Code outside a listing

Not every bit of code needs the full `<figure class="listing">` chrome. A compiler error inside a
pitfall callout, or a harness transcript inside a `.worked` box, is a bare `<pre><code>`. **Every
`<pre>` scrolls horizontally**, listing or not — bare ones had no overflow rule at all until
2026-08-26 and six of them across three lessons were spilling out of their column and dragging the
whole page sideways at 390px.

### Numeric walkthroughs in prose

Use `<p class="mono">` for a hand-aligned block of numbers in the reading flow — the pushed-through
matrix, the two distances, the crossing parameter. Break lines with `<br>` and pad columns with
`&nbsp;`. It is monospace, it never re-wraps, and it scrolls on a narrow screen, so the columns
line up on every viewport.

That rule was **missing for thirteen lessons**: the markup was authored from Lesson 3.3 onward but
`p.mono` was never given a declaration, so all 16 blocks rendered in the body serif at 18px, with
no alignment at all and wide enough to push the page sideways. Beware the neighbour —
`figure.dia svg .mono` is a *different* class in a different context and only sets the family; it
does not style prose.

## 7. Diagrams

Inline SVG, authored by hand. Nothing else.

```html
<figure class="dia bleed">
  <svg viewBox="0 0 640 300" role="img" aria-labelledby="figN-t figN-d">
    <title id="figN-t">Short title</title>
    <desc id="figN-d">What a reader who cannot see it needs to know.</desc>
    ...
  </svg>
  <figcaption><span class="fignum">Figure N.</span> Caption.</figcaption>
</figure>
```

### Rules

- **Every diagram has a caption and is referenced from the body text** ("as Figure 3 shows").
  A diagram the prose never points at is decoration — cut it or reference it.
- **Never hard-code colours.** Use the classes below so diagrams survive dark mode.
- `viewBox` + no `width`/`height` — the CSS makes it fluid.
- Always include `<title>` and `<desc>`.
- Place each diagram at its exact point of use. Never dump them at the end of a section.
- **Author labels for the viewBox you draw in: `.xs` (9.5) is the floor.** A figure is drawn
  at its native width on a desktop — `course.js` publishes it as `--vbw`, and `.bleed` lets it
  break out of the reading column up to `--measure-wide` (58rem, 928 px) — so keep viewBoxes
  at 928 units or less and every label renders at its authored size. On a phone the figure
  fits the screen and gains an **Enlarge** button that opens it at native size. `check-page.js`
  check 7 fails a figure whose labels render under 8.5 px on a wide screen, and proves the
  Enlarge layer draws them at 9 px or more on a narrow one. (Until 2026-09-27 `.bleed` was a
  `max-width` inside a narrower parent and widened nothing; 8.5's labels were 3.8 px on a phone.)

### Cross-references are links

Write another lesson's section as **`N.M §X`** (or `N.M's §X`) and `course.js` makes it a link
to that section; nothing to author. Two rules make it work:

- **The number is the heading's printed number** (`6.2 The interface`, or the `.num` span),
  and where a heading prints none — Module 2's `<h3>`s — it is the `<h2>`'s number plus the
  `<h3>`'s ordinal (`§3.5` is the fifth sub-section of section 3). Renumbering a section
  breaks every reference to it, so `check-curriculum.py` check 13 resolves all of them.
- **`N.M §X` always means lesson N.M.** A Conventions or Toolbox section is `Conventions
  §9b` — 7.2 once wrote "Lesson 7.1 §9b of the Conventions page", which would have linked
  to lesson 7.1.

The lesson map the links use lives in `shared/course.js` between `LESSON-MAP` markers;
`python3 docs/_template/check-curriculum.py --write-lesson-map` regenerates it when a lesson
lands, and check 12 fails until you do.

### Class vocabulary

| Class | Use |
|---|---|
| `ax-x` / `ax-y` / `ax-z` | Axis **strokes** — red / green / blue |
| `lbl-x` / `lbl-y` / `lbl-z` | Axis **label fills** |
| `ink` / `ink-soft` | Neutral strokes, primary / secondary |
| `grid` | Graph paper |
| `fill-soft` | Neutral shape fill |
| `hi` | Accent stroke for the thing under discussion |
| `mono` | Monospace text (numbers, code) |
| `sm` / `xs` | 11px / 9.5px text |
| `muted` | Secondary text fill |

Arrowheads need a `<marker>` per colour — markers do not inherit the referencing element's
stroke. Give the marker's `<path>` an explicit `fill="var(--axis-x)"`; CSS variables work inside
markers, so dark mode still tracks.

### Required genres

Where relevant: coordinate-space chains **annotated with actual numbers**; before/after
transformation pictures; view frustums; memory layouts (vertex interleaving, ECS storage,
allocator arenas); pipeline and architecture flowcharts; light/BRDF geometry.

**Minimums:** any spatial or mathematical concept gets at least one diagram. Core geometry and
lighting lessons typically want three to six.

## 8. Colour conventions — never violate

| Meaning | Token |
|---|---|
| x axis | `--axis-x` **red** |
| y axis | `--axis-y` **green** |
| z axis | `--axis-z` **blue** |

Course-wide, every diagram, no exceptions. Declared once on
[`conventions.html`](../conventions.html). A reader must be able to identify an axis by colour
alone, in any lesson, without a legend.

## 9. Callouts

| Class | For |
|---|---|
| `note` | An aside worth knowing |
| `warn` | The failure mode; a trap |
| `verify` | **`⚠ VERIFY:`** — an unconfirmed API detail (see §11) |
| `pitfall` | A mistake students reliably make |
| `ok` | A checkpoint; a confirmed-good result |
| `cpp` | A **C++ feature taught in place**, the first time it appears |

Use `cpp` for RAII, ownership, move semantics, references vs pointers, templates,
`const`-correctness, headers and translation units — each with a short dedicated explainer at
the point of use, never a forward reference to a chapter the student has not read.

## 10. Voice

Warm, precise, rigorous. Never condescending.

- **"It just works this way" is banned.** So is hand-waving.
- Anticipate confusion and meet it head-on: *"you might be wondering why we need this fourth
  coordinate — hold that thought, because in two paragraphs it will feel inevitable."*
- Bugs and artifacts are teachers, not embarrassments.
- **When you simplify, say so:** *"this is the ninety-percent picture; the missing ten percent
  is X, and we cover it in lesson Y."*
- **Length serves depth.** 3,000–7,000 words excluding code is typical; foundational lessons
  (projection, PBR, quaternions, ECS design) may run well past that. Never pad, and never
  truncate to save space. Depth is the product.
- The student should never type a line they could not explain.

## 11. Accuracy

**SDL3 correctness is paramount.** SDL3 signatures only — never SDL2 idioms. Never invent a
function signature, struct field, enum name, or toolchain flag.

Where you are not certain, flag it rather than guessing:

```html
<div class="callout verify">
  <span class="label">⚠ Verify</span>
  <p>⚠ VERIFY: field order of <code>SDL_GPUTextureCreateInfo</code> against
     <code>SDL3/SDL_gpu.h</code>. The conceptually correct usage is …</p>
</div>
```

**An honest flag beats a confident fabrication** — the student is about to type this in.

The fastest way to settle a question is the header itself, which leads the wiki:

```sh
curl -sL https://raw.githubusercontent.com/libsdl-org/SDL/main/include/SDL3/SDL_gpu.h \
  | grep -n -A 12 "typedef enum SDL_GPUFrontFace"
```

Record anything surprising in [LEARNINGS.md](../../LEARNINGS.md) so it is settled once.

### Claims about other engines

**Name the engine, cite the source, never say "every".** On 2026-09-26 three
confident claims in Module 8 turned out wrong at the source: Bullet has shipped
gyroscopic forces *on* since 2.83 (the page said Bullet and PhysX both ship them
off); Bullet *multiplies* frictions and PhysX *averages* them (the page said all
three take `sqrt(a·b)`); and "1.0 m/s is the number every engine ships" was
Box2D's number — Bullet's is 0.2, PhysX's 2 m/s at defaults. A fourth put Box2D
among engines keeping four manifold points; being 2D, it keeps two. Every one was
a universal resting on one example, and none could be caught by a harness, because
a harness only measures the engine it is linked against.

- Quote the **header and symbol** (`btRigidBody::setupRigidBody` sets
  `m_rigidbodyFlags = BT_ENABLE_GYROSCOPIC_FORCE_IMPLICIT_BODY`) or the doc line,
  from the project's own repository (Bullet, PhysX, Box2D, Jolt and Filament are
  all readable on GitHub).
- "Every engine", "most engines", "the industry" — only for things that are
  definitional (every engine has *a* restitution threshold). For values and
  defaults, list the engines you checked.
- A closed-source engine's internals (Havok) are not a citation.

## 12. Pre-flight checklist

Run silently before emitting any lesson (master prompt §11):

- [ ] Every objective actually covered?
- [ ] Every formula preceded by intuition and followed by a numeric example — **arithmetic verified**?
- [ ] Diagrams present, labelled, captioned, and **referenced from the text**?
- [ ] Implementation narrated incrementally **and** full listings complete with **zero placeholders**?
- [ ] Manifest table, per-platform build/run commands, and expected result present?
- [ ] Pitfalls (symptom → cause → fix) and 2–5 exercises included?
- [ ] Conventions consistent with `conventions.html`?
- [ ] Prev/index/next correct in **both** navs, and `STATE.md` updated (in place, merged),
      with the lesson's detail appended to the matching `state/<section>.md` archive?
- [ ] Does the length serve depth — nothing padded, nothing truncated?
- [ ] The lesson's **hours come from `python3 docs/_template/estimate-hours.py`**, not from judgement:
      its index row and its page's `<dt>Time</dt>` take the script's number, the module subtotal
      and headline follow, and `check-curriculum.py` check 14 confirms 0.2's pace planner still adds
      up (update its `MODULES` array when a subtotal moves).
- [ ] Every code listing compiles at this point in the course?
- [ ] **`python3 docs/_template/check-builders.py` green** — every `build_NN.py`
      still reproduces its published page byte for byte (§15)? Run it whenever a
      lesson lands, and *before* editing a published page, so the diff you then
      read is trustworthy.
- [ ] **`python3 docs/_template/check-curriculum.py` green** — subtotals, totals,
      badges, nav chains and internal links all agree with the lesson table?
- [ ] Did this lesson's listings get **pinned** (`LISTING_SOURCE`) before the next
      one starts editing those files (§15)? A pin costs a minute now and is
      unrecoverable later.
- [ ] **`python3 docs/_template/check-continuity.py` green** — every file this
      lesson's commit changed is listed *whole* on its page, and a student who
      copies every listing in course order ends with HEAD (§16)? Run it after
      committing the lesson; it reads the lesson's own commit.
- [ ] **`python3 docs/_template/build-search-index.py` run** after the last edit to any
      page's prose, and `docs/shared/search-index.js` committed with it (§14)? CI runs
      `--check` and fails on a stale one.
- [ ] New pins, fragments and figures **`git add -f`ed**? `scratch/` is ignored,
      and `check-builders.py` builds from tracked files only (§15).

## 13. Verifying a page

```sh
# From docs/ — a plain static server is enough; there is nothing to build.
python3 -m http.server 8000
```

Check: light **and** dark; the page offline (kill the network — equations must stay legible);
code blocks scroll rather than wrap; the reading measure stays ~70–80 characters; and every
inter-page link resolves.

**Use a real browser (Playwright/Chromium), not an embedded preview pane.** The preview pane
reports computed styles that the page cannot actually produce, so a broken theme or a dead
highlighter can look fine there. Serve over HTTP and drive Chromium.

Then run **`check-page.js`** in that browser — it is the accumulated set of checks that have
each caught a real defect:

```js
// in the page's console, or via Playwright's evaluate()
fetch('/_template/check-page.js').then(r => r.text()).then(src => eval(src))
// => { …, pass: true }
```

It returns `pass: true` only when every array is empty. What it covers, and why each check is
there:

| Check | Catches | Learned from |
|---|---|---|
| Highlighter round-trip | The tokeniser corrupting a listing — silent, since the page still renders | 1.2 |
| KaTeX **positive** signal (`.katex` count == `.eq` count, exactly 2 script tags) | A missing maths renderer, which looks exactly like the documented CDN-unreachable fallback | 1.8 |
| SVG spill (viewBox) | A label outside its own figure | 1.2 |
| SVG text-vs-text | Two labels stacked | 1.2 |
| SVG **text-vs-shape** | A label sitting on a line or curve | 1.3, 2.1 |
| **Shared-asset positive signal** (`course.css` in effect, highlighter ran) | A wrong `../shared/…` prefix — an unstyled, inert page that throws nothing | CSS extraction |
| Horizontal page scroll, wrapped listings | Layout regressions | — |
| **Clipped without a toggle** | A folded listing the script never reached — code silently unreachable on a page that looks fine. Fires en masse if `course.js` fails to load at all | fold |
| Listing control ARIA | A toggle with no `aria-expanded`, or an `aria-controls` pointing at nothing | fold |
| **Badge vocabulary** (`.tag` takes `new`/`modified` only) | `class="tag mod"` — reads right, renders the right word, matches no rule, goes silently grey. 82 of them shipped | 3.7–5.1 |

Note the checker **expands every listing before it measures anything**. Otherwise a clamp could
hide the very lines causing a horizontal-overflow or wrapped-listing regression, and the layout
checks would pass on a page that is actually broken. The fold checks above run first, against the
collapsed state a reader really loads.

Three traps are baked into that script, all of which cost real time before they were understood:

- **`getBoundingClientRect()`, never `getBBox()`.** `getBBox` is in *local* coordinates, so any
  `<text>` inside a `<g transform>` is compared against the wrong origin and reports a confident
  false positive.
- **Skip `<defs>`.** An arrowhead's `<path>` lives there, is never painted at its own
  coordinates, and still answers `getTotalLength()` and `getScreenCTM()`.
- **Skip `.grid` via `closest()`, not `getAttribute()`.** Graph paper is *meant* to sit under
  labels, and the class is set on the wrapping `<g>` — reading the attribute off the `<path>`
  itself returns null and every gridline reads as an unclassed stroke.

**It still cannot see everything.** A label on a filled `<rect>`, or a line drawn through the
wrong row of a stacked diagram, need eyes — 1.2's Figure 1 had its comparison ramp drawn straight
through the event-tick timeline and only a screenshot revealed it. When a diagram has stacked
rows, compute the path coordinates and check the extremes land inside their band.

## 14. The shared CSS and script

Two files style and drive every page:

```
docs/shared/course.css     the stylesheet — design tokens, layout, diagram classes
docs/shared/course.js      theme toggle, syntax highlighter, listing folds, cross-reference
                           links, and what every page needs without its markup carrying it:
                           the tab icon, the main landmark, the Search button
docs/shared/search.js      the search dialog ─┐ both loaded by course.js the first time a
docs/shared/search-index.js   its index      ─┘ reader opens it, and by nothing else
docs/shared/favicon.svg
```

`search-index.js` is the one generated file in `docs/`. `build-search-index.py` writes it from the
pages, split at their headings by the same numbering rule the cross-reference links use, and its
docstring gives the format and the reasons. It is a script rather than JSON because a page opened
from a folder may not `fetch` anything.

**Edit these directly.** There is one copy of each and every page links it, so a change is live
across the whole course the moment you save. Nothing to propagate, nothing to re-stamp.

Each page links them from inside a marker pair, and `apply-shared.py` owns what is between:

```
<!-- SHARED-CSS:BEGIN -->      …<link>…     <!-- SHARED-CSS:END -->
<!-- SHARED-SCRIPT:BEGIN -->   …<script>…   <!-- SHARED-SCRIPT:END -->
```

```sh
python3 docs/_template/apply-shared.py           # fix every page's links
python3 docs/_template/apply-shared.py --check   # verify only; exit 1 on drift
```

**This is not a build step.** Readers never run it; the published files are static HTML linking
static assets and work by double-clicking, offline. It is an authoring-time tool. Run it when you
**add or move** a page, and run `--check` before committing.

**And run `--check` after any merge.** This one was learned the expensive way. The extraction that
created `docs/shared/` converted all 36 pages that existed *on its branch* — but that branch was
cut before Lesson 3.6 landed on `main`, so 3.6 was not among them and the merge had nothing to
convert. Both changes were individually correct; the gap opened between them, and 3.6 shipped
carrying an 881-line inline copy of a stylesheet that by then had a single source of truth. It was
caught weeks later, by running `--check` before adding the next page.

Note the shape of it: **this drift is introduced by merging, not by editing.** No diff to the page
shows anything wrong, because nothing about the page changed — it simply missed a change that
happened elsewhere. Combined with the silent-failure mode below, that makes it invisible to review.
A branch that adds a page and a branch that touches every page are a bad pair, and `--check` is the
only thing standing between them.

### Why a tool at all, if nothing is duplicated any more

Because the link's relative prefix depends on the page's depth — `shared/course.css` from
`docs/`, `../shared/course.css` from `docs/lessons/` — and **getting it wrong fails silently**.
Nothing throws. The page renders unstyled and inert, which looks like a page nobody has finished
rather than a page that is broken. It breaks by *moving* a file, not by editing one, which is
exactly the kind of change that gets committed without a second look.

That is the whole remaining risk surface. The older and larger one is gone: the CSS and script
used to be **duplicated into all 36 pages**, and by Lesson 1.2 the script existed in six
inconsistent versions — three C++ keyword lists, a CMake highlighter in one lesson, a
Windows-batch `::` rule in two. All silent mis-renders. Extraction removed the cause.

### What stays inline, and why

- **The two KaTeX CDN tags** live *inside* the `SHARED-SCRIPT` region and must stay there. They
  carry SRI hashes and an inline `onload`, so they cannot move into `course.js`; and they must
  stay between the markers because they once sat just *below* `SHARED-SCRIPT:END`, where nothing
  propagated them and every lesson shipped without a maths renderer for six lessons.
- **Page-specific JavaScript** goes *outside* the markers. Lesson 1.2's key-state widget sits in
  its own `<script>` earlier in the body and is never touched.
- **Page-specific CSS** likewise: `index.html` and `math-toolbox.html` keep a small `<style>`
  block of their own *after* `SHARED-CSS:END`.

The regions are independent — a page may opt into either, both, or neither.

`--check` also lints for `fill="…"` on an SVG `<text>`: `course.css`'s
`figure.dia svg text { fill: … }` always beats a presentation attribute, so an inline fill is
silently ignored. Use the classes in §7 instead.

### One trap when verifying

Do **not** decide "the stylesheet loaded" from `document.styleSheets[…].cssRules`. Over `file://`
WebKit treats every file as its own origin and throws a `SecurityError` reading the CSSOM — on a
sheet that loaded and applied perfectly. Judge it by computed style instead, the way
`check-page.js` does.

## 15. Reproducibility: a builder must still make its page

```sh
python3 docs/_template/check-builders.py              # all of them, ~25 s
python3 docs/_template/check-builders.py 51 66        # just these
python3 docs/_template/check-builders.py --diff 51    # show the first diff hunks
python3 docs/_template/check-builders.py --figures    # also regenerate the SVGs first
```

Every `build_NN.py` runs in a throwaway clone and its output is compared with the
published page. Exit status is 0 only when every one of them is byte-identical.

**The clone holds tracked files only.** `scratch/` is gitignored, but everything a
builder reads is **force-added** (`git add -f`) — the builders, their prose
fragments, SVGs, pins and harness sources, plus the generators behind them
(`figs_NN.py`, the `gen*` scripts) and the repair tools below: 1,383 files, 30 MB,
traced on 2026-09-26 with an audit hook on `open`. `.gitignore` itself is not
changed, because it is Lesson 3.5's listing. So a new pin or fragment must be
`git add -f`ed like any other source — a builder that reads one you forgot
**crashes** here, with a hint, instead of passing on your machine only.
`--worktree` clones everything on disk, to tell a forgotten `add` from a real bug.
Render captures (`.ppm`/`.png`), logs, probes and previews stay untracked: they
are output.

**Why this is a standing check and not a one-off.** On 2026-09-12 an audit found
**27 of 37 builders could no longer make their own page** — and the pages were
fine, so nothing was visibly wrong until someone tried to rebuild one. Two
independent causes:

| Cause | What it looks like | The fix |
|---|---|---|
| **A — unpinned listings** | The builder opens a repository path, so the page shows the code as it stands *today*. Once Module 5's refactor deleted `src/`, eleven builders died at their first listing; the rest silently showed later lessons' code. | `LISTING_SOURCE`, mapping each listed path to a frozen copy. |
| **B — stale body fragments** | A correction applied to the shipped HTML and never to the `lNN_body_*.html`, the pin, or `figs_NN.py` it came from. A rebuild *reverts* it. | Port the correction back into the source, with `scratch/autoport.py`. |

**The measurement is the part that was wrong before.** An earlier pass asked one
question — "did the page file change?" — and read *unchanged* as *reproduces*. A
builder that dies on its first listing writes nothing, so eleven crashes scored
as eleven passes, and the problem was filed as two builders. Exit status, output
existence and output equality are three independent axes; the script reports them
separately and never infers one from another. If you ever check this by hand,
**check the exit status as well as the diff.**

### Repairing one

Work one builder at a time, and never accept a diff you have not explained.

```sh
python3 scratch/pin_listings.py 51 --out scratch/_dict51.txt   # freeze + verify pins
python3 scratch/fix_builder.py 51 --commit 9e7c9fd --dict scratch/_dict51.txt
python3 scratch/autoport.py   51            # SHOW the outstanding corrections
python3 scratch/autoport.py   51 --apply    # port them back into the sources
python3 docs/_template/check-builders.py 51
```

The helpers, and the single idea behind them — **the rebuild diff is the oracle**;
every line it reports is a fix that lives on the page and not in its source:

| Tool | What it does |
|---|---|
| `scratch/pin_listings.py` | Freezes every listed path from a commit, then *verifies* each pin appears verbatim in the shipped page. A wrong commit is caught here rather than as a mystery diff later. |
| `scratch/which_commit.py` | Decides, per file, which commit's version a page actually published. The page embeds each listing escaped, so this is a substring test, not a judgement call. |
| `scratch/fix_builder.py` | The three mechanical edits every pre-5.8 builder needs: add `LISTING_SOURCE`, retire the STATE stamping, stamp the shared-asset marker comments. |
| `scratch/autoport.py` | Derives the corrections from the rebuild diff and ports them back. **Unbalanced hunks are reported, never guessed** — pairing a 3-line change against a 1-line one positionally would corrupt the source. |
| `scratch/extract_listing.py` | Recovers a listing's lesson-era text *from the page itself*, round-trip checked. The last resort for a gitignored file (`scratch/verify_NN.cpp`) that later lessons rewrote. |
| `scratch/extend_pins.py` | Grows a partial `LISTING_SOURCE` to the full listing set, keeping the original dict as a comment for its provenance. |

### Four things that cost real time here

- **A page can be pinned to a commit that is not its own.** When a lesson landed,
  its session sometimes re-ran the *previous* builder to retrofit a `next` nav
  link — and the live reads pulled the new lesson's code into the old lesson's
  page. `05-02` shows `ENGINE_LOG_*` and `image_report`, both of which Lesson
  **5.3** introduces; `05-04` shows a doc comment saying "Lesson 5.5 replaced
  this struct's contents", inside Lesson 5.4. Their pins therefore come from
  `ea7a05f` and `d599928`. Decide it with `which_commit.py`, never by assuming.
  The pedagogical defect underneath was fixed on 2026-12-28: both pages listed code
  that includes headers of the *next* lesson, so neither could be built. Their pins
  are now each lesson's own version (`5175d70`, `aeb4a4b`) with every later
  correction merged back on, and check R4 (§16) fails on the next such page.
- **`html.unescape()` is not the inverse of the builder's `esc()`.** `esc()` maps
  five characters; `unescape()` decodes the whole HTML5 entity table, including
  legacy entities that need no semicolon. Use the five-rule inverse, `&amp;` last.
- **The drift class recurses.** A page's source is a `.svg`; the `.svg`'s source
  is `figs_NN.py`. Porting a diagram-label fix into only the SVG leaves the
  generator able to revert it. `--figures` is the check for that layer.
- **A correction can sit at any offset inside a wrapped Python string.** A figure
  caption is split across several source lines, so a fix may exist as a whole
  line in no source at all, and may land as the first or last character of a
  fragment. `autoport` searches with context on either side *and neither*.

### Known gaps, so they are not rediscovered as bugs

`figs_45.py`, `figs_46.py` and `figs_48.py` read `.ppm` render captures that later
sessions overwrote, so `--figures` reports those three as DIFF. **The published
SVGs are correct and the pages rebuild from them** — it is the SVGs' own inputs
that are lost, and recovering them would mean re-rendering Module 4 demos on a
Module 6 engine. `figs_511.py` reads `build/swarm511.ppm`, which is why
`--figures` keeps `build/` in the clone.

## 16. Continuity: a student who follows the pages must end with the engine

```sh
python3 docs/_template/check-continuity.py            # R1 + R2 + R4, ~2 s
python3 docs/_template/check-continuity.py -v         # every finding, with its size
python3 docs/_template/check-continuity.py --replay   # + per-lesson drift from its commit
python3 -m unittest discover docs/_template/tests     # the checkers' own tests
```

`check-builders.py` proves a page is what its builder says. It cannot prove the
page says *enough*. On 2026-09-26 a replay found 23 lessons (5.2–6.16, 8.4, 8.8)
whose commits changed files the page never lists whole — 6.15 adds 156 lines of
image-based lighting to `shaders/scene.frag.hlsl` and lists only the skybox
shaders — so a student following Modules 5–6 could not reach the engine as
shipped. Every page looked complete.

The checker replays the course the way a student would: in course order
(inserted `b` lessons included), copy every listing tagged `new`, `modified` or
`unchanged` over the tree; at 5.1, first run that lesson's move script, replayed
exactly (its unit test pins the script's text). Then:

| Check | Question | Fails when |
|---|---|---|
| **R1** | Does the replay *end* at HEAD? | A course-owned source (`engine/`, `demos/`, `shaders/`, `cmake/`, root `CMakeLists.txt`) is missing or differs. `-v` says whether the difference is code or comments only. |
| **R4** | Can the lesson be built by somebody who has got no further? | A file in the tree includes a project header that no lesson so far has listed. |
| **R2** | Did each lesson list what it changed? | A file its `Add Lesson` commit added, modified or renamed is not listed whole on its page (5.1's scripted moves excepted). |

**Known defects are a ratchet.** `continuity-known.txt` holds the defects that
exist and are scheduled for repair. The check fails on any defect *not* in it (a
regression) and on any entry that no longer fails — delete the line when you
repair it. The list can only shrink, and every run prints how many remain.

**All of it was repaired on 2026-09-26/27: R1 0, R2 0, and the known list is
empty.** 195 whole listings were added across 24 lessons (and 46 manifest rows),
which grew `docs/lessons/` from 32 to 39 MB — the price of the rule, paid once.

**Repairing an R2 omission** — mechanically, with `scratch/repair_continuity.py`:

```sh
python3 scratch/repair_continuity.py 615          # show what it would do
python3 scratch/repair_continuity.py 615 --apply  # pin, register, place, rebuild
```

It pins each omitted file from the lesson's commit, replays any later erratum
commit onto the pin (the 2026-09-08 roadmap reshape renumbered comments in 27
engine files; a pin taken from an older commit must carry the rename too — line
by line where the patch's context has moved on), registers the pin in the
builder, inserts the placeholder before the lesson's harness, and names every
file the page never mentions, which also needs a **manifest row** — prose, so by
hand. Then `git add -f` the pins and `check-continuity.py --prune`. Afterwards,
**read the prose around the listings**: 5.3 said three files were "listed whole
in Lesson 5.2", 8.8 called itself "the only place in this course where a changed
file is not listed whole", and 6.15/6.16 opened with "Five/Six files in full" —
every one of them true of the old page and false of the repaired one.

**Only the Code Listings section counts.** 6.9 captioned a ten-line excerpt of a
372-line `shadow.cpp` with the `modified` tag in its Implementation section; a
tag-only rule took the excerpt for the file, and the real change never reached
the page. A listing is whole only inside **Complete Code Listings** (§6.7 of the
master prompt). Outside it, **an excerpt never carries a `new`/`modified` tag** —
caption it `path — what it is` (`engine/src/phys/cast.cpp — cast`), or use the
tag's text to name the step (`step 3`, `the resolve`), never the bare word a
student will read as "replace your file with this".

**5.1's move script is replayed exactly, and tested by running it.** Its sed now
rewrites both mechanical changes the page promises (the include spelling,
including `pong.hpp`'s own, and the path comment on line 1) using `-i.bak`, the
one in-place spelling GNU and BSD sed share. `test_the_published_script_does_what_
the_replay_models` runs the published text with the machine's own sed — BSD on a
Mac, GNU in CI — and compares with the replay.

**Consequence for inserted lessons.** A `6.17b` sits *before* 6.18–8.13 in course
order, so any file it adds must also appear in every later full listing of
`engine/CMakeLists.txt`, `engine/include/engine/engine.hpp` and
`demos/CMakeLists.txt`. R1 enforces that: a later listing without the insertion's
lines leaves the replay short of HEAD.

## 17. Inserting a lesson into a published sequence

Four lessons were inserted after the post-Module 8 review — 6.17b, 6.18b, 7.7b and 8.14 — and
CLAUDE.md §9 has always allowed it ("insertions are numbered `2.4b`; approved lessons are never
renumbered"). What it did not say is that an insertion is written *after* the lessons that follow
it in course order, so git history and course order disagree, and every page after it was built
from a tree that never contained it. This section is how an insertion keeps
`check-continuity.py` exact.

1. **Design it additively.** The insertion adds; it does not change behaviour later lessons
   measured. Every later harness, golden and render must come out byte-identical (timing lines
   aside). If a later lesson's number moves, the insertion has changed something it should not
   have — fix the insertion, not the later page.
2. **Prefer the files that already exist.** New engine files force the build lists to change,
   and those lists are listed whole on many later pages.
3. **When shared files must change, carry the hunk forward.** For each file the insertion
   changes that a *later* lesson lists whole — typically `engine/CMakeLists.txt`,
   `engine/include/engine/engine.hpp` and `demos/CMakeLists.txt` — apply the insertion's hunk to
   every later pin of that file (`git apply --check` first, then `git apply`), so a student who
   copies listings in course order keeps the insertion's lines. Expect roughly twenty later pins
   for a Module 6 insertion, a dozen for 7.7b, none for 8.14. The last pin must equal HEAD (R1).
4. **Re-point the neighbours.** The previous lesson's `next` and the following lesson's `prev`
   are hard-coded in their builders (for 6.17b: `build_617.py` and `build_618.py`); rebuild both.
   `check-curriculum.py` checks the chain once the new page is published.
5. **Update the module's project tree** (the annotated tree at the end of the module's last
   lesson: 6.18, 7.8, 8.13 §18) with any new file, and regenerate the lesson map
   (`check-curriculum.py --write-lesson-map`).
6. **Bookkeeping.** The row already exists (planned); publish it with the hours
   `estimate-hours.py` gives, a filename `NN-NNb-slug.html`, the STATE.md completed roll in course
   order, and `next:`. Carry any `pending-code-corrections` (STATE.md `decisions:`) for files the
   insertion lists whole — those corrections were waiting for exactly this.

`check-continuity.py` orders lessons by the index, b-lessons included, so steps 3–5 are enforced:
a missing hunk shows as R1 (HEAD differs from the last listing) or as a later lesson that no
longer reproduces the tree. Git history is not the course: after an insertion, a checkout of a
later lesson's commit lacks the insertion's code, and the pages are the canonical per-lesson
state.
