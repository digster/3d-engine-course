# Changelog — the engine, lesson by lesson

Moved verbatim from README.md on 2026-09-27, when the README became a short front door. Two
parts, in the order they stood there:

1. **The newest-lesson notes** — the README's opening, as it stood: a status line that stopped
   being updated at 8.3, the notes for 8.3 and 8.1, and one line that grew by a paragraph per
   lesson from 8.4 to 8.13. The demo tour covers 1.8 to 6.8 and touches 7.1 and 7.4;
   the other lessons of 6.9–7.8 never had README notes — their pages are the record.
2. **The demo tour** — every program, key and flag, and what each one shows, as the lessons
   added them.

New lessons append their entry to the relevant part; the README keeps only the current status.

---

## Newest-lesson notes

**Status:** curriculum and conventions published; lessons in progress — **Modules 0–4 are complete**, **Module 5 is complete** — all 12 lessons, ~62 h, closed out of order by its checkpoint game — and **Module 6 is complete** — all 18 lessons, ~93 h, the longest module in the course — **Module 7 is complete** — all 8 lessons, ~47 h — and **Module 8 is under way** (**93 of 107**).
The newest lesson is [8.3 — Angular Dynamics: Torque and the Inertia Tensor](docs/lessons/08-03-angular-dynamics.html),
which teaches the engine to **turn**. Eighty-five lessons in, nothing in it could tumble: 8.2 gave a
body a mass, which answers one question — how hard is it to push? — and this lesson answers the other
one, which turns out to need **nine numbers rather than one**. Spin a book about its three axes and
you get three different resistances; spin it about an axis *between* two of them and the angular
momentum does not point along the spin axis at all, and a thing that eats a vector and hands back one
pointing somewhere else is a matrix. The **inertia tensor** falls out of `L = Σ m r × (ω × r)` in four
lines — and then the expression the derivation produces turns out to be the one you must not ship: its
diagonal is `|r|² − x²`, a sum of three squares with one subtracted straight off again, so for a plank
at `(1000, 0.001, 0)` a `float` computes `1000000 − 1000000` and returns **exactly zero**. The
consequence is behavioural rather than numerical — every plank, rail and sword in a level silently
refuses to spin about its own length. Then the **parallel-axis theorem**, verified by a test that
passes only if the theorem is exactly true (a naive grid sum is low by precisely `1 − 1/N²`, predicted
before it was measured), and skipped it costs you a compound body **15.3× too small** that passes
every validity test there is — because it is a perfectly good tensor, of a body whose parts are all
piled on top of each other. Then the basis change `R I Rᵀ` and its plausible twin `Rᵀ I R`, which is
symmetric, has the same trace, the same determinant and the same principal moments, is out by 1.57,
and *passes any test built on a 90° rotation*. Then rotation itself: two 90° turns in the other order
land **120° away** while the sum of the rotation vectors is identical, so `q += ωh` is not merely
inaccurate — it is **not a rotation**. And then the payoff, which is one of the loveliest results in
mechanics. A torque-free body **conserves L and does not conserve ω**, swinging its angular speed by
**10.85%** with nothing acting on it, between bounds derived *by hand* and then measured to four
digits; and spun about its middle axis it **flips end over end, forever**, every 2.6651 s, at a rate
Euler's equations predict to a tenth of a percent. The term that causes all of it is the one many
engines drop, for a measured reason — integrated explicitly it diverges by **3.3 × 10¹¹** at
30 Hz — and the fourth answer to it is the interesting one: the gyroscopic term is **not physics at
all**, it is the price of choosing `ω` as the state variable, and storing the momentum instead makes
it vanish from the equations. Which produces the one table in the course where a *smaller* step is a
worse answer. The `spin` demo draws the flip, with a key that turns it off.

Module 8 is physics, and it opens with [Lesson 8.1](docs/lessons/08-01-integrators.html), which is
about the two lines everybody writes first. Eighty-three lessons in, *nothing in this engine moves
on its own*: every position in every demo was authored, by a sine of the clock or a keyframe or a
slider. A physics engine computes where things are from how they are **moving**, and before mass or
shapes or contacts there is one question in the way — you have a position, a velocity and an
acceleration; advance them by `h` seconds. The answer that occurs to everybody first is
**unconditionally unstable**: not inaccurate, not needs-a-smaller-step, but wrong at every step size
there is. The whole lesson turns on one number. For a linear restoring force a step is a **2×2
matrix**, and a determinant is the factor a matrix scales area by — explicit Euler's is
`1 + h²ω²`, greater than one always; semi-implicit Euler's is **exactly 1**, because moving one line
above another makes two terms cancel algebraically. On a 1 Hz spring at 60 Hz that surplus is
**1.0966% per step**: ×1.92 energy per second, **×1.13 × 10¹⁷ in a minute**, a one-centimetre
overlap becoming 3,357 km. The fix is measured at **0.994 ns against 0.963 ns** per body per step —
a free lunch, which is the rarest thing in engineering. Along the way: why *order of accuracy is
blind to all of it*, because order asks about `h → 0` at fixed time while a game asks about
`t → ∞` at fixed `h`; what semi-implicit Euler **actually** conserves, which is not energy but a
sheared cousin of it held to **4.6 × 10⁻⁶** over 3,600 float steps while the true energy wobbles by
exactly `hω`; why that shadow quantity being an ellipse rather than a hyperbola *is* the stability
limit `hω < 2`, bisected at **0.3182939 against 0.3183099**; and why **bounded is not the same as
right** — at `hω = 1.95` the orbit is perfectly stable and swings by a factor of forty. Gravity
forgives every integrator (all three err by `±½·a·h·t`, *linearly*, so your first falling-cube demo
is fine) and a contact forgives none, which is the argument — made before meeting the machinery —
for why Lesson 8.10 will solve impulses instead of penalty springs. The narrow phase then arrives in four lessons — [8.4](docs/lessons/08-04-collision-primitives.html)'s Separating Axis Theorem, [8.5](docs/lessons/08-05-gjk.html)'s GJK, [8.6](docs/lessons/08-06-epa.html)'s EPA and [8.7](docs/lessons/08-07-contact-manifolds.html)'s contact manifolds — and 8.7 is where it stops being arithmetic about a pair and becomes something a solver can stand a crate on. 8.6 returns how deep two shapes overlap, which way to push them apart and a pair of witness points, and a crate resting on a floor still will not sit still, because **a contact force acts at a point and therefore exerts no torque about that point**. Measured with the same gravity, the same impulses and the same normal in both arms: four contact points settle at 1.16 mm of penetration and 5.2 °/s of residual rotation; the same contact reduced to its deepest single point sinks **21.27 mm** and rocks at **27.99 °/s**, permanently — and the uncomfortable half is that it still carries roughly the same *moment*, by chattering, which is exactly why single-point contact looks nearly fine in a demo and is unusable in a game. The statics is derivable first (`m·g·(w/2)` = 49.05 N·m, bisected at 47.87) and the geometry needed a new interface: 8.5's claim that a convex set is *determined* by its support function is true, and `support(d)` still returns **one point** when the argmax is a whole square — 4,000 directions from a cone a thousandth of a degree wide return **all four corners**. So the shapes learn to return a whole feature and the two are clipped against each other with Sutherland–Hodgman, the algorithm 3.3 wrote for the near plane. Then persistence, and its trap: over a crate's landing a ten-micrometre position match finds **0.00%** of the contacts while an id match finds 82%, and hold the crate still and *both* find 100% — a position matcher passes every test you would write for it and fails when things move. The lesson also contains two mistakes worth more than the code: a control that convicted the manifold of the *test's* own error, and a knob written for a real hazard, measured at zero flips over 208,000 pairs, and taken back out. Then [8.8](docs/lessons/08-08-broadphase.html) zooms all the way out, because **you cannot afford to run any of that**: 8.7's whole chain re-measures at 432&nbsp;ns a pair, and `n(n−1)/2` of those blows a 60&nbsp;Hz frame at **n = 278** — a small pile of crates. A broadphase asks the cheap question of every pair and is allowed to be wrong in exactly one direction — *it may report pairs that do not touch; it may not omit one that does* — and everything in the lesson falls out of that asymmetry. The grid is hashed and rebuilt every frame; the two hard parts are duplicates (the usual fixes cost **45%** and 5% of the entire broadphase, while the exact owner-cell rule costs three `max` calls — and the closed form for how many duplicates it removes agrees with the grid's own counter at **3271 and 3271**) and the teapot in the stadium (one ground plate wants **80,802 cells** to itself, three times what two thousand crates want). Along the way the famous `floor`-versus-cast bug measures at **zero pairs lost**, because a range-walk grid needs only a *monotone* cell map — while the innocent mistake beside it loses **66.7%**; the cell-size rule of thumb becomes a two-term cost model whose constants turn out to be properties of the machine rather than of the scene; and the crossover comes out honest: **below about a hundred bodies the whole stage is a net loss**. Then something moves: [8.9](docs/lessons/08-09-impulse-response.html) is the first file in `engine::phys` that writes a velocity, and it gives the obvious answer — a spring proportional to the overlap — **164 tuned settings** before rejecting it, whereupon the measurement refuses the section's own claim. A penalty contact is not unstable, it is *tuned*: the best of the 164 lands the crate perfectly at 108 mm of penetration or holds it at 12.6 mm while it bounces 367 forever, and what actually kills it is **transfer**, because the same spring under a 200 kg crate lets it 962 mm into a half-metre floor. An impulse has no stiffness to be stable about, because a collision is an *event*: one linear equation per contact in one scalar unknown, whose constant is the effective mass — rearranged into a form that *proves* the division is safe and checked two ways over 200,000 contacts. Restitution then brings the strangest artifact in the module, a ball that hops **forever** at a height the lesson predicts in closed form to 1.000&times;, because gravity is applied before the solver looks. And [8.10](docs/lessons/08-10-sequential-impulses.html) is the loop around it, plus the two failures the loop cannot fix on its own. Iteration contracts the residual by a measured **0.53 per sweep** — and a four-point manifold on a *single* crate is already a system, because three quarters of the effect of an impulse at a corner is rotation and rotation is what the four points share. Warm starting closes a loop four lessons in the making and takes a settled tower from *collapsing* (2,020 mm of sink) to 40 mm at the same cost — and, in the process, exposes a bug three lessons old: the cached friction impulses are **coordinates in a basis nobody stored**, and the basis flips by ninety degrees on 0.96% of frames. A position correction repairs the overlap no velocity solve can see, and the default is the one that does *not* throw a crate spawned 200 mm inside the floor **99 mm into the air**. Islands partition the level on one rule — a body that cannot move is not a bridge, which is **20 islands against 1** — and sleeping takes a settled yard's solve from 131 µs to **3**, provided the sleep test runs *after* the solve, because before it every resting body in the scene is travelling at `g·h`. It ends where it must: **eight sweeps hold five crates and do not hold ten**, which is what a Gauss–Seidel solver is, and the reason 8.11 writes a constraint as a Jacobian. And [8.11](docs/lessons/08-11-constraints-and-joints.html) does: a constraint is **one row of twelve numbers and two bounds**, a contact normal turns out to be exactly such a row (checked to **1.9 × 10⁻⁷** on two hundred real contacts), and the general form is **27% faster** than the hand-written one because it stores `M⁻¹Jᵀ` — the prediction it was handed said the opposite. A rod is a contact without its clamp, a rope is a contact turned inside out, a ball-socket is three coupled rows solved as one exact 3×3 block, and a hinge adds two angular rows, a limit that gets speculation for free because a hinge always knows its angle, and a motor whose stall torque bisects to exactly `m·g·d`. A velocity-level joint drifts along a tangent by a Pythagorean recurrence the simulation tracks to 1.7 × 10⁻⁷ and loses **ρ(ωh)²** of its energy every step; Baumgarte, caught throwing crates out of floors in 8.10, turns out to *conserve* a turning joint's energy and to leave 0.35 J of spin in a limb pulled back into its socket. And one number arrives three times — the parallel-axis ratio **ρ = m·d²/(I_cm + m·d²)** sets a pendulum's period, a joint's dissipation, and the rate a hinge limit converges against its pin, **0.7481 per sweep** for a door, which is why a door with no restitution still bounces off its stop. [8.12](docs/lessons/08-12-ragdolls.html) puts those joints on a skeleton: 7.7's humanoid becomes **eleven capsules** with Dempster's segment masses, four hinges and six ball-sockets with a **swing cone and a twist range**, and a jogging character is handed to the solver in mid-stride and back. The angles are a swing–twist split, not Euler angles (Euler's sensitivity is **609.9** at an arm raised forward, swing–twist's 1.55); the swing's row is exact, and the twist's is the **half-way axis over cos(φ/2)** — a row about the bone is wrong by the swing plane's turning, which round a loop is the loop's solid angle: **Codman's paradox**, to three decimals. Kinematic bodies are *steered* by velocity, so the handoff keeps the character's momentum exactly (**204.40 kg·m/s**) — the chord is semi-implicit Euler's own velocity — and the return blends from the pose read off the bodies, moving no bone by more than 0.06 mm. The ragdoll also found **two bugs the module had shipped** — 8.11's position pass never repaired a violated two-ended limit, and 8.10's islands never let a moving kinematic body wake anything — and fixed both with the earlier harnesses still agreeing with their pages. [8.13](docs/lessons/08-13-character-controller.html) closes the module with the one body a game must *not* simulate: the player. A rigid capsule on 8.10's solver hangs on a wall mid-jump at any stick speed above **g·h/μ** (27 cm/s at μ = 0.6), slides 2.91 m after the stick is released and climbs a 20 cm ledge only at 8 m/s — Newton being right about everything the design wants false — so the character becomes a massless capsule that asks one question, answered by a **shape cast**. A cast is Newton's method on a convex distance and is safe because each step stops at a separating plane, which is why it must step from GJK's certified *lower* bound (stepped from `distance`, 377 of 6,049 casts ended inside the skin). The rest is policy with a number: clip the *original* motion against every surface or walk back and forth in a corner at 58 cm/s; a round bottom climbs a **90.8 mm** curb for free, stands 219 mm past an edge and needs a step-up to carry it up to 90.8 mm across; a rider carried by velocity spirals off a turntable at **e^(πωh)** a revolution; and a kinematic proxy, *steered* and never teleported, pushes crates at the character's own speed. The controller tunnels through nothing at 10,000 m/s, and Module 8 — thirteen lessons, every piece of physics built rather than imported — is complete. Module 7 is the rotation arc, and it is deliberately the long way round: Euler angles and their twenty-four readings (7.1), the single turn Euler's theorem promises (7.2), the *plane*, where composing a rotation is one multiplication and two mirrors visibly make a turn of twice their angle (7.3), and then quaternions (7.4) — whose multiplication table is **derived** from one sentence about space rather than handed over, and whose half-angle, sandwich and double cover all fall out of a single calculation — and (7.5) **slerp, and the storage swap**: `a·(a⁻¹b)ᵗ` for the fourth time in three lessons, because it is the definition of a geodesic on any group rather than a fact about quaternions, and then the half with no analogue in the plane. The double cover gives every pair of orientations *two* arcs and **49.6%** of random pairs name the wrong one; one dot-product comparison fixes it, and the bug without it is a character spinning **359°** between two keyframes a degree apart. The same fact then pays a dividend nobody advertises: because that comparison confines the arc to one hemisphere, nlerp's schedule error — *unbounded* in the plane, where 7.3 measured **13,131×** — is capped here at **exactly 2**, and at **8.1491°** of pose. The cost and the guarantee are the same fact. Two measurements then refused the claim they were written to confirm: the lesson's own metric had to be **rewritten before anything could be measured**, because 7.4's `2·acos|a·b|` is blind near zero and scored slerp's own geodesic at **−41.10% of its own arc**; and a table of small-arc errors printed a clean `0.0000e+00` for a function returning *NaN*, because `std::max(x, NaN)` returns `x`. `transform::rotation` is now a `quat`, twenty-five call sites moved, and the narrower type found **three places that had never put a rotation in a field called `rotation`** — one shipping in the engine since 5.11 and one a published demo whose camera boom had been storing a *sheared* basis since 5.12, repaired not with a wider field but with one more node. The golden render came back **byte-identical**. Then (7.6) **skeletal animation**, where the module stops being about rotation and starts being about a character. Skinning carries more *vocabulary* than mathematics, so the vocabulary goes and the one matrix that matters is derived from **Lesson 2.8's naming convention alone**: `model_from_joint · joint_from_model`, whose inner labels cancel because they name the same joint at two different *times* and whose outer labels are the same space — so a skinning matrix is `model_from_model`, which is simultaneously the licence to add four of them together and the reason the sum is not a rotation. The inverse bind matrices then cost **no matrix inversion at all**, because inverting a product reverses it and the inverse chain composes with the same flat loop on the other side — finally writing the `local_from_parent` Lesson 2.8 declined to write until a caller existed. At the bind pose every skinning matrix is exactly the identity, so **one number tests a whole rig** with no reference image: `4.768e−07`, against a control that nudges one bind by 0.01 and goes four orders louder. And the artifact is the module's half-angle met a third time — a twisted limb collapses to `cos(θ/2)` of its radius, *exactly zero* at a half-turn, reopening to `cos(θ/2n)` across **n** joints, which is what a forearm twist bone is; a bend obeys the same cosine on the *minor axis of an ellipse*. Two findings refused the expected answer: the one-liner that linear blend skinning is “nlerp without the normalise” is wrong **in both directions**, and a benchmark came back **18.1× too slow** because `cmake -S . -B build` leaves `CMAKE_BUILD_TYPE` empty and a harness's `-O2` does not reach the library it links. The CPU software rasterizer is finished end to end, the same scene is drawn on a real GPU through SDL_GPU, and the tree is now a static library with a public API, a platform/application layer, its own logging, handle-based resource storage, an asset system that can load, share and free, a reusable A/B timing harness that has decided three architecture questions with numbers instead of folklore, and **a working from-scratch ECS** — a generational entity id honoured by every pool, sparse-set component storage, queries that lead with the smallest pool, a **transform hierarchy** whose resolve cost is flat in depth with a camera that is an ordinary entity, (5.10) an **input layer that knows what the player meant** rather than which key they hit, (5.11) **a debug-draw system and a tooling UI** — a queue of world-space geometry with lifetimes that anything in the engine can fill, and Dear ImGui behind a 182-line facade — and (5.12) **a game**, which is Module 5's checkpoint and the first program in this repository written from *outside* the boundary Lesson 5.1 drew by somebody who did not already know where everything was. It keeps a list of what the published headers could not do, and there are **seven**. Two are promises the engine had already made: `engine.hpp`, which calls itself *"the whole public API, in one include"*, listed **40 of the 55 headers it could have** — missing the entire ECS, the asset store, handles, the logger and the action map — and it rotted for a mechanical reason worth more than the bug, namely that **nothing in the repository includes it**, so it was never compiled and nothing could ever fail; it is completed and then *checked*, at configure time, by a glob used as a lint. The measurement justifying that comes out **backwards**: the broken umbrella was *cheaper* (0.28 s) than including exactly what the game uses (0.37 s), because the fourteen headers it omitted are the templated ones — incomplete and cheap are indistinguishable on a stopwatch. The second promise is `scene.hpp`'s, made in 5.1 — *"Module 5's ECS replaces the struct with components"* — kept here by `gfx/renderable.hpp`, and **at two callers rather than three, against this engine's own stated rule**, because what is duplicated is not an idiom but a known-broken `mat4`→`transform` conversion whose predicted removal never happened; the round trip is then proved exact to **zero**, with a control that fires at 1.0. The camera is the lesson's derivation: parent it to the player and you have a follow camera for free, and it is *wrong*, inheriting 22° of cosmetic roll and a non-uniform scale — and the boom that cancels both has one trap, which this file shipped. **The inverse of a product reverses**, so the unscale comes first; written the way the English reads it agrees on *x* to four decimals and is out by **36%** on *y*, and the symptom was not a tilted horizon but a **headless run that hung for ever**, because `SDL_assert` is a retry loop and a build server has no dialog to answer it. The unit cube spans ±0.5 while the icosahedron has radius 1, which cost three separate factor-of-two bugs in one file. And the five findings left open — no collision (the wall is a clamp and the pillars are scenery you drive through, with their bounding boxes drawn from the very matrix a solver would use), no text (the HUD is SDL's debug font and vanishes headless), no audio, no public path from an entity to the GPU renderer, and an ECS `view()` with no `const` overload — are named, measured and dated **at hour 62 instead of hour 434**, which is the whole reason a checkpoint exists — and, opening Module 6, (6.1) **a colour pipeline that is correct at both ends**, which found and fixed a four-module-old bug that had every GPU-rendered pixel too dark, (6.2) **a shading equation with units** — a BRDF measured in inverse steradians, a light measured in irradiance, and a hemisphere integrator that turns "is this model physically plausible?" into a number — (6.3) **a story about what a surface is**: three microfacet distributions and a masking term, each held to an identity that has a right-hand side, and (6.4) **a physically-based BRDF, live in both renderers** — Cook–Torrance with its `4(n·l)(n·v)` denominator *derived* rather than quoted, Fresnel built from the physics with `F0` read off an index of refraction, the metallic workflow arriving as a consequence, and energy conservation measured at a worst hemispherical reflectance of 0.9255 where the model it replaced reached 1.4300, (6.5) **a material system** &mdash; one home for what a surface is, referencing its textures by handle rather than by pointer, with the rule that decides membership set by the hardware rather than by taste &mdash; and (6.6) **a glTF 2.0 loader**, text and binary, with node hierarchies, multi-primitive meshes and the full metallic-roughness material model arriving through the asset store with *no conversion at all*, because three of the four convention checks against this engine come out as "do nothing" &mdash; (6.7) **per-pixel normals in both renderers**, from a tangent frame derived out of the uv chart rather than copied, with a texture that finally knows whether it holds colour or data, and (6.8) **shadows in both renderers** &mdash; a z-buffer rendered from the light, an orthographic projection derived from an interval remap, and a bias that is *derived rather than tuned*: shadow acne turns out to be a sampling error whose magnitude follows from half a texel of lateral travel times the surface's slope, predicted at 50% of a lit plane and measured at 50.1%, with the worst real error reaching 92% of the derived bound, and (6.9) **cascaded shadow maps** — the light's box fitted to a slice of the *camera's* frustum rather than to the scene, with the two artefacts that only exist once that box moves: a corner-fitted box changes size by **30.2%** when the camera merely turns (cured by a bounding sphere, measured spread 9.9&times;10⁻⁸, at a cost of 29% of the resolution), and a sliding texel grid makes every edge crawl (cured by snapping, drift 0.499 texels → 7.6&times;10⁻⁶). Its real subject is an **audit**: 6.8 derived its bias from `world_per_texel`, cascades change that quantity by 7.3&times;, and not one line of the derivation had to move — while the *device-space* bias turns out to be constant across cascades because the sphere's radius cancels, with the one exception the mechanism predicts. It ends by measuring a scene where cascades **lose**, and (6.10) **mipmapping, trilinear filtering and anisotropy** — a debt Lesson 3.9 measured and deferred, and that four later lessons repeated, once in a *shipped public header*. The level is `log2` of the footprint, and the footprint is the CPU-specific part: a GPU shades in 2×2 quads so `ddx` is a subtraction, but a scanline rasterizer has no neighbour, so the derivative comes from the triangle by the quotient rule — **exact**, and checked against a central difference of the real interpolation to 5.79×10⁻⁶. It also quantifies the famous linear-light bug: a chain averaged in sRGB bytes delivers **42.2%** of the light it should at level 1 and compounds, which is why the symptom is a surface that dims as it recedes, and (6.11) **transparency in both renderers** &mdash; which is not a new feature but a *correctness gap in shipped code*: the pipeline had said `no blending` since 4.4 and the glTF importer ignored `alphaMode` entirely, so every downloaded asset with foliage or glass rendered as opaque cardboard, silently, and alone among that importer's gaps it fired no status &mdash; because a status says *the file wants what the engine cannot do*, and there was no blend state to be the other operand. Alpha is **coverage**, not opacity, and everything follows: `over` is an area-weighted average, therefore a lerp, therefore linear-light, so half-coverage white over black is code **188** where lerping stored bytes gives **128** and delivers **42.9%** of the light &mdash; and the *hardware* makes the same mistake, measured at 188 against 127 between an `_SRGB` target and a `UNORM` one, discharging a prediction left in a shader comment six lessons earlier. Masking costs **zero** pipelines and one reordering (the depth write moves after the fragment &mdash; the same dependency that costs a GPU its early-Z); blending costs **six**, because a second axis of state multiplies rather than adds. Premultiplied alpha turns out to be for *filtering* rather than for compositing, a coverage-preserving mip chain stops foliage dissolving with distance (**31.2%** of the leaves gone by level 6 without one), and the engine gains its first per-frame sort &mdash; with the ceiling of per-object ordering named rather than glossed, and (6.12) **an HDR pipeline in both renderers** &mdash; which opens by establishing that the engine had no HDR *bug*: it had been **avoiding the question by construction**, because 6.2 set `k_reference_irradiance` to &pi; so a white surface renders at exactly 1.0 and the demo's roughness of 0.49 peaks at 0.8676, just under. Change that one number and the same shading equation returns **55,917** for a polished metal &mdash; 15.8 stops &mdash; every bit of which an 8-bit target stores as code 255. Exposure arrives on the photographic EV scale, which locates the old behaviour at EV &minus;0.263 rather than beside the new scale as a special case; Reinhard is derived in one line and its white point from requiring f(W)=1, while ACES is named honestly as a five-constant *fit* whose toe costs 13 codes at the dark end. The resolve is a **second render pass** with no vertex buffer &mdash; one triangle rather than two, and 4.1's quad traversal says why &mdash; because an exposure derived from the frame cannot be known while the frame is being drawn. And it pays off 6.11: compositing on a float target is **8.1&times;** cheaper, because that decode-and-re-encode round trip was never a cost of blending, it was a cost of storing something other than light, and (6.13) **a bloom in both renderers and a post-processing stack** &mdash; which opens by measuring that 6.12 stopped bright values being destroyed by the *fragment shader* but did not make them **visible**. Bisected through the engine's own encode, the lid only *moved*: ACES saturates at **6.3774**, so that polished metal still spends **13.10 stops** on a single code &mdash; and no curve can do better, because an 8-bit sRGB display holds **11.69 stops in total**. Note which operator has the *highest* lid: Reinhard, at 223.5, and it is the one everybody agrees looks worst, because it spends its codes creeping toward a white it never reaches. So tonemapping is not the removal of clipping &mdash; it is the *choice of where to clip*, and the way past it is a **change of variable**. A real lens scatters, so a point brighter than white lands as a spike with wide skirts, and the skirts fall *below* the lid even when the source is far above it: the display cannot put 10,000 in a pixel's intensity, so it puts it in how many pixels are lit. That is a prediction with an exponent rather than a metaphor &mdash; if the tail falls as r&#8315;&sup2; then the glow's **area** is linear in luminance &mdash; and over three decades it holds to within **8.6%**. The pyramid then turns out to be not merely a cheap approximation to a wide Gaussian but a *better shape* than one, because a sum of Gaussians whose widths double has a power-law envelope: measured slope **&minus;2.01**, and over one octave the pyramid falls **6.0&times;** where a single Gaussian falls **403&times;**. Both filters are derived rather than chosen &mdash; one bilinear tap placed at the shared corner *is* the 2&times;2 box average, and a box convolved with a box *is* the 1-2-1 tent &mdash; and the soft knee follows from three continuity conditions, with the flicker it cures living in the *derivative* rather than the value. It ends on the two questions `gpu_post.hpp` deferred in its own shipped words: **who owns the intermediates** (a pass that knows its own lifetimes owns them; the stack owns only what crosses between stages) and **what makes that answer stop scaling** &mdash; stated plainly, with eleven render passes for one effect as the number Module 6's frame graph lesson now has to justify itself against, and (6.14) **antialiasing, both kinds** &mdash; which begins by separating two problems that share a name. Geometric aliasing undersamples <em>coverage</em>, a step function whose spectrum has energy at every frequency, so <em>no sample rate resolves it</em>: supersampling a checker above Nyquist drives the per-pixel error from 0.5000 to 0.0231 and never recovers the checker, because it is not representable on the grid at any factor. Shading aliasing undersamples the <em>lighting</em>, and that one can be located exactly, because the GGX lobe has a closed form &mdash; solve the NDF for its half-maximum and <code>sin t = &alpha;&radic;((&radic;2&minus;1)/(1&minus;&alpha;&sup2;))</code>, three lines, exact at every roughness and agreeing with a bisection of the real NDF to <strong>1.6&times;10&#8315;&#8312;</strong>, with a coefficient of 0.6436 that shows the familiar &ldquo;about &alpha; wide&rdquo; to be <strong>55%</strong> too big. Set against how far a normal turns across one pixel, the crossover is a number: <strong>roughness 0.2468</strong> on a 40-pixel sphere, which puts the demo&rsquo;s 0.49 safely above and every polished metal from 6.12 below. MSAA cannot reach that half <em>by construction</em> &mdash; it multisamples coverage and shades once per primitive per pixel, the asymmetry that makes it affordable &mdash; and the measured gap against true supersampling reaches a factor of 300. The cure is to prefilter the distribution, and the measurement reframes the whole subject: it improves per-pixel <em>accuracy</em> by 2.4&times; and sometimes makes it worse, while improving <em>stability</em> by <strong>2,034&times;</strong>. <strong>Antialiasing does not make a pixel correct; it makes it stable</strong> &mdash; because the artefact was never a wrong value but a value that moves, and (6.15) **image-based lighting and a skybox in both renderers** &mdash; which retires the constant `ambient` the engine has carried since 3.6. Two things were wrong with it and only one was ever written down: it has <em>no direction</em>, so a face turned up and one turned down receive identical fill; and it has <em>no specular half at all</em>, because `base * ambient` passes through no BRDF and a metal has no `base` &mdash; a sentence shipped in `light.hpp` and `scene.frag.hlsl` since 6.4, naming this lesson by number as the fix. An environment map replaces it with radiance as a <em>function of direction</em>, and the same texture is the sky you see and the light you receive, so a reflection <em>cannot</em> disagree with its surroundings. The cube's geometry hides a correctness bug: a face is flat, so d&omega;&nbsp;=&nbsp;dA/r&sup3; and a corner texel is <strong>1/(3&radic;3)</strong> of a centre one &mdash; averaging with equal weights is 1.01% too bright, and <em>sixteen times the texels does not move it</em>, which is what makes it a bias rather than an error. Then two integrals, and only one is exact: Lambert's BRDF does not depend on the incoming direction, so it leaves the integral entirely, converges second-order to <strong>1.1&times;10&#8315;&#8309;</strong>, and reproduces 6.2's `albedo&nbsp;&times;&nbsp;ambient` end to end &mdash; the old term is a special case, not a casualty. The specular half does <em>not</em> factor and the split sum pretends it does, at a price measured against brute force and <em>decomposed</em> into what the bake lost and what the technique loses: 0.08% at roughness 0.10, under 5.8% head-on, <strong>29.0% dark</strong> at roughness 1 seen edge-on, and <strong>73.0%</strong> once the sky has a sun in it &mdash; an asymmetry that <em>is</em> the `n = v = r` assumption, and a conclusion not in the paper: the error depends on the environment, not only on the material. Meanwhile the whole BRDF half collapses to one 64&sup2; table serving every scene ever, because Schlick's Fresnel is linear in F0, and the NDF vanishes from the integrator entirely, cancelled against its own sampling density. And the roughness&rarr;mip mapping everybody writes with no argument attached turns out to be <em>derivable</em> from 6.14's lobe width &mdash; and to be right to within <strong>0.77 of a level</strong>, and (6.16) **frustum culling and instanced submission** &mdash; the engine finally acting on the counters `draw_stats` has kept honestly since 4.8. The GPU <em>does</em> reject what is off screen, but it rejects it in the <strong>clipper</strong>, downstream of the vertex shader, so a prop two kilometres behind the camera costs a full vertex dispatch, a pipeline bind, two uniform pushes and a draw call first. Six dot products stop that &mdash; and the interesting part is where the planes come from: the <em>rows</em> of the view-projection matrix, by the single observation that a clip coordinate is already a signed distance, so <code>x &ge; &minus;w</code> rearranges to <code>(row0 + row3) &middot; p &ge; 0</code>, which <em>is</em> a plane. No trigonometry, and &mdash; the actual reason &mdash; no second copy of the truth to drift from the matrix the renderer uses. The near plane is the one that is a convention: SDL_GPU clips <code>0 &le; z &le; w</code>, so it is <strong>row 2 alone</strong> where every OpenGL-derived article writes <code>row2 + row3</code>. The extraction is verified against facts needing no reference implementation &mdash; the eye is the <em>apex</em>, so its distance to all four side planes is exactly <strong>0.000000</strong> &mdash; and immediately against the fact that <em>four zeros are not enough</em>, because a reversed normal passes all four, which is the bug the first draft made. An honest digression chases the far plane being 1.4&times;10&#8315;&sup3; out of place: the obvious culprit is cancellation in <code>row3 &minus; row2</code>, and redoing it in <code>double</code> reproduces the <code>float</code> answer to seven digits, which <em>rules it out</em> &mdash; the error is upstream in <code>perspective()</code>, where <code>A + 1</code> with <code>A = &minus;1.003009</code> amplifies one ulp by <strong>332&times;</strong>. Then both directions in which a bounding test is conservative, including the corner case where a box passes all six half-space tests with a different corner each time: <strong>0.69% of kept boxes</strong> against <strong>zero</strong> false rejects, and that asymmetry is the entire licence for the technique. The measurement that matters is <em>not</em> the cull rate, which measures the scene: a sweep over object count reported &ldquo;cull wins&rdquo; six times and meant nothing, because both sides are O(n). The crossover is in the <strong>cull rate</strong>, predicted as <code>c/w</code> = <strong>0.2446%</strong> &mdash; one object in 409 &mdash; and then bracketed. The survivors become an instance buffer, and the second half is as honest: a batch key is <em>five</em> things, so this engine's own demo scene makes <strong>12 batches from 12 objects</strong>; the 112-byte matrix block does not shrink, it <em>changes road</em>, and the whole 720-byte saving is fifteen materials not pushed. <strong>Instancing saves submission, not bandwidth.</strong> Sixteen draw calls become one, the fragment shader is reused byte for byte, and the frame comes back <strong>bit-identical across 76,800 channels</strong> &mdash; an instrument that had to be <em>built</em>, because the golden is blind to this lesson and the page says so instead of taking the unchanged hash as a pass, and (6.17) **a lightweight frame graph** &mdash; because the engine can now record <strong>seventeen render passes</strong> in a frame and there is no single place where a frame happens: three types begin their own passes, two are handed one, and the rules keeping them in order live in <em>prose</em>, in three headers, checked by nothing. The move it rests on is refusing to let a name mean a texture &mdash; &ldquo;the bloom reads the HDR target&rdquo; does not identify a picture, since the image before the skybox and the image after it are both it &mdash; so a resource becomes a <em>variable with values over time</em>, each version with exactly one producer, which is <strong>single static assignment</strong> applied to render targets. From one statement per pass, four facts are then <em>derived</em> rather than maintained: the ordering edge, the load op, the <em>producer's</em> store op, and the lifetime. The load op is the case that stings, because 6.13 wrote a paragraph warning what happens when you get one wrong and described the symptom as looking &ldquo;like a tuning problem rather than a load op&rdquo;; here it is not a decision. Every derived op matches what the engine chose by hand across eight attachments &mdash; including 4.7's <code>DONT_CARE</code> on the scene depth and 6.8's <code>STORE</code> on the shadow map, argued out nine lessons apart and now both consequences of one rule. Culling is backward reachability from imported writes, so <strong>eleven bloom passes disappear</strong> because nothing reads them, with no flag anywhere. Then the honest part, which reframes the subject: the usual pitch for a frame graph is <em>memory aliasing</em>, and measured on this frame it saves <strong>zero</strong> &mdash; for two reasons that must be told apart, since SDL_GPU 3.4.12 has no placed resource or heap, <em>and</em> our frame is a <em>chain</em> in which almost nothing is dead while anything else is alive. Perfect aliasing would reach <strong>85.7%</strong>, an unreachable <strong>5.27&nbsp;MB</strong> at 1920&times;1080 which turns out to be exactly the bloom pyramid. A compile costs <strong>8.62&nbsp;&micro;s</strong> and <strong>zero heap allocations</strong>, measured by replacing the global <code>operator new</code>, which is the argument against <code>std::function</code> made with a number. Five silent mistakes become named compile errors, and the compiled frame is <strong>bit-identical across 262,144 channels</strong> &mdash; with a control reporting 196,608 differing on a bloom-less frame, because one lesson ago a golden was found that printed <code>identical=YES</code> when both its file reads failed, and (6.18) **text and a 2D overlay, on both renderers** &mdash; closing Module 6 with the observation that this engine can evaluate a microfacet BRDF, cascade a shadow map, prefilter an environment cube, bloom, tonemap, cull and deduce its own frame order, and cannot put a single character on the screen. Every number the module measured went to a terminal, so <strong>the picture and the measurement have never once been on the same surface</strong>. Fixing that is three problems and only one is about drawing. The first is <em>arithmetic</em>: pen, baseline, bearing, advance &mdash; and what to round, where the same rounding applied to two quantities has completely different consequences. Snapping a glyph's POSITION discards the fraction for display only, so the pen keeps it and the error is bounded at <strong>0.4765 px</strong> forever; rounding its ADVANCE discards it from the accumulator, so every error is added to the next &mdash; a random walk still <strong>4.32 px</strong> out at the end of one 45-character line. The second is <em>packing</em>: ninety-five glyphs on six shelves, 6.10's padding argument arriving at <em>magnification</em> (without it, <strong>47.3%</strong> of edge texels carry a neighbour's ink, one bilinear tap away), and an occupancy figure of 43.6% that looks like a verdict on the packer and is really a fact about the font, because its denominator is a power of two fixed before the packer ran &mdash; the honest number, over the rows it touched, is <strong>83.3%</strong>. The third is what the course has been building toward since 1.6: compositing a glyph is <code>over</code>, <code>over</code> is a lerp, and a lerp between light values must happen in linear light. Text is the worst case, because a 16 px glyph is mostly edge and the error is largest where coverage is <em>lowest</em> &mdash; a tenth-covered pixel emits <strong>10.3%</strong> of the light it should, so the tapers and the flanks of every stem very nearly vanish while the fully-covered interiors come out right. Over a whole string, light text on dark carries <strong>62.2%</strong> of the correct ink and dark text on light <strong>137.8%</strong>: the same error in opposite directions, which is why half the people who see it conclude the font is too spindly and half that it is too heavy, and neither suspects the compositor. Then the finding that fell out of putting two numbers side by side &mdash; an <code>_SRGB</code> coverage atlas, a <em>texture format</em> bug in a different file, produces <strong>62.1%</strong>, the same number to four significant figures, because both are <code>srgb_to_linear</code> applied to the coverage at different points in the pipeline. Two independent bugs, numerically indistinguishable on a dark background, separated by one test the lesson derives: invert the contrast, because a blend-space bug is directional and a coverage bug is not. The GPU half is measured rather than argued: the same draw at a plain UNORM target with a shader-side encode reproduces the deliberately-wrong CPU function on <strong>0 differing pixels</strong>, discharging a prediction 6.1 left in a comment. Where the overlay composites is settled with a number &mdash; white at linear 1.0 through the ACES fit is sRGB code <strong>232</strong>, not 255, and it moves with the exposure, so a HUD composited before the curve dims when the player walks into a dark room. The overlay is then declared as a frame-graph pass in <em>one word</em>, the first use of 6.17's API from outside &mdash; including the <code>keep</code> on an imported resource that had been written and never run &mdash; with the honest report that declaring the same pass <code>discard_write</code> compiles happily and erases the frame under the text: <strong>a graph relocates a dataflow claim, it does not verify it</strong>. 98 checks; the same batch composited by the software rasterizer and by SDL_GPU agreeing on <strong>every pixel to within one sRGB code</strong>, with a control reporting 934 differing so the agreement means something; a steady-state frame of text that allocates <strong>nothing</strong>; and <code>hello_cube</code> &mdash; two hundred lines, no GPU device &mdash; finally able to say what it is doing. Then **7.7 — sampling and blending**, where the pose finally comes from *data*: a clip is a function from time to pose, and because it does not <em>store</em> poses (3.6 MB for thirty seconds of one character) every decision in the lesson falls out of the substitution. The per-channel keyframe layout arrives with the number the argument does not predict — <strong>a naive bake is 30% BIGGER than a pose array</strong>, because every key carries its own time — and the point that the layout is not the saving but what <em>makes</em> the saving possible: <strong>53 of 69 channels</strong> on a 23-joint walk carry nothing, for a final 7.7&times;. Sampling is a bracket search that playback's coherence lets you skip, 2.74&times; to 10.34&times; faster than a binary one; the three interpolation rules are decided one per <em>field</em>, including the scale question 7.5 left open, settled by the arithmetic-minus-geometric mean gap, by <code>ln(0) = &minus;&infin;</code> and by glTF's <code>LINEAR</code> mode; and looping turns out to have two traps, a duration that must be <em>authored</em> (one frame short is <strong>5.82&deg;</strong> of tick per cycle) and a <code>std::fmod</code> that takes the sign of the dividend and is <em>not constant time</em>. The finding the lesson is built around: <strong>a cross-fade is not 7.6's weighted sum</strong>. Blend the poses and every bone keeps its length to <strong>2.980e&minus;07</strong>; blend the composed matrices — identical inputs, one step later — and the limb shortens by <code>&Sigma; cos((k&minus;1)&delta;/2)</code>, matched to <strong>4.768e&minus;07</strong>, with the <em>accumulated</em> angle in place of the per-joint one so the hips are untouched and the hands and feet are ruined. Two real renders, <strong>5.00000 against 4.65020</strong>. And (7.8) <strong>audio</strong> closes the module with the first subsystem whose output you <em>cannot look at</em> &mdash; which changes what the work is, because a bug you cannot see has to be measured, on a thread you do not own, against a deadline that does not negotiate. The arithmetic is the simplest in the course and everything difficult follows from one line of it: <strong>mixing is addition</strong>. Sum sixteen uncorrelated voices and the level grows as <strong>&radic;N, not N</strong> &mdash; measured at exactly 0.577&middot;&radic;N, with a control mixing the <em>same</em> voice N times that lands on N exactly &mdash; so the obvious <code>1/N</code> headroom spends <strong>12 dB</strong> it did not have to; but the <em>peak</em> obeys neither law and keeps growing the longer you listen (6.98&times; at ten milliseconds, <strong>10.46&times; at eight seconds</strong>), which makes headroom a bet rather than a bound. Pan with the first law anybody writes and a sound crossing the image ducks <strong>3.01 dB</strong> in the middle, because two speakers add in <em>power</em>; attenuate with <code>1/d&sup2;</code> &mdash; the right law for the wrong quantity &mdash; and everything falls off at <strong>&minus;12 dB per doubling instead of &minus;6</strong>, because a sample is a pressure and pressure is the square root of intensity. Then 7.7's reconstruction rule arriving where nobody expected it: <strong>the gain is lossy too</strong>, sampled at 60 Hz and reconstructed at 48 kHz, and a zero-order hold injects <strong>0.1007 in one sample</strong> &mdash; 7.7&times; the largest step the waveform itself ever takes &mdash; of which only <strong>1.2%</strong> sits at the tone's own frequency, so what you hear is sixty broadband impulses a second. Sixty-four voices cost <strong>29.76 &micro;s of a 10,667 &micro;s deadline</strong> and one log line costs 1.02 &micro;s and is unbounded, which is why the audio thread counts instead of logging &mdash; and a dropout counter that reported <strong>28 of 58 buffers starved</strong> on a perfectly healthy run turned out to be measuring SDL3's pull model working correctly. Nine measured sections, twelve controls, and <strong>no audio device open</strong> for any of them. Start at
[`docs/index.html`](docs/index.html).


**6.17b (inserted after 6.17; written 2026-09-28, after 8.13).** The engine has **lamps**. A
`local_light` is a point or a spot whose `intensity` is the irradiance at one metre — so a lamp of
intensity π at 1 m renders white at exactly 1.0, the engine's sun — falling off with the inverse
square (Frostbite's 1 cm floor), forced to zero at its range by Karis's squared window, and, for a
spot, masked by a cone ramped in cosine. Both renderers draw them through one BRDF lifted out of
`shade()` without moving the golden. Each lamp can cast a shadow: a perspective map for a spot,
six MIRRORED cameras into a depth cube array for a point, with a bias carried through the depth
curve and an axial slope (sin α cos φ / cos θ) that 6.8's tan θ is the on-axis case of. The software
rasterizer gains guard-band clipping, fixing a Module 3 clamp that moved near-clipped vertices. The
GPU reads the lamps from its first fragment storage buffer; the frame graph schedules the shadow
passes, or caches last frame's maps. `verify_617b`: 46 checks (§K, the sun's reach, and §L, one sun
map with no cascades, added by the fixes after the lesson).

**Fixes after 6.17b (2026-09-28, four commits).** The 6.8, 6.9 and 6.16 harnesses build at HEAD
again and 6.5's size checks state today's sizes; 6.8's fallback shadow texture is a one-layer array,
the type its slot declares (Metal's validation layer had flagged it on every draw); and the sun's GPU
shadow bias uses `gpu_pcf_reach_texels`, `(r + 1)·√2` — with one PCF tap the old reach left 27–36% of
a bare ground as acne on the GPU.

**Three more, found while making those (2026-09-28, three commits).** A single sun shadow map drawn
without cascades (how `sandbox --gpu` draws) had shown no shadow at all since 6.9 — the fallback
cascade block held a 1 m texel — and now matches the cascaded picture exactly; and the frame graph
can pool a one-layer depth ARRAY (`fg_texture_desc::array`) and judges reuse by what each pooled
texture really is; and a spot light wider than 80° is shadowed through a cube, as a point light,
instead of a map that stopped at 80° and left the ring beyond it unshadowed.

**6.18b (inserted after 6.18; written 2026-09-29, after 8.13).** The engine can **compute**. A
`gpu_compute_pipeline` loads a kernel and its reflected thread counts; a `particle` is three 16-byte
rows, because two shader compilers pad anything else two ways; and a fountain of sparks is created,
stepped, counted and drawn on the GPU — each per-step constant computed once on the CPU into a
144-byte uniform block, each random number a PCG hash of the particle's serial, the living listed
with an atomic and drawn with **one indirect draw whose count the CPU never reads**. `particles.hpp`
is the specification and the kernels mirror it: integers agree exactly, positions within 1.67 µm
over ten seconds. At a million sparks the CPU path costs 10.6 ms a frame (3.8 stepping, 6.9
uploading) against 0.39 ms on the GPU. The frame graph learns buffers and compute passes and derives
each buffer's `cycle` flag, which the lesson measured breaking a pool two different ways on Metal
when set wrong. `blend_add`'s comment no longer calls float addition associative. Module 6 is
complete again, and has its project tree. `verify_618b`: 71 checks.

**7.7b (inserted after 7.7; written 2026-09-30, after 8.13).** The engine can **play a character it
did not build**. A mannequin authored in Blender and written by Blender's own glTF exporter
(`scratch/make_mannequin.py`, `assets/mannequin.glb`) is imported by `anim::import_rig` into 7.6's
skeleton and skinned meshes and 7.7's clips. The parser now describes every node, skin, influence
set and animation; the importer carries the non-joint nodes above the joints into the skeleton,
sorts it parent-first without moving an already-ordered skin, takes the file's inverse binds as data
(identity when absent), keeps four influences through three index spaces, reads rotations x, y, z,
w through one function, and converts LINEAR (slerp), STEP and CUBICSPLINE samplers into lerp/nlerp
keys to a tenth of the reducer's tolerance, measured at seven probes — never the midpoint, where
nlerp and slerp agree. The character plays within 39.5 µm of an independent double-precision
evaluation of the specification. Three of 7.6's checks are corrected (an out-of-order joint becomes a
root, not a one-frame lag; a non-uniform-scale test that flagged Blender's float noise; a weight
tolerance the specification forbids), and 6.6's "a glTF model presents its back" is corrected — it
faces the camera. Module 7 is complete again. `verify_77b`: 36 checks.

**9.14 (written 2026-12-28).** The course is complete, and the engine is 1.0.0.
[9.14](docs/lessons/09-14-capstone.html) is a game on the public API: `./build/demos/lamplighter` (WASD, Shift, Space, the mouse, R;
`--bot` plays by itself). `engine/scene/physics_scene.hpp` puts physics into a level with two words, `solid` and `falling`;
`engine/scene/figure.hpp` dresses an entity in an animated model, and `world` uses it. A key that goes down and up between two
frames is no longer lost.

**9.13 (written 2026-12-28).** The API can be looked up.
[9.13](docs/lessons/09-13-documentation.html) adds [docs/api/](docs/api/index.html), a page for each public header made from its
comments, and [docs/guide.html](docs/guide.html), a first game in six steps (`demos/first_game`). After a change to a public
header run `python3 tools/apidoc.py`; `ctest` and CI check it. The navigation at the top of every lesson is readable again.

**9.12 (written 2026-12-28).** Packages, and Direct3D 12.
[9.12](docs/lessons/09-12-packaging.html) makes archives for other people: configure with `-DENGINE_SHIP=ON` and build
`package_world`. `tests/package.py` tries the archive. A program outside its build directory writes `log.txt` into the user's own
directory for it and shows an error in a window. **Fixed:** the renderer did not start on Direct3D 12 (the bloom shaders); a
log file was empty after a crash; `world --shot` needs no screen. New options: `ENGINE_SHIP`, `ENGINE_PREBUILT_SHADERS`.

**9.11 (written 2026-12-28).** Handles.
[9.11](docs/lessons/09-11-gizmos.html) lets you click on things in the picture and pull at them. `engine/ui/gizmo.hpp` and
`pick.hpp` know no window; `world_hands.hpp` joins them with the editor. `world_renderer::draw` takes a `debug_lines` and draws
it on the card, as wide as you like, with the new `shaders/lines.*`: run the build with shadercross, or take the shaders from it.
`debug_lines` has `ellipse` and `pen`.

**9.10 (written 2026-12-28).** The editor.
[9.10](docs/lessons/09-10-editor.html) puts an editor into `demos/world` (F1, or `--edit`): a tree, an inspector for every
described component, undo and redo, duplicate, copy and paste as text, play, stop, save. `engine/ui/edit_session.hpp` is the
logic and `engine/ui/world_editor.hpp` the panels; any program with a registry can use them. `debug_ui` draws with SDL_GPU as
well. `write_scene` can write one entity with everything below it.

**9.9 (written 2026-12-28).** Change it while it runs.
[9.9](docs/lessons/09-09-hot-reloading.html) adds `live_reload`: a program in its build tree notices when a scene, a model, a
picture or a shader is saved, and has it a quarter of a second later (a shader: about a second, with the compiler). Mistakes
are written on the screen and the old version stays. `asset_store::reload` keeps handles; `world_renderer::reload_shaders`
swaps all shaders or none. Programs in a build tree now read `assets/` from the source and not from the copy.

**9.8 (written 2026-12-28).** Worlds in files.
[9.8](docs/lessons/09-08-scene-format.html) adds `write_scene`, `read_scene`, `save_scene` and `load_scene`: a registry as a
text file, `assets/world.scene`, that people can edit and git can compare. Components are described once as data
(`component_types`), a game's own as well. `demos/world` reads its courtyard from the file (`--scene`, `--save`). Fixed:
asking the asset store for a model a second time lost its places and materials; the engine's warnings were never shown;
an edited asset was not copied by the build; a full disk went unnoticed when saving.

**9.7 (written 2026-12-28).** Memory of our own.
[9.7](docs/lessons/09-07-allocators.html) adds `engine/core/arena.hpp` (memory that is given back all at once, with scopes and
an allocator for the standard containers) and `block_pool.hpp` (many things of one kind). `job_system::submit` takes any lambda
that captures up to 64 bytes and asks the heap for nothing; a larger one does not compile. `batch_instances` can be lent
scratch memory. In a build with AddressSanitizer using memory that an arena has taken back stops the program.

**9.6 (written 2026-12-28).** Looking inside a frame.
[9.6](docs/lessons/09-06-profiling.html) adds `--timeline FILE` to every program: open the file at https://ui.perfetto.dev and see
what each thread did when. `ENGINE_ZONE("name")` puts your own code into it. `world --passes` says what each pass costs the
graphics card, `--many N` adds N pebbles and `--shadow-size N` changes the sun's shadow maps. The software renderer draws a sixth
faster and no longer runs at two speeds: denormal numbers are off, on every thread. Shadow casters are drawn by the
mesh, so a crowd of four thousand takes half the time. `gltf_view` saves a millisecond a frame.

**9.5 (written 2026-12-28).** Module 6 in one frame, on the graphics card.
[9.5](docs/lessons/09-05-renderer-assembled.html) adds `engine::world_renderer`: `create(window())`, `set_sky`, and
`draw(world, assets, settings)` once a frame. The new demo `world` uses it: drag to look round, the wheel to come closer,
`--without sky,shadows,lamps,glass,sparks,bloom,aa,culling,instancing` to take things away, `--graph` for the list of
passes, `--shot FILE` for a picture without a window (`SDL_VIDEODRIVER=offscreen` on a machine without a display), `--bench N`.
`spawn_model` puts a loaded model into a registry, and `local_light::clear` lets a lamp shine out of its lantern.
**Fixed:** `gpu_texture::create_cube` uploaded the last face six times. `ctest -L gpu` runs the renderer's tests.

**9.4 (written 2026-12-28).** The software renderer on every processor.
[9.4](docs/lessons/09-04-job-system.html) adds `engine/core/jobs.hpp`. `draw_triangles`, `bake_environment`, the bloom
passes and `resolve` take an optional `job_system*` and give the same bits with it. `fill_style` has `first_row` and
`last_row`. `gltf_view` draws on all threads by default: `--threads 1` for one, `--show-threads` to see who drew what,
`--bench N` for the time of each stage. The lantern's frame is 2.7 times faster on four threads.

**9.3 (written 2026-12-28).** The mixer without a lock.
[9.3](docs/lessons/09-03-multithreading.html) gives the audio thread and the main thread a queue
(`engine/core/spsc_queue.hpp`) instead of a mutex. For callers: everything but `mix_into` belongs to the thread that
opened the mixer, which a debug build asserts; a stopped voice counts as live until the next buffer; and
`mixer_report::commands_refused` is new. `demos/races` shows what two threads do to each other on your processor. ECS
component ids are assigned atomically.

**9.2 (written 2026-12-28).** The engine has tests.
[9.2](docs/lessons/09-02-testing-strategy.html) adds 76 unit tests and twelve golden pictures to `ctest`, and
`tests/mutate.py`, which plants fifty bugs to see whether the tests notice. They found four things to fix. On Windows no program
started unless `SDL3.dll` was copied by hand; the build does it now. On ARM
machines, Macs included, one ray in twenty-four aimed at the edge between two triangles passed between them; the whole
program is now built with `-ffp-contract=off`. `batch_instances` drew everything when nothing was visible: an empty list
now means none, and calling it without a list means all. And the character controller lost a line that did nothing.

**9.1 (written 2026-12-28).** The build keeps the rules the documents only stated.
[9.1](docs/lessons/09-01-hardening-the-build.html) switches exceptions and RTTI off in everything of ours, turns on
ten more warnings and makes them errors in CI (`-DENGINE_WERROR=ON`), has the standard library check every index
outside `Release`, and adds `tests/`, whose first six programs must not compile or must not finish:
`ctest --test-dir build --output-on-failure`. `git clang-format` formats what you changed and nothing else.

**6.19 (written 2026-12-28, after 8.14).** A downloaded model looks the way its author made it.
[6.19](docs/lessons/06-19-rest-of-a-material.html) reads the rest of a glTF material on both renderers:
images inside a `.glb` or a `data:` URI, metallic-roughness, occlusion and emissive maps, the base colour
factor and the normal scale, `KHR_materials_emissive_strength`, and the whole of a sampler. A primitive over
65,536 vertices is cut into pieces instead of refused, and a mesh with no normals and more than 21,845
triangles no longer draws as confetti, which it had since 6.6. `gltf_view --model lantern.glb --env --hdr
--bloom` shows a lantern baked in Blender; `--without mr|occlusion|emissive|normal|factors` takes one thing
away. **Module 6 is complete.**

**8.14 (written 2026-12-28).** The engine can be **asked**, and the level can be **triangles**. A ray, a
swept shape or a volume, against every body through 8.8's grid and every triangle of a mesh through a tree:
[8.14](docs/lessons/08-14-scene-queries.html) moves 8.13's sweep out of the character and gives it to
everybody, and the character's cost stops depending on the size of the scene (1,355 µs a move past 10,000
boxes, now 3.6). A ray–triangle test that shares its shear between neighbours lets nothing through a closed
mesh; contact normals on a mesh are clamped to the wedge their neighbours allow, so crates no longer trip on
the seams of a flat floor. `demos/queries` walks a courtyard modelled in Blender
(`--scene 1 --auto`; [B] cuts the camera's boom, [L] a fan of rays, the mouse picks and shoves), draws it with
one ray per pixel (`--scene 2`, [H] what each ray cost), and pushes twelve crates over seams
(`--scene 3`). **Module 8 is complete.**

**The December 2026 review (2026-12-28, no lesson).** The course ran on Linux, on Vulkan and through
DXC for the first time, and eleven defects came out of it, each fixed in its own commit. The scene,
tonemap and overlay shaders compile with DXC. `sandbox` and `particles` exit cleanly on Vulkan. The
device is offered only the shader formats that were built. 4.4's triangle declares the depth target of
the pass it draws in. `mixer::play_spatial` cannot be heard at the wrong gain. `load_gltf` finds a file
named without a directory, refuses, by name, a required extension it does not implement
(`gltf_status::unsupported_extension`), and bounds every count it allocates from. `save_obj` keeps
near-coincident vertices apart, and `parse_obj` steps over a byte-order mark. Headless runs keep
simulated time, so `--shot --t 10` no longer takes ten seconds. CI runs the programs: a `gpu` job on a
software Vulkan device with validation, and a `sanitize` job. Every page of the course has search
(<kbd>/</kbd> or <kbd>Ctrl</kbd>/<kbd>Cmd</kbd>+<kbd>K</kbd>). `verify_review`: 16 checks.

---

## The demo tour

The code is the state of the engine as of the most recently published lesson (see
[STATE.md](STATE.md)). Since **Lesson 5.1** it is split in two: `engine/` is a static library
whose public headers live under `engine/include/engine/`, and `demos/` holds the programs built
on it. Running the sandbox demo gives you **Module 3's scene, drawn by the GPU** — and, on
<kbd>V</kbd>, the same frame drawn by the software rasterizer *beside it*, from one scene
description:

```sh
./build/demos/sandbox                  # macOS / Linux
.\build\demos\Debug\sandbox.exe        # Windows
```

> **Renamed in Lesson 5.1.** This was `build/engine` through Module 4. That name now belongs to
> the library — to the thing the demo links — which was exactly the confusion the old name was
> papering over. Anything in Modules 0–4 that says `./build/engine` means
> `./build/demos/sandbox`.

**The sandbox has five modes**, and Lesson 4.8 inverted the default that Lesson 4.2 set up:

| command | what runs |
|---|---|
| `sandbox` | Module 3's scene on the GPU (Lesson 4.8) |
| `sandbox --software` | the CPU renderer, its HUD, and four demos on <kbd>Tab</kbd> |
| `sandbox --probe` | the instrument Lessons 4.2–4.7 were built on |
| `sandbox --gpu` | an alias for `--probe`, kept because six lessons tell you to type it |
| `sandbox --shot FILE` | seven pinned frames to a PPM, **no window and no display** — Lesson 5.1's characterization test, made genuinely headless in 5.2 |

There are three more executables, and each is an acceptance test for a boundary rather than a
demo of anything:

```sh
./build/demos/hello_cube                  # a lit cube, spinning
./build/demos/hello_cube --shot cube.ppm  # one frame, no window, no display

./build/demos/pong                        # Lesson 1.8's game, at last a program

./build/demos/collector                   # Lesson 5.12's game: drive, collect twelve orbs
./build/demos/collector --gizmos --shot arena.ppm   # one deterministic frame, with the gizmos
./build/demos/collector --no-boom         # the camera inheriting the rover's roll

./build/demos/gimbal                      # Lesson 7.1: three rings and a number
./build/demos/gimbal --pose 0 89 20       # one degree from gimbal lock
./build/demos/gimbal --shot rig.ppm --pose 0 90 20   # headless, deterministic

# Lesson 7.4 — the two things an algebra shows that a matrix cannot
./build/demos/gimbal --commute 90 --shot out.ppm   # both orders: 120 deg apart
./build/demos/gimbal --cover 360 --shot out.ppm    # home, with q at -1

./build/demos/gltf_view                   # shapes.glb, orbiting
./build/demos/gltf_view --model cube.gltf # the textured cube
./build/demos/gltf_view --pose 1.7 --shot out.ppm

# Lesson 6.7 — the comparison that is the whole lesson
./build/demos/gltf_view --model torus.obj --bumps 0   # flat
./build/demos/gltf_view --model torus.obj             # normal-mapped
./build/demos/gltf_view --lights                       # 6.17b: a warm bulb and a cool spot, shadowed
./build/demos/gltf_view --lights --lamp-shadows 0      # the same light, no occlusion

# Lesson 6.8 — shadows, and the artefact FIRST
./build/demos/gltf_view --model torus.obj --bias none --pcf 0          # shadow acne
./build/demos/gltf_view --model torus.obj --bias slope-scaled --pcf 0  # the derived fix
./build/demos/gltf_view --model torus.obj --pcf 2                      # a soft edge
./build/demos/gltf_view --model torus.obj --shadow 128                 # what resolution buys

# Lesson 6.18b — a simulation that never comes back to the CPU
./build/demos/particles                      # the fountain, on the GPU; [C] the CPU's turn
./build/demos/particles --cpu                # start with the CPU simulating and uploading
./build/demos/particles --count 262144       # a bigger pool (rounded up to a power of two)
./build/demos/particles --no-bloom           # the sparks' raw HDR light, no glow
./build/demos/particles --shot out.ppm       # one frame, no window, 2.5 s in
./build/demos/particles --log gpu=info       # then [G] prints the declared frame graph

# Lesson 7.7b — a character somebody else built
./build/demos/mannequin                      # the walk; [2] the wave, [Up]/[Down] cross-fade
./build/demos/mannequin --order-file         # joints in the node array's order: a pile
./build/demos/mannequin --xyzw --wide        # rotations read w-first: upside down, underground
./build/demos/mannequin --no-bind            # 7.6's classic bug, on a real character
./build/demos/mannequin --reduced            # 7.7's reducer on Blender's clips
```

`hello_cube` is the standing acceptance test for the public API: every symbol in it comes from a
header under `<engine/…>`, so **if a picture cannot be made from outside the library, the library
does not have an API.**

`collector` is **Lesson 5.12's** checkpoint: a small game built against the public API and nothing else, and the only program here whose requirements were not chosen to flatter the engine. Its `--shot` mode runs 240 deterministic simulation steps before drawing and prints four numbers derived from them, which makes it a characterization test for the ECS, the hierarchy and the pools — better than the golden image for anything they touch.

`gimbal` is **Lesson 7.1's** instrument and has become **Module 7's**, which is why it is still the smallest program here rather than the fourth demo in a row: one aircraft, three hoops, and a live readout of `|det J|` — the determinant of the map from knob rates to angular velocity, which is `cos(pitch)` and which goes to zero at gimbal lock. Hold <kbd>E</kbd> to drive yaw and roll together (the weakest combination), climb toward pitch 90°, and watch the knobs keep turning while the aircraft stops. Press <kbd>T</kbd> first and the nose leaves a trail, so the stopping is a mark on the screen rather than something you have to notice. **7.2** added <kbd>A</kbd> (pose the craft by the *single* turn Euler's theorem promises, and print how far that disagrees with the three-knob route — it never exceeds a few millionths of a degree) and <kbd>B</kbd> (two ghost craft travelling from the same start to the same end, one lerping three angles and one turning steadily about one axis; **watch what stays still**). **7.4** added the two things an *algebra* can show that a matrix cannot. <kbd>C</kbd> performs the same two turns in both orders and draws both journeys, which form a quadrilateral that **fails to close** — at 90° each the two orders end **120.0000° apart**, printed three ways that share no code. <kbd>D</kbd> turns the craft through two full revolutions beside a dial that goes round **once**: at 360° the readout says the craft is `0.000 deg` from where it started and the quaternion is `(-1, 0, 0, 0)`, which is the double cover with a number attached.

`gltf_view` is **Lesson 6.6's** acceptance test for the *asset system*, and it is `hello_cube`'s
successor in one specific sense: that program proved a picture could be made from outside the
library, and this one proves a file can be *loaded* from outside it — one call to
`asset_store::load_model` and a loop turning handles into `scene_object`s, with no path assembly,
no parser, no cache and no lifetime rule anywhere in it.

Start with `--model cube.gltf`, because one image asserts three things: the uv grid's arrow points
**up** (so `v` was not flipped — a checkerboard could not have told you), there is an image at all
(so the `.gltf`'s `"uri"` resolved against the store's own search path and survived the RGBA→ARGB
channel shuffle), and the highlight has the file's shape (`roughnessFactor: 0.4`, untouched).
Nothing in the demo types a colour.

Then `shapes.glb`, where the metals are nearly black except where they clip to white — which is
not a bug and not the importer. A conductor has no diffuse lobe, so a metal with nothing to reflect
but one directional light has exactly two states, and the bright one is **64× displayable white**
at roughness 0.25. That number is the quantitative case for image-based lighting (6.12) and a
tonemapper (6.10); `--pose` exists so you can sweep past the highlight and watch.

`pong` is **Lesson 5.2's** acceptance test for the *application* layer. Until that lesson it was a
branch of `sandbox`'s five-way <kbd>Tab</kbd> switch, for one reason: a demo needs a loop to exist
in, and there was exactly one loop in the repository. It is now 87 lines of code with no `main`,
no `SDL_Init`, no window handling and no loop — five overrides on `engine::app`, which is built on
SDL3's main callbacks.

> **Two arrangements, both supported.** `engine::platform` owns SDL's lifecycle and leaves the
> loop to you (`sandbox` uses it, deliberately). `engine::app` owns the loop and calls you
> (`hello_cube` and `pong`). `app` is implemented **on** `platform`, never beside it — a harness
> renders six frames down each path and compares the framebuffers byte for byte. Across the three
> demos, **48 SDL lifecycle calls became 3**.

### The engine is quiet; your program is not

Since **Lesson 5.3** the engine logs on its own categories (`core`, `platform`, `gfx`, `gpu`,
`asset`) at six levels, and SDL's own default table (`app=info, …, *=error`) means all five are
silent unless something actually failed. A demo's `SDL_Log` is `APPLICATION` at `info`, so it
still prints. `--log` works on **every** program built on the engine, because `platform::start`
reads it before doing anything else:

```sh
./build/demos/pong                     # one line: the demo's own
./build/demos/pong --log platform=info # …plus the engine's start-up facts
./build/demos/sandbox --log gpu=debug  # everything the GPU layer says, nothing else
./build/demos/sandbox --log '*=quiet'  # silence the engine; the demo still talks
```

A bad spec is rejected with a message and **nothing is applied** — the parser validates the whole
string before touching a single level.

### Nothing holds a borrowed pointer to a resource

Since **Lesson 5.4** geometry is owned by an `engine::mesh_pool` and referred to by an
`engine::mesh_handle` — one 32-bit word, 20 bits of index and 12 of generation. Freeing a slot
bumps its generation, so a reference to something that has been unloaded *fails a lookup*
instead of reading whatever moved into the memory:

```cpp
engine::mesh_pool meshes;
const engine::mesh_handle h = meshes.insert(engine::to_mesh_data(engine::cube_mesh()));

if (const engine::mesh_data* m = meshes.get(h)) { draw(m->view()); }   // resolves
meshes.remove(h);
assert(meshes.get(h) == nullptr);                                     // and now it does not
```

The storage underneath is dense and packed, so the pool relocates freely — inserting may
reallocate everything and removing moves a *surviving* item into the hole — and handles survive
all of it. The rule for users is one line: **resolve late, use immediately, never store**; the
`T*` that `get()` returns is valid until the next `insert` or `remove` and no longer.

### Assets are named, loaded once, and explicitly unloaded

Since **Lesson 5.5** an `engine::asset_store` owns everything loaded, generated or derived, and
finds it by name through an ordered `engine::search_path`:

```cpp
engine::asset_store assets;                       // roots: <exe>/assets by default
assets.paths().prepend_root("mods/dragon_pack");  // …and this one wins

const engine::mesh_load a = assets.load_mesh("torus.obj");   // reads the file
const engine::mesh_load b = assets.load_mesh("torus.obj");   // b.cached == true
assert(a.handle == b.handle);                                // …and the same handle

assets.unload_mesh(a.handle);                     // and now neither resolves
```

**A name is not a path.** `"torus.obj"` is stable and is what a scene file records; the absolute
path is where that name resolved today, under these roots. Order is the feature — put a
directory in front and everything in it shadows the shipped asset of the same name, which is
how mods, localisation packs, live editing and test fixtures all work.

**There is no reference counting**, deliberately: a count would cost a handle every property that
made it worth having. Unloading is explicit, and it is safe to get wrong because staleness is
detectable — forgetting leaks (find it with `live_count()`), unloading early gives a null handle
and a bump in `collect_stats::unresolved`. The one exception is **derived assets** —
`with_normals` output, a mipmap chain, a GPU upload — which are owned by their source and
released with it, transitively.

Press <kbd>Bksp</kbd> in `sandbox --software` to free the current model out from under the scene
that is still drawing it. Exactly one object disappears, and the HUD says so.

### An entity is an id; components are filed under it

Since **Lesson 5.8** the engine has an ECS, and it is a sparse set — chosen in Lesson 5.7 by
measurement rather than taste. An `engine::ecs::entity` is one 32-bit word with the same 20/12
split as a resource handle, minted by **one** allocator and honoured by **every** component pool:

```cpp
struct velocity { engine::vec3 linear; };          // a component is a plain struct

engine::ecs::registry world;

const engine::ecs::entity e = world.create();
world.add<engine::transform>(e, {.position = {0.0f, 1.0f, 0.0f}});
world.add<velocity>(e, {{0.0f, 0.0f, -3.0f}});

// a system is a free function running one query; h is the fixed step
world.view<engine::transform, velocity>().each([h](engine::transform& t, const velocity& v) {
    t.position = t.position + v.linear * h;
});

world.destroy(e);                                  // …and every pool forgets it
```

**That one id opening several pools is the whole point**, and it is the one thing
`engine::pool<T>` could not offer: each of *its* pools mints its own keys, so a mesh handle
7 and a texture handle 7 have nothing to do with each other.

**A component is a plain struct** — no base class, no macro, no registration. `engine::transform`
was written in Lesson 2.8 by someone who had never heard of an ECS, and it is used as a component
unmodified. **A system is a free function**, because Lesson 5.6 measured virtual dispatch on an
iteration at 1.5–1.7× *at every world size*, four objects included.

**A view leads with the smallest pool.** One comparison in its constructor: over pools of 60, 30
and 12 it walks twelve candidates rather than sixty, for the same answers. The one rule it
imposes is the familiar one — *do not add or erase a component the view names while walking it*,
exactly as you would not erase from a `std::vector` inside a range-`for`. Collect, then act.

Run `ecs_swarm` to see what this buys at a scale where the performance argument does not apply:
154 entities, ten component types, and twenty-four of them invisible **because they have no
geometry component**, not because anything hid them. Press <kbd>M</kbd> to strip the material
from a third of the swarm and watch the HUD's lead pool change as the material pool becomes the
smallest one.

### A child's placement is relative to its parent, and the order is the hard part

Since **Lesson 5.9** an entity may carry a `parent`, and `engine::ecs::hierarchy` composes every
`world_transform` from it:

```cpp
engine::ecs::registry world;
engine::ecs::hierarchy tree;

const auto sun    = world.create();
const auto planet = world.create();
const auto moon   = world.create();
engine::ecs::add_hierarchy_components(world, sun,    {.position = {0, 0, 0}});
engine::ecs::add_hierarchy_components(world, planet, {.position = {10, 0, 0}});
engine::ecs::add_hierarchy_components(world, moon,   {.position = {0, 2, 0}});

engine::ecs::set_parent(world, planet, sun);     // refuses to create a cycle
engine::ecs::set_parent(world, moon,   planet);

tree.mark_topology_changed();
tree.rebuild_and_resolve(world);                 // the moon is now at (10, 2, 0)
```

**Nobody computed `(10, 2, 0)`.** It is not stored anywhere and no system produced it — it is
what two matrix multiplications happen to say. Move the sun and every world position under it
changes, with no code that says so.

**The maths was free; the order was the lesson.** A parent must be resolved before its children,
and a component pool hands entities back in *insertion* order — churn a 48-entity tree the way a
running game churns it and twelve of them sit ahead of their own parent. So `rebuild()` buckets
entities by **depth**, which is a topological sort (a parent's depth is always one less than its
child's), and `resolve()` walks the buckets. That was chosen by measurement over depth-first
recursion, which ran 3.34 → 13.55 ns/entity from depth 1 to 32 while level order ran 3.39 → 4.94.
It also means **a level is independent work**, which is Module 9's unit of parallelism arriving
for free.

`rebuild()` costs about one resolve, so it runs only when the *shape* changes; `resolve()` runs
every frame. An orphan becomes a root and is counted; a cycle is broken, counted and logged,
because a hang is not a recoverable failure. `destroy_subtree()` is there for callers who want
the other behaviour.

### The camera is an entity

```cpp
const auto cam = world.create();
engine::ecs::add_hierarchy_components(world, cam,
                                      engine::ecs::look_along(eye, target, {0, 1, 0}));
world.add<engine::ecs::camera>(cam, {});
engine::ecs::set_active_camera(world, cam);          // moves a tag; no pointer anywhere

engine::ecs::set_parent(world, cam, car);            // …and now it rides in the car
```

Three things fall out that nobody had to design: a camera can be **parented**, “which camera is
active” is a **component rather than a pointer** (so destroying it dangles nothing), and a camera
is **findable by a query**. Its view matrix is `rigid_inverse` of its resolved placement, which is
bit-for-bit Lesson 2.9's `look_at` — the same maths, finally spelled out in two steps because the
camera now *has* a placement to invert.

Run `ecs_swarm` and press <kbd>F</kbd>: the sun drifts and the entire system — ninety-six
planets, thirty-two moons, twenty-four invisible waypoints — follows it. Press <kbd>C</kbd> and
the camera parks on a planet and rides.

### Nothing names a key

Since **Lesson 5.10** gameplay code asks about *actions*, not scancodes:

```cpp
engine::action_map actions;

const engine::action_id jump  = actions.declare("jump");
const engine::action_id steer = actions.declare("steer");

actions.bind_key(jump, SDL_SCANCODE_SPACE);
actions.bind_mouse_button(jump, SDL_BUTTON_LEFT);   // same action, second device
actions.bind_key(steer, SDL_SCANCODE_A, -1.0f);     // …and an axis is two bindings
actions.bind_key(steer, SDL_SCANCODE_D, +1.0f);     //    with opposite scales

void on_input() override            // once per frame, before the simulation
{
    actions.update(in());
    if (actions.pressed(jump)) { /* a frame-scoped edge, safe here */ }
}

void on_fixed_step(float h) override            // zero or more times per frame
{
    if (actions.consume_pressed(jump)) { /* …and a queued one, safe HERE */ }
    turn(actions.value(steer) * h);             // a level; A and D cancel to 0
}
```

**One mechanism covers buttons and axes:** every binding contributes a signed float and an
action's value is the sum. Hold both halves of `steer` and you get exactly zero — a design with
separate button and axis kinds would have needed a documented rule for that case, and this one
does not, because −1 + 1 = 0.

### The engine can draw what it is thinking

**Lesson 5.11** split debug drawing into a queue anybody can fill and a backend that draws it:

```cpp
engine::debug_lines debug;                        // a value, not a global

// Queued from a system that has no framebuffer, no projector and no camera —
// which is the entire point, and was impossible before the split.
void hierarchy_debug_system(engine::ecs::registry& world, engine::debug_lines& out)
{
    world.view<engine::ecs::world_transform, engine::ecs::parent>().each(
        [&](const engine::ecs::world_transform& w, const engine::ecs::parent& p) {
            if (const auto* pw = world.get<engine::ecs::world_transform>(p.value))
            {
                out.line(engine::translation_of(w.matrix),
                         engine::translation_of(pw->matrix), 0xFF78BEFFu);
            }
        });
}

// …and once per frame, in the one place that knows where the camera is:
engine::draw_debug_lines(fb(), view, projector, debug);   // 2. FLUSH
debug.advance(time().dt());                               // 3. AGE — last, always
```

A queued line carries a lifetime, and that is not a convenience. **A collision normal exists for
one simulation step — 16.7 ms at 60 Hz — against the ~250 ms a person needs to notice anything**,
so a per-frame drawer can show you *state* and never *events*, and it is usually events you are
hunting.

Alongside it, Dear ImGui — taken through the **public** boundary where `stb_image` was hidden
entirely, because that one wraps a *concept* and this one is a *vocabulary*. The engine owns only
the lifecycle, in 182 lines, and refuses to start when there is no window, so a headless
`--shot` run behaves exactly as it did before the UI existed.

### Colour is a pipeline, with exactly two conversions

**Lesson 6.1** is the gamma lesson, and it opens Module 6 because every lighting result in that
module is wrong until the colour space is settled. Two integers carry the subject: **code 128
emits 0.2159 of white's light, not half, and half the light is code 188.**

The rule is not "convert carefully" — it is **convert twice, at the edges**, with light in
between, so that ordinary arithmetic is valid in the middle by construction rather than by anyone
remembering. Applying that rule as an *audit* — fifteen conversion sites, each given a job — found
a hole:

```
  swapchain format: B8G8R8A8_UNORM            # before: values here MEAN sRGB codes
  swapchain format: B8G8R8A8_UNORM_SRGB       # after
  composition     : SDR_LINEAR  (the hardware encodes sRGB)
```

SDL claims windows with a swapchain whose header says *"pixel values are in sRGB encoding"*, and
the fragment shader had been returning linear **light** into it since Module 4. Measured on real
downloaded pixels, linear 0.5 was stored as **128 where 188 was meant**. The error is a *ratio* —
**13× too dark in shadow, 1.1× near white** — which is exactly why four modules of looking at the
picture never found it, and why a pixel-by-pixel comparison in Lesson 4.8 sat on top of it and
reported 87% agreement: the harness had built its own `_SRGB` target and tested a configuration
the shipped program did not use.

### A BRDF is a ratio, and the π was in the wrong place

**Lesson 6.2** gives the shading equation units, and the exercise finds something. Before it,
`shade()` multiplied an albedo by a light and called the product "the light leaving the surface" —
a sentence with no unit anywhere in it, which makes "is this model energy-conserving?" a question
the code cannot even be asked.

With units, the equation separates into three claims that can each be checked alone:

```
L_o = ( f_diffuse + f_specular ) · E_perp · cos θ  +  albedo · L_ambient
      \_______ the surface ______/   \__ the light __/
```

A **BRDF** is radiance out over irradiance in, so its unit is **inverse steradians** — which is
why one may exceed 1 without inventing energy. A surface reflecting *all* the arriving light into
a 20° cone has a BRDF of **2.7210 sr⁻¹** against Lambert's 0.3183; a mirror's is unbounded. The
quantity actually capped at 1 is the *integral*.

And the π in `albedo/π` is **derived, not quoted**: every patch of the hemisphere projects onto
the plane below as its own size times cos θ, those shadows tile the unit disc exactly once, so the
cosine-weighted hemisphere measures π. A constant BRDF *k* therefore returns *k·π* of what
arrives; demanding that equal the albedo forces *k* = albedo/π and nothing else.

Which raises the question the lesson is really about — **if the π belongs in the BRDF, where has
it been?** Four lines of algebra answer it:

```
albedo · (key · intensity · n·l)  ==  (albedo/π) · E_perp · n·l
                    ⟹  intensity = E_perp / π
```

The engine's light scalar was never a free parameter. It was an irradiance with the Lambert
BRDF's own constant divided out of it, unlabelled, **since Lesson 3.6**. Moving it into the open
changes **154,240 of 342,225** floating-point results and **not one 8-bit code** — and the
reference render is byte-identical for the thirteenth lesson, which here is the *measurement*
rather than a survival: had the π been anywhere else, the picture could not have come back.

Two pieces of unexpected news. The ambient term, called "a fudge" since 3.6, turns out to be
**exactly right** for a uniform environment, because its own π cancels against the hemisphere it
is integrated over. And the highlight, run through the new hemisphere integrator, fails energy
conservation — but not in the expected way. The 1/π tames the raw lobe; what survives is that
diffuse and specular are **added with no coupling**, so a white surface with a white highlight
reflects **1.1386** of what hits it. That number is the door into Lesson 6.4's Fresnel term.

### A surface is a landscape of tiny mirrors, and that claim can be tested

**Lesson 6.3** throws out `shininess`. Not because it looks bad — because it is a number that
makes the highlight the right size and measures nothing: not comparable between models (3.7 fitted
Blinn against Phong at 4.38×), not measurable on any real material, not transferable between
renderers.

In its place, one sentence taken literally: **a surface is a landscape of microscopic *perfect*
mirrors.** Shading then collapses into a counting problem, because a facet reflects **l** to
**v** only if its own normal is **h** — so the highlight's shape is a *histogram of surface
slopes*, and roughness is that histogram's width. A profilometer can measure that.

And because a histogram is a **distribution**, it has to satisfy something:

```
∫ D(h) · cos θₕ · dω  =  1
```

which is the first equation in this shading arc with a right-hand side you can hold a model to.
Read backwards it says the microfacets' *projected areas* add up to the flat area they stand on,
so the cosine in it is not a convention.

That test then does the work. It shows **Blinn-Phong was a microfacet distribution all along**,
missing only its constant — and that this engine ships `1/π` where `(s+2)/2π` is required, wrong
by exactly **17× at the default shininess**, silently absorbed by every specular colour an artist
ever tuned. It prices GGX against Beckmann at **456× the tail** 45° off the peak. It explains
6.2's unexplained 5.36× view-angle swing as shadowing and masking — a *consequence* of the
landscape picture rather than a correction bolted on. And it measures the model's own remaining
error: single scattering returns **0.3069** at full roughness, **losing 69%** to the second
bounce it forgets, which is why rough metal renders dark in every engine that has not bought it
back.

Then the test finds a bug that has nothing to do with microfacets. The textbook GGX denominator,
`cos²θₕ(α²−1) + 1`, is a catastrophic cancellation in `float` and **loses 1.1% of the model's
energy at mirror roughness**. One line of algebra removes it — `(1−c)(1+c) + α²c²`, identical
arithmetic, and Sterbenz's lemma makes `1.0f - c` exact for `c ≥ 0.5`. A 450× improvement,
diagnosed in two runs by a rule worth keeping: **quadrature error shrinks when the grid refines;
arithmetic error does not.**

**Lesson 6.4** assembles, and it opens on 6.2's **1.1386** for the third lesson running — because
6.3 normalised the distribution and the number did not move, deliberately. **The fault is the plus
sign.** Diffuse and specular were *added*, so the same photon left the surface twice: once as
having bounced off it, once as having gone into it. Fresnel is the coupling, and the whole lesson
is one sentence — *F is what bounces off, so 1 − F is what goes in* — with the window at night as
its proof.

Then the line every renderer quotes and almost none derives. Put spherical coordinates on the
*fixed* direction and the `4(n·l)(n·v)` denominator falls out in four lines: a facet tilted by θ
turns the reflected ray by **2θ**, so `dω_out/dω_h = 2 sin2θ / sinθ = 4 cos θ = 4(v·h)`. Two
factors of two, one of them handing over the cosine as change. Measured against finite differences
on the sphere at **1.42 × 10⁻³** worst. And the reason the finished formula looks unmotivated
becomes visible: the `(v·h)` that would explain the 4 **cancelled**, against the facets' projected
area, because **h** bisects.

Fresnel gets the same treatment — the shape from physics first (every interface reflects
*everything* at grazing, which is why a window becomes a mirror when you look along it), then
`F0 = ((1−n)/(1+n))²`, so the 0.04 every renderer hard-codes turns out to be **window glass**.
Run backwards it becomes an **audit**, and the engine fails it: the demo's authored
`specular::colour` of 0.85 implies an index of refraction of **24.6**, where diamond is 2.42. It
was never a material — it was 6.3's 17× error wearing a parameter's clothes. Schlick is then
*measured* rather than praised: worst absolute error 0.0357, but worst **relative** error
**23.2%, at 55°** — in the middle of the range where surfaces are actually seen. It ships anyway,
on honest grounds: 23% of 0.04 is 0.019 of a reflectance, which is invisible.

The **metallic workflow arrives as a consequence** rather than a checkbox — a conductor absorbs
whatever crosses its interface, so it has no diffuse lobe and its colour has nowhere to live but
F0 — and the demo's teal slab, faked since 3.7 by hand-typing a matching highlight colour beside
its tint, becomes `metallic = 1` and can no longer disagree with itself.

Then the finding. The coupling the **glTF reference BRDF** ships, `1 − F(v·h)`, is exact at normal incidence and still reaches **1.3395** at grazing: it accounts
for the light that got *in* and says nothing about the light that fails to get *out*. The obvious
repair fixes the energy and **fails reciprocity** — 0.2623 one way against 0.2932 the other — and
a BRDF that is not symmetric in **l** and **v** is not a BRDF. That is what selects the
two-crossing form the engine ships, worst **0.9255**, never above 1.

And the reference render **breaks**, on purpose, after fourteen lessons: `905BF27E` → `E917C06C`,
2,400 pixels moved, **all darker** — which is the check that matters, since an energy-conserving
model replacing one that emitted light cannot brighten anything. But only three of seven frames
moved at all, and that was the *instrument's* fault: `shading::textured` is unlit, so the torus
chosen in 3.8 *because* it shows highlights was drawn unlit in the reference shot. So an eighth
frame is added — because **the moment to extend a characterization test is the moment it breaks
for another reason.** It is free at a re-baseline and costs a re-baseline at every other lesson.

**Lesson 6.5** starts from a number rather than a bug. 6.4 changed *one* surface parameter and had
to edit **forty-four call sites** across the engine, four demos and six harnesses — and that is not
a complaint about 6.4, it is what a missing type measures.

Three structs had independently grown the same hole, and two of them said so in their own comments.
The third is the one that settles it: **`ecs_swarm` is a demo**, restricted since Lesson 5.1 to the
engine's public headers, and in 5.7 it declared `struct material` itself because the engine offered
none. **When a consumer that cannot reach inside your library has to invent one of your types, the
type is missing** — not "would be nice"; missing.

The interesting part is not the struct. It is the question that decides what goes in it, and the
hardware settles it rather than taste: **can this be a number in a buffer?** If yes it is per-draw
data, pushed as a uniform, and two objects differing only in it draw back to back. If no it is
*pipeline state*, baked into a pipeline object, and two objects differing in it need two pipelines
and a sort between them — which is exactly what Lesson 4.8 already paid for. So `cull_mode` stays
out, and `verify_65` asserts the rule the bluntest way the language allows: `is_trivially_copyable`.

The texture reference becomes a **handle**, and the comment defending the old pointer is worth
reading — *"`textures` lives for the whole program, so there is nothing here that can dangle"* was
true, and was an argument about that demo rather than about the type. Sixty-four insertions later
the pool has moved from `0x928c03500` to `0x928c16000` and the handle does not care, because it
names a slot rather than an address; a *stale* one resolves to "no image" instead of freed memory,
which is the case a pointer cannot express at all. `bind_albedo` is the named step between them:
**a handle is how you store a reference, a pointer is how you use one, and the conversion happens
once per draw** — because per pixel is precisely where a bounds check is unaffordable.

Sharing is measured, not asserted: ninety-six ring drones over six tints is **3,456 bytes against
600**. And the better argument is not the bytes — with copies, "make the drones rougher" is a loop
over the registry; with handles it is one write. Note the rule that falls out, because the folk
version gets it backwards: `scene_object` still holds its material *by value*, because it has one.
**The rule is about sharing, not about size.**

Then two comments that had been repeating for three modules turn out to be wrong. `closed` was
never material state — a material is explicitly *not* pipeline state, and `closed` is not cull mode
anyway but a fact about the *mesh*, which `validate()` already counts from its own edges. And the
compile-time argument for splitting out `cull.hpp` **did not survive being measured**: 5.1's quoted
0.97 s came back as 0.258 s, against `material.hpp`'s own 0.261 s, so the marginal saving is zero —
and 5.1's note had said, in capitals, that the ratio travels and the seconds do not. The split ships
on the physical-design rule alone. **The only false part of the case was the part added to
strengthen it.**

Everything here is a refactor, so there is exactly one claim: the reference render is
**byte-identical** at `E917C06C`, verified after each of the three stages separately — *move
without changing, then change without moving*.

**Lesson 6.6** does the opposite of Lesson 3.5 and takes a library, and the whole interest is
*why the two answers differ*. The usual test — "is it hard?" — is useless here, because the
rasterizer was hard and we wrote it. The test this course has actually been using is **whether the
hard part is the subject**: for OBJ it was unifying `v/vt/vn` triples, which *is* the index
problem; for glTF it is that an accessor may be any of five component types, normalized or not,
tight or interleaved at a stride, dense or sparse — roughly **forty legal encodings of the same
eight positions**, every one of which some exporter emits, and not one of them about graphics.

But the deeper difference is structural. **OBJ is a bag of triangles; glTF is a scene.** A mesh is
a *list* of primitives and each one has its own material, so a car body and its windscreen must be
two draws — flatten them and you get geometry that is correct and unpaintable.

Then the part that makes this lesson worth its position in the module: **the import is a copy.**
`metallicFactor` and `roughnessFactor` go straight into Lesson 6.4's `microsurface` with *no
conversion*, because glTF's alpha remap is roughness² and so is ours, and its dielectric IOR is
1.5 and so is ours. Gold's `baseColorFactor` of (1.00, 0.71, 0.29) comes out of `f0_of` verbatim
while `diffuse_albedo_of` returns exactly black — the metallic workflow 6.4 *derived*, meeting the
format that assumes it.

Same story on conventions: handedness, winding and texture origin **all agree**, so `gltf.cpp`
contains **zero conversion code** — no basis change, no index reversal, no `1 − v`. That is Module
2 having argued the choice rather than picking one; 3ds Max and Blender are Z-up and Unity and Unreal are
left-handed, and any of those costs a *mirroring* basis change, which reverses winding, which then
needs a second correction. The trap runs the other way round: `flip_uv_v` defaults to `true` and is
correct for every mesh this engine has ever loaded and **wrong for every one it loads next**.

The lesson also settles a debt. Lesson 6.4 shipped a ⚠ VERIFY claiming the glTF reference BRDF
uses `1 − F(v·h)`; compared term by term against Khronos Appendix B, **five of six terms are
identical**, and the metallic blend is not even a difference — the spec lerps two whole BRDFs and
this engine lerps the F0, and those commute *exactly* because Schlick is affine in F0 (measured at
1.19 × 10⁻⁷ over 4,851 points). Only the diffuse coupling differs, one Fresnel crossing against
two, and the consequence is **1.036× at normal incidence and 5.62× at 88°** — which is precisely
why it hid for two lessons. The specification then answers its own question: BRDF implementations
**may** vary, and a physically accurate one **must** be energy conserving, which ours is at 0.9255
and the spec's own sample form is not at 1.3395.

On the architecture side, textures and materials become *assets*. A texture is **derived** from its
image, so unloading the image takes it — and the cascade has to erase the *name entry* too, or
`find_texture` keeps handing out a recycled slot, which does not crash and therefore takes an
arbitrary number of frames to notice. `to_texture` turns out to be a bridge that **should have
existed since Lesson 5.3 and did not**: the engine could decode a PNG and could sample a texture,
and nothing joined them, because every CPU texture was generated and every loaded image went
straight to the GPU. Two complete halves with no middle, and no test could see the gap because no
code path crossed it.

The one conformance gap is *reported rather than hidden*: glTF multiplies a base colour factor by
its texture and this engine's image replaces the tint, so a coloured factor **plus** a texture is
counted and logged at the only point that knows both halves. 58 checks, and the reference render
**byte-identical** for the fifteenth lesson — a whole second asset format, and not one pixel moved.

**Lesson 6.7** starts from a limit rather than a bug: every surface this engine has drawn is exactly
as flat as its triangles. Shading has consulted the geometry's normal since 3.6, so a surface can
only *look* bumpy if it *is* bumpy — and giving one torus millimetre-scale detail means
millimetre-scale triangles, tens of millions of them for one prop, every one smaller than a pixel.
So do not add the geometry. **Lie about the normal.**

But a stored direction is meaningless without a frame, and finding that frame is the lesson. It
arrives as *two equations rather than a formula to copy*: a triangle's two edges describe one walk
across the surface in **metres**, the same two edges' uv deltas describe that identical walk in
**texture units**, so *T* and *B* are simply whatever vectors make the two descriptions agree. Two
unknowns; invert a 2×2. The determinant turns out to be twice the signed area the triangle occupies
in the chart — the same signed-area quantity Lesson 2.4 derived barycentric coordinates from — which
makes **zero a real case rather than a degeneracy**: an untextured face, a collapsed unwrap, and the
face contributes nothing instead of an infinity.

Then the question Lesson 6.6 had to defer, settled by one byte. **128 means 0.502 as data and 0.216
as a colour**, and read the wrong way "no tilt" becomes a tilt of **38.8°** — in one direction, on
every surface. It does not look like a bug; the usual diagnosis is "this map was authored too
strong", and the usual fix makes the picture less wrong without making it right. The colour space
goes on the *texture* because that is where the hardware puts it — and the finding is that **the GPU
has had an `srgb` flag since Lesson 4.7 and the software renderer never had the concept at all**,
which is the same shape of gap 6.6 found between `load_image` and `sample`.

Two more decisions with the same character. A tangent is a **`vec4`**, because every symmetric model
has a mirrored uv chart — an artist unwraps one arm and reflects it — so on that half the frame is
left-handed; drop the sign and one side of the model is lit as the *mirror image* of the other. And
a tangent is carried by the **model matrix, not the inverse transpose**, which is 3.6's distinction
arriving on its other side: a normal is defined by being *perpendicular to* the surface, and a
tangent lies *in* it, so it is a difference of positions and transforms the way positions do. Use the
wrong one and the frame is skewed 36.9° — but both answers stay in the plane, so it reads as an asset
authored at the wrong angle, and under a *uniform* scale the two agree to 8.4 × 10⁻⁸.

Three of the hardest bugs available here share that shape: **they produce a picture that is
plausible.** Which is why each is a type or an assertion rather than a comment — and why the round
trip is the test that catches all of them at once. A flat map must return the geometric normal, and
a wrong colour space, decode range, orthonormality, handedness, multiply order or missing
Gram-Schmidt each break it. It asserted zero, measured **5.55 × 10⁻³**, and the renderer was right:
**0.5 is not an 8-bit code**, so 128 decodes to 1/255 and *every flat normal map in existence* tilts
its surface by 0.318°. Predicting that floor from the encoding is a strictly stronger test than the
one that failed.

Ported to both renderers in one commit. `gpu_vertex_pnu` went 32 bytes to 48 — caught by the
`static_assert` Lesson 4.5 wrote — and the new attribute collided with 4.6's instancing at vertex
location 3, caught by 4.5's `check_layout` before anything rendered. The fix is the better design
rather than the smaller one: **a vertex layout is per-pipeline state**, so a shader that reads no
tangent does not declare one. 33 checks; the reference render **byte-identical** for the sixteenth
lesson.

**Lesson 6.8** starts from a sentence that has been true since Lesson 3.6 and never said out loud:
every light in this engine is *unoccluded*. `lambert(n, l)` asks whether a surface **faces** the
light — a fact about one surface's orientation — where the question we want is whether it can
**see** the light, which is a fact about that surface and every other object in the scene. That is
why every object in every picture so far floats.

The fix is one sentence, and the engine already owns both halves: **render the scene from the light
and keep only the depth.** "The nearest surface along every ray from a viewpoint" is not a new
algorithm, it is a z-buffer — Lesson 3.1's — so on the CPU the entire depth pass is
`collect_triangles` followed by `draw_triangles` with a different camera, and not one line of the
rasterizer changes. *A shadow map is not a new renderer; it is the renderer you already have, aimed
somewhere else.*

What is genuinely hard is the **comparison**, and it gets the whole lesson. A directional light has
no position, so there is no eye to hang a frustum on: what replaces the pyramid is a *box*, and
**orthographic projection** is derived here from an interval remap rather than quoted. Its bottom
row is `(0, 0, 0, 1)`, so **w comes out exactly 1** — and that one fact is spent three times: depth
becomes affine so precision is uniform (perspective's near-to-far ratio is measured at over 100×),
the near plane may be *negative* so the light's eye can sit inside the scene it lights, and a
fragment's light-space position can be recovered from Lesson 3.7's interpolated world position for
**zero new varyings**.

Then the artefact, shown before the fix: **shadow acne**, 36,786 pixels of moiré on a 480×270 frame,
with not one line of code misbehaving. It is not a mystery. The map stores *one* depth per texel and
the fragment is somewhere else inside it, so **half of every texel's footprint is downhill of its
own sample** — predicted at 50%, measured at **50.1%**. The magnitude follows from the same picture:
lateral travel × tan θ ÷ depth range. The worst measured error reaches **92% of that bound**, which
is what makes it a derivation rather than a safe over-estimate.

From there each cure is a consequence. A constant bias must **peter-pan**, exactly: it unshadows
everything whose caster is within `bias × depth_range` world units, which bites hardest where a
caster *touches* its receiver — the one cue shadows were added for. **Normal-offset bias needs the
geometric normal**, and this is the first line in the engine that must tell it from Lesson 6.7's
shading normal: acne is a disagreement about where the *triangles* are, and a normal map does not
move a triangle. And PCF arrives with two numbers that settle its order — occluders at 0.3 and 0.9
average to a depth of 0.6, which reports a receiver at 0.5 *fully lit*, where comparing first gives
0 and 1 and a mean of 0.5. That is the entire reason `SamplerComparisonState` exists.

One finding came out of rendering rather than reasoning: **a 3×3 kernel reaches 2.12 texel-diagonals,
not 0.71**, so a correct bias stops being correct the moment PCF is switched on — and the acne
returns looking like a filtering bug. The GPU port is a second render pass with
`num_color_targets = 0`, a depth texture that can be *sampled*, and the third identity-element
fallback in the scene renderer: **1.0 is the identity for a depth comparison**. 53 checks; the
reference render **byte-identical** for the seventeenth lesson.

**An edge is a change in the *action*, not in a signal.** Bind `jump` to both a key and a mouse
button, press one while the other is held, and there is still exactly one press edge. Derive
edges from bindings instead and the player jumps twice — a bug that works perfectly with one
binding and appears the week somebody adds a controller.

**And a fixed-timestep engine needs two kinds of edge.** `on_fixed_step` runs zero or more times
per frame, so a frame-scoped edge read there fires twice on a two-step frame *and* is lost
entirely on a zero-step one. `consume_pressed()` takes one queued press and fires exactly once
however the steps fall.

Run `ecs_swarm` and press <kbd>K</kbd>: spawning is rebound from <kbd>Space</kbd> to
<kbd>Enter</kbd> while the program runs, and the HUD says so — because it reads the binding table
rather than a hard-coded string.

The software path is **not** deprecated. It is the *reference*: every measured claim in Modules 2
and 3 was made against it, and a port whose reference has been deleted is a port nobody can check.

Everything below describes `sandbox --software`, where the HUD lives. Arrow keys orbit the camera,
<kbd>-</kbd>/<kbd>=</kbd> dolly. The keys worth pressing first:

- <kbd>F</kbd> cycles **wireframe → painter's algorithm → z-buffer → depth view**. The HUD counts,
  live, how many pixels the two hidden-surface strategies disagree about.
- <kbd>C</kbd> cycles six scenes, three of which exist to break sorting: a cyclic overlap where
  A is in front of B in front of C in front of A, an intersecting pair where the right answer
  changes halfway across one triangle, and two panels a millimetre apart.
- <kbd>B</kbd> switches the depth format between `D32_FLOAT`, `D24_UNORM` and `D16_UNORM` — the
  last of which makes z-fighting appear on demand.

Why sorting cannot be repaired, why the buffer stores *device* depth rather than view-space `z`,
and how to predict z-fighting in metres before you see it, is
[Lesson 3.1](docs/lessons/03-01-z-buffer.html).

Press <kbd>C</kbd> once more for the **checkered floor**. <kbd>I</kbd> turns perspective-correct
interpolation off and the floor buckles into the warping every PlayStation game had; <kbd>T</kbd>
subdivides the floor and shows you what the era's alternative actually cost. The derivation — five
lines, and it covers every attribute a vertex will ever carry — is
[Lesson 3.2](docs/lessons/03-02-perspective-correct.html).

Back on the solids scene, press <kbd>U</kbd> to cycle back-face culling. Half the triangles stop
being drawn and the picture does not change — except that the painter-versus-z-buffer counter drops
from 29 pixels to **0**, settling a debt [Lesson 3.1](docs/lessons/03-01-z-buffer.html) measured and
could not explain. Keep pressing and the last setting is the classic bug: culling with
`dot(normal, camera_forward)`, which misjudges one triangle in six at this field of view. Why that
is a different question from the right one, and why the answer is a sign the rasterizer was already
computing, is [Lesson 3.4](docs/lessons/03-04-back-face-culling.html).

Press <kbd>L</kbd> and the scene fills with something nobody typed: a **2,304-triangle torus read
off a disk**, non-convex, occluding itself, with the HUD reading `1152+73 -> 1225 verts`. Those
three numbers are the lesson — a file gives every face corner three *independent* indices and a
vertex buffer has one, so 1,152 positions become 1,225 vertices, and a cube's 8 become 24. Keep
pressing: `cube.obj` shows that split at a size you can count by hand, and `twisted.obj` is the
same cube with one face listed backwards — press <kbd>U</kbd> there and 2,459 pixels of it
disappear, because back-face culling believes winding. The HUD says `WINDING!` in red before you
press anything, because the mesh was *validated* at load: Euler characteristic (0 for the torus,
not 2 — a torus is not a sphere), boundary edges, and signed volume by the divergence theorem. And
the reading `round trip: 0 px differ` is the loaded torus being compared, every frame, against the
same mesh generated in memory and written out by our own OBJ writer.
[Lesson 3.5](docs/lessons/03-05-obj-loader.html).

Everything above is **lit**. Press <kbd>G</kbd> to cycle the shading: the debug palette that
coloured this course for five lessons (five brightnesses indexed by *triangle number* — watch it
fail to change as the object spins), then Lambert with one normal per face, then one per vertex,
at which point 2,304 flat triangles become a smooth torus. Hold <kbd>A</kbd>/<kbd>D</kbd> to swing
the light and the terminator sweeps across the surface; orbit the camera instead and **nothing
changes at all**, because Lambert is view-independent.

Then press <kbd>J</kbd>. That transforms normals with the model matrix instead of its inverse
transpose — the mistake nearly everyone makes — and the HUD reports what it costs. The
uniformly-scaled icosahedron is pixel-identical either way; the squashed slab and plinth are lit
as though they were never squashed, with normals tilted by up to 68°. Why a normal is not a
direction you can transform like any other, derived from the one property that defines it, is
[Lesson 3.6](docs/lessons/03-06-normals-and-lambert.html).

Now press <kbd>H</kbd> and orbit again. A highlight slides across the surface — the first thing in
this course that changes when you move your head, which is what makes a surface read as smooth and
hard rather than as plaster. The icosahedron's highlight is **white** on an amber body and the
slab's is **teal** on a teal body: one is a plastic and one is a metal, and no geometry or texture
is doing that work. <kbd>H</kbd> also cycles to Phong's original model, and the HUD counts how
many pixels the two disagree about *at matched exponents* — because Blinn's must be about 4× Phong's
for the same tightness, a fact the lesson derives rather than quotes. The interesting part is
where they differ: Phong's highlight switches off entirely when the light and your eye are on the
same side of a surface's normal, which on a floor means the sun is behind you. Measured on a
plane at 35° sun elevation: Phong lights **0 of 30,806** pixels and Blinn lights all of them.

Then watch the `peak` number while something spins. On the 1,225-vertex torus it sits at 255; on
the icosahedron it lurches, and on `cube.obj` the highlight is absent altogether in **157 of 180**
frames — because per-vertex shading samples a very sharp function at a few points and draws
straight lines between them. That is not a bug in the equation, it is a bug in where the equation
is evaluated, and it is left standing on purpose: it is Lesson 3.8's entire argument.
[Lesson 3.7](docs/lessons/03-07-specular-blinn-phong.html).

So press <kbd>G</kbd> once more. It now cycles four evaluation points — the debug palette, flat,
Gouraud, and **per-pixel** — while <kbd>Q</kbd> independently chooses whether the normal comes
from the face or the vertex. Two keys, because those are two questions, and separating them is
what Lesson 3.8 is about: where a normal comes from is a property of the *mesh*, and where the
shading equation is evaluated is a property of the *pipeline*. The HUD prints how many pixels the
current cell differs from per-pixel by, and with face normals selected and the highlight off it
reads **0** — all three evaluation points give the identical picture, exactly, until you press
<kbd>H</kbd> and the viewer starts to matter.

Per-pixel is the first change in eight lessons to touch the rasterizer's inner loop: `vertex`
grows two *varyings*, the clipper learns to carry them, and `fill_triangle` interpolates a normal
and a position and calls the shading equation itself. What it costs is on the HUD in microseconds
— and the answer contradicts the folklore. At 320×180 the torus covers 2.8 pixels per triangle,
which means more vertices than covered pixels, and per-pixel shading is measured at **0.91×** the
cost of Gouraud. It crosses over around three pixels per triangle and settles at 2.15× by 4K.
[Lesson 3.8](docs/lessons/03-08-shading-models.html).

Press <kbd>C</kbd> for the **FLOOR** and then <kbd>M</kbd>. The checkerboard that has run to the
horizon since Lesson 3.2 was always a *formula* — `checker_at(u, v)` — and <kbd>M</kbd> swaps it
for an actual image, one texel at a time. The picture barely moves, which is the point: the
default image was chosen to match the rule, so everything that *does* change from here is the
sampler's doing. <kbd>S</kbd> switches bilinear for nearest, <kbd>R</kbd> cycles repeat / mirrored
/ clamp (watch clamp turn the tiling into four stretched streaks — the edge texels smeared
outward forever, working exactly as designed), and <kbd>1</kbd> removes the half-texel offset.

That last one is the lesson. A texel is a **sample, not a square**, so its value lives at
`(i + 0.5)/N` — and forgetting the half shifts every bilinear sample by exactly half a texel,
which the HUD counts. Then press <kbd>S</kbd> to nearest and the count drops to **0**, and the HUD
says so in parentheses: nearest-neighbour sampling *cannot see this error*. Swept over 160,801
sample positions, removing the offset changes 0 of them under nearest and 160,632 under bilinear.
That is why the bug ships, and why the filter gets blamed for it.

Then press <kbd>G</kbd> to per-pixel and swing the light with <kbd>A</kbd>/<kbd>D</kbd>. **The
floor is lit** — for the first time, because a procedural rule computes a finished colour and has
no *albedo* for a light to multiply, while a texture does. Texture × light is not a convention
somebody chose: an albedo is a reflectance, a reflectance multiplies a quantity of light, and both
have to be linear, which is why the sampler decodes sRGB *before* it filters. Get that order wrong
and a black-and-white blend delivers 42.8% of the light it should.
[Lesson 3.9](docs/lessons/03-09-textures.html).

Now press <kbd>3</kbd>, and the picture acquires a **frame budget**: six coloured segments in one
stacked bar, the whole frame divided into the phases that made it, with the part nobody is
measuring drawn on the end so it cannot be overlooked. Read the engine time against the wall time
beside it — with vsync on, the wall clock says 16.7 ms no matter what the renderer does, which is
why an fps counter cannot tell you that you have made anything faster.

One segment is essentially the whole bar. It is the fill, at **96.1%** of the frame, and the
numbers underneath are the ones worth arguing with. The 2-triangle floor costs *eight times* what
the 2,304-triangle torus does, because rasterization is paid per **pixel**: 45.01 against 64.14
nanoseconds per covered pixel, while the per-triangle figures differ by a factor of 9,300. Inside
the fragment loop, the perspective divide that Lesson 3.2 warned would cost you is **free**, the
depth test costs a quarter of a nanosecond, and the largest single item is `std::pow` in the sRGB
conversion — more than coverage, interpolation, the divide and the depth test *combined*.

So press <kbd>4</kbd>. That swaps the exact encode for a four-term approximation in nested square
roots, fitted for this course rather than copied from anywhere: the fill drops by **1.30×** and
the frame with it, and the picture does not change — 0.56% of pixels move by one code out of 255,
which the HUD counts because one code is invisible and a counter is the only evidence anything
happened. [Lesson 3.10](docs/lessons/03-10-profiling-capstone.html), which is also where
Module 3's capstone lives: everything above, in one picture, with every microsecond accounted for.

Finally, press <kbd>5</kbd>. The picture does not change — and that is the result. The rasterizer
is now walking triangles in **2×2 quads** the way every GPU does, shading the lanes each triangle
*misses* and throwing the answers away, and the budget panel counts them: on this scene it shades
166,360 lanes to cover 145,355, for **87.4% efficiency**. Press <kbd>5</kbd> again and the wasted
lanes are painted magenta instead of discarded, so you can see the fringe around every triangle.
Then press <kbd>T</kbd> to subdivide, and watch the fringe stop being a fringe.

Those lanes are not waste to be engineered away. `ddx` is lane 1 minus lane 0, so a screen-space
derivative — and therefore every automatic mipmap selection ever made — is a subtraction between
neighbours, and a lane cannot subtract against a neighbour that never ran. Efficiency falls from
96.3% on a 64-pixel triangle to **25.0%** on a one-pixel one, which is what "small triangles are
expensive" has always actually meant. Why a GPU is *slower per lane* than your CPU and wins
anyway, why a branch costs 1.93× when it is incoherent and nothing when it is not, and why render
state lives in an immutable pipeline object — with the usual explanation for that measured and
found **false** — is [Lesson 4.1](docs/lessons/04-01-how-gpus-work.html).

Now run it a second way: `./engine --probe`. Same window, same 320×180 framebuffer, same software
rasterizer — but nothing on screen came through `SDL_Renderer` any more. The picture is uploaded
to a **GPU texture** through a transfer buffer and **blitted** onto the swapchain, with no shader
anywhere in the program, and the bottom strip is a live graph of where the frame's time went:
green for the rasterizer, cyan for recording commands, blue for waiting on the display. Almost the
whole column is blue, which is the first thing worth knowing about GPU programming.

Press <kbd>4</kbd>. A full GPU sync — a fence wait — now happens every single frame, the thing
every guide tells you never to do. An orange band appears and **the columns do not get taller**:
the fence costs 0.761 ms, the acquire falls by 0.730, and the frame is unchanged at 16.667. There
was 16 ms of waiting already there for a sync to hide in. Make the GPU the limit instead and the
same sync costs **1.60×**, because a sync costs you the overlap you had, not the duration of the
wait. That, plus why reading a download before the fence is wrong **64 times out of 64**, why an
`SDL_FColor` of 0.5 lands as byte 128 or 188 depending only on the target's format, and a
benchmark that reported **763 GB/s on a 273 GB/s bus** (kept in the lesson, with both reasons it
was wrong), is [Lesson 4.2](docs/lessons/04-02-sdl-gpu-model.html).

Then the part that turns SDL_GPU from a copier into a renderer: a program to run on the hardware.
`./engine --probe` now shows **four small green squares**, one per shader, and each one means a
lot — an HLSL file compiled to SPIR-V, translated to the binary format *this* device says it
accepts, loaded with an entry point that Metal renamed behind your back, and given four resource
counts read out of the compiler's own reflection rather than typed. That is Lesson 4.3, which
also finds the three ways a correct-looking shader fails silently, and one number that cannot be
true: `SDL_CreateGPUShader` takes **8 microseconds**, so whatever it is doing, it is not
compiling anything. [Lesson 4.3](docs/lessons/04-03-shader-toolchain.html) writes down where the
compile must actually be happening, and Lesson 4.4 goes to check.

It goes to check, and the answer is **about 2.4 ms per new state permutation at pipeline creation
against 0.031 for the shader** — the compile was there all along. How much you pay depends on the
driver's cache, which lives on disk and outlives your process; two separate wrong conclusions were
drawn from that call in drafts of the lesson, and both are kept in it. By then there is a
triangle on screen with red, green and blue corners, drawn by the GPU, sharing a window with the
software rasterizer's picture — and that is what Module 2 was for. Render the *same* triangle
both ways and compare: **zero disagreements anywhere in the interior**, twenty thousand pixels of
exact agreement, and 102 boundary pixels where the two use different tie-breaking rules. You did
not write a toy rasterizer. You wrote a rasterizer.
[Lesson 4.4](docs/lessons/04-04-first-triangle.html) also shows why a first triangle is usually
invisible: reversing two vertices does not flip it, it deletes it — 20,808 pixels to zero — and
there is a two-minute test that tells you so.

Press <kbd>6</kbd> and seven lit, spinning tori appear, from **one vertex buffer, one index
buffer and one draw call**. Getting real geometry onto a device raises a question three hand-typed
vertices never could: a vertex layout is three numbers and one formula — `base + i×pitch +
offset` — evaluated by hardware that has no way to know whether the numbers are right. Hand
pipeline creation six broken layouts and **it refuses exactly one**. So
[Lesson 4.5](docs/lessons/04-05-vertex-buffers.html) builds the missing check out of the
reflection JSON the build has been emitting since 4.3, and is honest that it catches three of the
five. Then it breaks the layout on purpose and photographs the wreckage: <kbd>8</kbd> puts the
pitch four bytes wrong and the torus shatters *progressively*, because the error is *i*×4 — which
is also why vertex 0 is always fine and the bug survives a three-vertex test. A wrong *offset*,
by contrast, collapses the mesh onto a unit sphere; the symptom names the mistake. Along the way
a vertex element format turns out to answer **two** questions with different answers, which makes
Lesson 4.4's vertex **43% smaller with the shader untouched**; index buffers turn out to be
**4.17× smaller** on this mesh and to convert a fixed 6,912 vertex-shader invocations into a
range; and instancing turns out to cost **one enum value** — 196 bytes a frame against 53,024
that never move again.

Then press an arrow key and the camera moves. Lesson 4.5's shader had its camera welded in as
seven `static const` floats, because there was no way to send it anything;
[Lesson 4.6](docs/lessons/04-06-uniforms.html) fixes that and finds a mechanism unlike any other
in the API — **SDL_GPU has no uniform buffer object**, no `UNIFORM` usage bit, nothing to create
or bind or release. You push bytes onto the command buffer and every draw after them reads them.
What then matters is whether the bytes land where the shader looks, and there the lesson finds
two things worth the trip: the packing rule in force is **HLSL's, not the std140 SDL's own header
cites**, so a C++ struct written without thought delivers a trailing `float3` as **(242, 243, 0)**
where (241, 242, 243) was written — shifted one float, silently, with every earlier field intact.
And a claim this course has carried since Lesson 2.6 without ever checking it finally gets
checked: push a matrix, read all sixteen elements back one pixel at a time, and there is **no
transpose anywhere** — even though the compiled SPIR-V says `RowMajor`, which turns out to be the
toolchain describing your data in its own vocabulary rather than a contradiction. Orbit the new
camera until two tori overlap and you will also see exactly why Lesson 4.7 is about the depth
test.

[Lesson 4.7](docs/lessons/04-07-textures-and-depth.html) fixes that, and it is mostly a
*collection*: the depth test is three pipeline fields plus an attachment, and the sampler is two
`static_cast`s — because Lessons 3.1 and 3.9 were written knowing this day was coming, and both
said so in comments you can still read. So the lesson spends its length on what is *not* a port.
Depth precision falls off as the **square** of distance, because the perspective divide puts
1/*d* into the stored value — **70% of our depth range is spent in the first metre**, and a
16-bit buffer cannot separate two walls **41 cm apart at ninety metres**. That is z-fighting with
a number attached at last. The formula is derived and then measured, agreeing to a few per cent
across two orders of magnitude, after two measurement bugs the lesson keeps rather than hides
(one of them aliasing, in the probe itself). Reversed-Z turns out to be worth **180× on a float
format and exactly nothing on a UNORM one** — which is the control that makes the number
believable. Along the way it brings in the first third-party code in the project, with the test
for when to hand-roll and when not to: *is the hard part the subject?*

Which leaves one thing missing, and [Lesson 4.8](docs/lessons/04-08-porting-the-scene.html) is it:
the **scene**. Every piece existed — geometry, camera, texture, depth — but Module 3's floor and
models were still running on the CPU beside the GPU path. Moving them is bookkeeping. The
interesting part is the audit, because two modules of convention work were done on the stated
promise that this would be an API change and not a maths change, and *a promise nobody checks is
a wish*. Of fifteen pipeline stages, **two are literally the same C++ function called from both
sides**, eight became fixed-function hardware, one was translated line for line — and **two could
not cross at all**, because a cull mode and a material are pipeline state. That is Lesson 3.8's
predicted bill arriving, and it is what turns one loop into N draw calls.

Two findings the port forced out, neither of which was in the plan. A vertex shader sees **one
vertex**, so it cannot compute a face normal the way the software rasterizer's per-triangle loop
did — the fallback moves into the *importer*, and Lesson 3.8's flat/smooth key stops being a
keypress and becomes a property of the vertex buffer (a cube's 8 positions become **36**). And the
naive normal matrix turns out to be invisible on boxes **by construction**, not merely usually:
zero pixels change on two non-uniformly scaled boxes, because a box's normals are its own axes and
a diagonal scale only changes their length. Squash the icosahedron instead and **2,160 pixels**
change by up to 143 codes. A test scene made of crates would have reported a clean pass while the
renderer was broken.

Then press <kbd>V</kbd> and compare the two renderers per pixel: **87% byte-identical**, the
shading equation itself agreeing to **one float ULP** across 12,288 comparisons, and the
disagreements each with a cause — sub-pixel coverage on silhouettes, texture undersampling under
minification, and a one-code floor in the *darks*, where our `powf` and the hardware's sRGB write
are two approximations of the same curve. The flat untextured floor reports 100% of its 39,202
pixels differing, all by one code in one channel, which is the lesson's other moral: **never
report a percentage without a magnitude**.

Which leaves one thing, and it is the one nobody warns you about:
[Lesson 4.9](docs/lessons/04-09-renderdoc.html) is what to do when the screen is black and every
call returned success. **A breakpoint cannot catch a GPU bug** — recording and executing are
separated by a submit, and the bug lives on the far side of it. So the lesson covers the class of
tool that can see it, and the engine work that makes a frame worth capturing: every resource named
*at creation* (SDL's own docs steer you away from the setter you find first — and a comment in this
codebase spent four lessons confidently explaining an API asymmetry that turned out not to exist),
debug groups as an immovable C++ scope (Metal scopes a group pushed inside a pass *to* that pass),
and a frame log the engine prints itself. `engine --trace` dumps one frame headlessly — 33 events,
3 draws, 560 uniform bytes — and cross-checks itself against the renderer's own counters.

The awkward fact is stated in the first paragraph rather than buried: **RenderDoc does not support
Metal**, so on a Mac the tool is Xcode's Metal Debugger. Every concept transfers; the screenshots
do not.

Two of the lesson's findings came out of getting it wrong first. The measurement of what
instrumentation costs took three attempts, and the first reported a **negative cost for adding
work** — which is not a puzzle, it is the tell that you have measured noise rather than an effect.
Measure the floor, then scale the workload until the effect clears it: 183.6 ns and 182.0 ns from
two independent estimates, and *the agreement between them* is the evidence. And a debt Lesson 4.5
booked is declared **unpayable** on this hardware rather than fudged — modelling it instead turned
up something better than the original number would have been, which is that vertex reuse is a
property of the index *order*, and shuffling triangles costs 2.83× with the geometry untouched.

Then hold <kbd>=</kbd> on that floor and walk *into* it. <kbd>K</kbd> cycles what happens to a
triangle with a corner behind your eye: **clip** it (correct), **drop** it (the ground vanishes —
31,747 pixels of 57,600), or divide anyway with **no guard** at all (the floor folds inside out and
188 pixels survive). Why the perspective divide has a precondition rather than a guard, why the
near plane is `z_clip ≥ 0` and not `w ≥ 0`, and Sutherland–Hodgman implemented for polygons *and*
line segments, is [Lesson 3.3](docs/lessons/03-03-near-plane-clipping.html).

<kbd>Tab</kbd> cycles the earlier demos, which are kept rather than deleted: the basis-transform
visualiser (2.5), the triangle rasterizer's seven views (2.2–2.4), the line-algorithm fan (2.1),
and the **Module 1 checkpoint: a complete, playable game of Pong**. Left paddle
<kbd>W</kbd>/<kbd>S</kbd>, right paddle <kbd>↑</kbd>/<kbd>↓</kbd> (<kbd>C</kbd> swaps the AI for a
second player). Press <kbd>K</kbd> there to switch to a naive collision test and watch the ball
tunnel straight through a paddle — that failure, and why a 60 Hz machine can never show it to you,
is [Lesson 1.8](docs/lessons/01-08-pong.html).
