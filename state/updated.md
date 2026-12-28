# The `updated:` log — what each lesson changed, newest first

Moved verbatim from STATE.md's `updated:` block on 2026-09-27, when that file became
a compact resume key (CLAUDE.md §9). Append here; keep STATE.md's headline in step.

```text
updated: 2026-12-28 (9.14 Capstone: Lamplighter. )
         REFUTED: that most shadow draws are for the player's lamp (32 of 101; the moon has 69); that a lantern can be lit as soon as
         one is near (the ray hit the lantern's own iron); that remember_knock needed to know whether a contact is new (a mutant
         survived: the threshold alone does it); that short taps were an oversight (1.2 §3.6 had named them and put them off).
         NOT VERIFIED: that the game is fun, or fair. No person had played it when the page was written, and the page says so.

updated: 2026-12-28 (9.13 Documentation. )
         REFUTED: that a list which looks complete is complete (dot, cross and length were missing from the first one, because of
         operator+=); that a good comment is attached to what it is about (texture_binding since 6.10, app_config since 9.12).

updated: 2026-12-28 (9.12 Packaging and Distribution. )
         REFUTED: that a log file is safe because "the platform buffers it" (5.3: 0 bytes after a crash); that linking the C++
         library in only makes a program more portable (it wanted a newer C library than all the rest: --gc-sections); that a renderer
         which compiles on Windows runs there (bloom's pipelines were refused by Direct3D 12 since 6.13).

updated: 2026-12-28 (9.11 Transform Gizmos. )
         REFUTED: that rounding errors add up when a drag is worked out from frame to frame (0.1 pixel after ten seconds; the steps
         are what fails); that x rounded with round(x / 0.001f) * 0.001f prints as three decimals.

updated: 2026-12-28 (9.10 The Editor: Hierarchy and Inspector. )
         REFUTED: that shrink_to_fit shrinks (libstdc++ ignores it without exceptions); that a monkey test that passes has
         tested anything (it had thrown the windows off the screen); that world's camera was no part of the level.

updated: 2026-12-28 (9.9 Hot Reloading. )
         REFUTED: that a pipeline notices a shader with other resources (it does not; we compare now); that the sparks'
         clock must be reset with their buffers (a mutant survived, the lines are gone).

updated: 2026-12-28 (9.8 Serialization and a Scene Format. )
         REFUTED: that SDL_SaveFile's answer can be trusted; that "quiet by default" (5.3) was a gift; that six digits
         are enough because the picture looks the same.

updated: 2026-12-28 (9.7 Custom Allocators: Arena and Pool. )
         REFUTED: that our frames would profit from a frame allocator (they allocate nothing); that the OBJ loader's hash
         map, the ideal customer, would (4 %, taken out again); that `mallinfo` says what a process holds (it says address
         space; resident pages are what was meant).

updated: 2026-12-28 (9.6 CPU and GPU Profiling: Case Studies. )
         SOLVED: 9.4's thread with two speeds. The stack's place in a cache line HAD been the clue; 9.4 ruled it out
         wrongly. REFUTED: that the courtyard's 219 shadow draws matter (2 ms of 80); that sub-stepping raises
         phys.five_crates_stand at the price we pay (8 steps x 1 sweep hold 4 crates for 205 us, 1 x 32 hold 7 for
         130; but 16 x 1 hold 14 for 396, where 1 x 200 hold 8 for 431).

updated: 2026-12-28 (9.5 The Renderer, Assembled. )
         REFUTED: that 6.15's cube maps were right on the GPU (they were right on the CPU, and nothing drew one on the
         card); that a picture that looks right is; that five shadowed point lamps simply lose a shadow (the last pass
         did not fit, and the picture stood still while draw reported success); that a hand-written release list is
         needed when one object owns everything (scope does it, and 9.4 fixed the app's own order).
         FOUND IN MESA, NOT IN US: LP_NATIVE_VECTOR_WIDTH=128 corrupts lavapipe 25.2.8's heap, `particles` included.

updated: 2026-12-28 (9.4 A Job System. )
         REFUTED: that copying memory does not scale (2.8 times on four threads of this server); that one look at the
         clock is enough (the first band of a picture is empty sky, so nobody was woken; --show-threads showed it).
         UNEXPLAINED, FOR 9.6: a program's main thread runs at one of two speeds here, a third apart, decided at each
         start; workers in the same process never do; always slow with address randomisation off. Ruled out: the
         stack's place in a cache line, dirty upper vector halves, glibc's AVX-512 memcpy, the virtual core.

updated: 2026-12-28 (9.3 Multithreading: Data Hazards and Safety Rules. )
         FOUND: component_id_counter was a plain int (two new types on two threads could share an id); priority
         inversion in the 7.8 mixer; mutate.py's four parallel copies raced for one temporary directory (no published
         result depended on it). REFUTED: that `while (!flag) {}` becomes an endless loop (GCC and Clang delete it; with
         a body GCC loops for ever and Clang deletes it too); that ThreadSanitizer finds everything (not the store-buffer
         mistake); that obey() must compare generations (the queue's order guarantees it).

updated: 2026-12-28 (9.2 A Testing Strategy for Engine Code. )
         FOUND BY THE TESTS: rays falling between two triangles on every ARM machine (fused multiply-add); an empty
         visible list drew everything; a dead line in the character controller; SDL3.dll beside no program on Windows,
         since Lesson 0.4 (0.4 and 5.1 have a note now). REFUTED: "34 harnesses exist only on
         the author's machine" (53 pins are tracked; 40 build); "2 of verify_813's checks fail here" is chaos, not a
         bug; my own first suite was good (27 of 50). scratch/verify_review.cpp is superseded: its checks are in
         tests/unit/{assets,audio}.cpp, and CI no longer runs it.

updated: 2026-12-28 (9.1 Hardening the Build. )
         REFUTED BY MEASUREMENT: -fno-exceptions stops a passing exception (it does not, and disables noexcept);
         exceptions are slow (level or faster when nothing fails, ~1 us when something does); RTTI costs
         something (30 bytes here); CI's Windows warning count of 0 (two messages about four of our lines,
         attributed to xutility). FOUND BY THE NEW TESTS: Apple Clang's -Wconversion lacks int-to-float. The
         style guide's claims about SYSTEM headers, -Werror and RTTI were all false and are now true.

updated: 2026-12-28 (6.19 The Rest of a Material. 101 of 115 published, ~812 h; Modules 0-8 complete.)
         Changed: gltf.*, image.*, material.hpp, gpu_uniform.hpp, raster.*, gpu_scene.*, instancing.*,
         asset_store.*, scene.frag.hlsl, gltf_view. New: assets/lantern.glb. No new engine files. 6
         figures, three with real renders in them (JPEG data URIs in the SVG). REFUSED: 32-bit indices
         (twice the memory for every mesh, against a third of a per cent on the ones that need it);
         shader flags for the new maps; tint multiplying the image (it would change every material since
         Module 3). FOUND BY THE HARNESS: a CPU-GPU check at 2e-3 failed, and the cause was Mesa's
         approximate sRGB decode (1.8e-2 at worst), not the shading (1.5e-4): the check now takes the
         curve out instead of widening the tolerance.

updated: 2026-12-28 (8.14 Scene Queries and a Static Mesh Collider. 100 of 115 published, ~809 h.)
         New engine files: math/ray.hpp, phys/{raycast,triangle,mesh_collider,query}.{hpp,cpp}. Changed:
         broadphase.* (three queries, make_pairs), character.* (sweep is a shapecast; meshes; a grid).
         demos/queries; assets/courtyard.glb from Blender; 9 figures, 90 checks. Measured on x86-64
         Linux, the first Module 8 lesson that was. REFUSED BY MEASUREMENT: a grid is hopeless for a
         level (the tree wins by half on two of four meshes, loses on one teapot, wins 33x on twelve);
         stopping the walk at the first hit is often wrong (1 in 200, by up to 2.65 m); a sharp-edge
         flag is a reasonable half-measure (worse than nothing at 8.7 degrees); testing the level first
         matters (6%). docs/_template/estimate-hours.py read git's output as strict UTF-8 and crashed on
         a byte in a patch; it replaces bad bytes now.

updated: 2026-12-28 (the December 2026 review and its fixes; NO LESSON. 99 of 115 published, ~805 h.)
         Eleven defects found by running on Linux, Vulkan and DXC, listed under decisions:
         found-by-linux. New: scratch/verify_review.cpp (16 checks), .github/scripts/ (3), CI jobs
         `gpu` and `sanitize`, docs/shared/search.js + search-index.js + favicon.svg,
         docs/_template/build-search-index.py. Engine files changed: gpu_device.*, gltf.*, obj.cpp,
         mixer.*, platform.*, three shaders, sandbox, particles, the root CMakeLists.txt. Published pages
         rebuilt: 31. Verified: check-curriculum, check-builders 67/67, check-continuity R1 0 / R2 0, 28
         checker tests, 206 page checks (200 pass; the six are Linux font overlaps, unchanged), 39
         demos clean under ASan + UBSan, 6 GPU harnesses on Vulkan. Curriculum: 6.19 and 9.5 planned.

updated: 2026-09-30 (after Lesson 7.7b — 99 of 113 lessons published; the THIRD of the four
         lessons inserted by the post-Module 8 review, placed between 7.7 and 7.8 by the §17
         protocol; Module 7 is COMPLETE AGAIN: 9 lessons, ~80 h measured. 8 engine/demo/CMake
         files changed and 3 created (anim/import.hpp/.cpp, demos/mannequin), plus the course's
         first Blender-authored asset (assets/mannequin.glb from scratch/make_mannequin.py,
         byte-identical across two Blender runs). 36 checks green (verify_77b §A-§L) against
         both libraries; the student's post-7.7b tree (replayed from pins) builds offline with
         0 warnings and its demo shot is byte-identical to the repository's. ADDITIVE, PROVED:
         41 harnesses (6.1-6.18b, 7.1-7.8, 8.1-8.13) rerun before and after — only timings,
         timing-derived values, log stamps, one heap pointer and 6.18b's documented GPU races
         differ; verify_85 and verify_86 fail to compile before AND after (pre-existing).
         Golden E917C06C, byte-identical. Later pins carried: 40 (7.8's and Module 8's engine
         CMakeLists, engine.hpp and demos CMakeLists), each page rebuilt and changing by
         exactly the carried lines; 7.7's next link and Recap bridge and 7.8's prev link
         re-pointed; 8.13's project tree gained 7.7b's files. Hours 8 -> 12 (the estimator's
         model on the working-tree diff: 12,851 prose words, 1,447 code + 690 comment lines,
         5 exercises, raw 12.05); M7 ~76 -> ~80 h, course ~779 -> ~783 h; 0.2's planner cum
         M7..M9 +4 (561/717/783) and two stale pace sentences it exposed. Corrections in
         place with marked notes (decisions: found-by-77b): 6.6's facing sentence, 7.6's
         out-of-order claim and two tolerances, 7.7's exercise hints (2) and (4). Measurements
         that refused their claims: 7.7's sign flips (0 on Blender's file); the xyzw "180
         about a diagonal" (111-180, not one rotation — an odd permutation); my first
         explanation of the two exports' 0.218 deg (Blender's handles ARE at thirds — its
         exporter normalises each tangent's control point); my Exercise 5 prediction (keys
         after reduce move 258/276/329, errors barely add); import.cpp's t_d comment
         (backwards); and a close-up render that could not show 16.9 mm.)

updated: 2026-09-29 (after Lesson 6.18b — 98 of 113 lessons published; the SECOND of the
         four lessons inserted by the post-Module 8 review, placed between 6.18 and 7.1 by the
         §17 protocol, and now the last lesson of Module 6, which is COMPLETE AGAIN: 20
         lessons, ~162 h measured. 22 engine/demo/shader/CMake files changed, 13 of them
         created (the course's first compute kernels); 71 checks green, 0 failures, against a
         Release libengine.a; the student's post-6.18b tree (replayed from pins) builds
         offline with 0 warnings and its demo shot matches within atomic-order noise.
         ADDITIVE, PROVED: 27 harnesses (6.1-6.18 with 6.17b, 7.1-7.8) rerun before/after;
         only timing lines, timestamps, log interleave and heap pointers differ — and one
         real regression the rerun caught: verify_617's compile went 8.1 -> 13.5 us when
         the frame graph learned buffers (per-access helpers at -O0), repaired with a
         `writes` flag to 7.7-8.7 us. Later pins carried: 51 (Module 7 and 8's engine
         CMakeLists, engine.hpp, root and demos CMakeLists), each page rebuilt and changing
         by exactly the carried lines; 6.18's next link and Recap bridge and 7.1's prev link
         re-pointed. Hours 10 -> 15 (estimate-hours.py on the working-tree diff: 18,590
         words, 1,860 code + 962 comment lines, 5 exercises, raw 15.04); M6 ~157 -> ~162 h,
         course ~774 -> ~779 h; 0.2's planner cum M6..M9 +5 (481/557/713/779) and its prose.
         Out of scope and fixed (decisions: found-by-618b): blend_add's "associative" claim
         in HEAD and the 6.13/6.14/6.16 pins with a callout on 6.13; Module 6's project tree,
         which it never had (6.18b §19); 8.13's tree; a stray escape warning in
         check-builders.py. Found after pinning and fixed before the commit: two header
         comments edited after `make_t618b.py --pins` left their pins stale (no checker
         compares a NEW file's pin with the file), and the page's cone median read 0.2466 rad
         where the arithmetic gives 0.2469 (cos rounded before acos).)

updated: 2026-09-28 (after Lesson 6.17b — 97 of 113 lessons published; the FIRST of the
         four lessons inserted by the post-Module 8 review. Written after 8.13 and placed
         between 6.17 and 6.18 by the authoring guide's §17 protocol, which it is the first
         use of. 22 files changed, none created; 40 checks green at -O0 and -O2, and on the
         student's post-6.17b tree (replayed from pins: 287 TUs, 0 warnings).
         ADDITIVE, PROVED: 26 harnesses (6.1-6.18, 7.1-7.8) rerun before/after; only timing
         lines, timing-derived ratios, two log timestamps and one heap pointer differ.
         Golden E917C06C byte-identical. Later pins carried: l618 gpu_texture x2, l75 and
         l84 gltf_view, l84 shadow.hpp — 6.18, 7.5 and 8.4 rebuilt, each changing by exactly
         6.17b's lines (6.18 also by its prev link). 6.17's next link and Recap bridge
         re-pointed to 6.17b. Hours 10 -> 12 (estimate-hours.py: 16,449 words, 1,194 code +
         1,030 comment lines, 5 exercises); M6 ~155 -> ~157 h, course ~772 -> ~774 h; 0.2's
         planner moved with it. Carried the two gpu_scene.cpp partial-bind comment
         corrections. Found four defects outside its scope and fixed none (decisions:
         found-by-617b).)

updated: 2026-09-24 (after Lesson 8.13 — 96 of 107 lessons; *** MODULE 8 COMPLETE ***,
         13 of 13, 72 h. PLANNED AT 5 AND SHIPPED AT 6, like 8.12, and the
         index moved with it: M8 71 -> 72 h, the course ~524 -> ~525 h.
         check-curriculum.py green; check-builders.py green (63/63 plus 813,
         and 511 REPAIRED: its gitignored scratch/l511_fig7.svg had been
         truncated to 0 bytes after 8.12's run and was restored from the
         published page, which archives it); check-page.js `pass: true` at
         1280 AND 390 for 8.13, 8.12, the index, conventions and the toolbox.
         Eleven measured sections, 90 checks, 2.49 s. 8.12's `updated:` text
         is in the `8.12 —` notes block after `roadmap:`; what follows is
         8.13's.

         *** THE ENGINE HAS A CHARACTER CONTROLLER, AND A SHAPE CAST. ***
         phys/cast.{hpp,cpp}: `cast(mover, d, obstacle, cfg)` — conservative
         advancement. phys/character.{hpp,cpp}: `move_character` in five
         stages (carry, recover, sideways, vertical, ground+snap), a
         `character_config` with the knobs each section measures, the proxy
         (`steer_proxy`), and eight closed forms. convex.hpp gains
         `placed_shape` + `place` (the dispatch five scenes had copied — the
         debt paid; the five copies left as they shipped).

         WHY NOT A RIGID BODY, MEASURED (§1): a locked-rotation capsule on 8.10's
         solver at mu 0.6 HANGS on a wall mid-jump at any stick speed above
         g h / mu (0.2725 predicted, 0.2757 bisected); slides 2.91 m after the
         stick is released (the discrete sum from release: 2.9098, to four
         decimals); climbs a 20 cm ledge only at 8 m/s; passes a 10 cm wall 50%
         of the time at 42 m/s. A designer's 1.20 m jump rises 1.1599 m
         (v0^2/2g - v0 h/2 = 1.1596: 8.1's integrator).

         A CAST IS NEWTON'S METHOD ON A CONVEX DISTANCE, AND IT IS SAFE BECAUSE
         EACH STEP STOPS AT A SEPARATING PLANE — so it MUST step from GJK's
         certified LOWER bound (certify().lower). Stepped from gjk_result::
         distance (an upper bound) 377 of 6,049 hits finished inside the skin,
         up to 0.17 mm (REFUSAL: "Newton on a convex function cannot
         overshoot" was true only of the exact distance). 9,996 random casts:
         0 missed, 0 late, 2.75 Newton steps mean, 7 worst; 67 hits stop early
         by up to 1.81 mm where GJK STALLS at a centimetre (8.5 F.5). Worked
         example t = 0.55, errors 0.55 / 0.025 / 4.6e-4 / 1.9e-7, ratio -> 0.9.
         A flat face is ONE step (1.8's swept test was always the first Newton
         step). ONE CAST PER OBSTACLE: stepping on a union went through a wall
         11,194 of 20,000 times. Sphere tracing (gap/|d|) takes 237 steps at
         1 deg where the cast takes 2. THE SKIN (REFUSAL): with no skin a cast
         lands ON the contact, GJK calls it intersecting, and it falls back —
         134 mm short on average, 2.3 m worst; a 0.1 mm skin is WORSE than none
         (7.3% of slides start inside vs 2.1%); >= 1 mm, none. Default 1 cm.

         COLLIDE AND SLIDE (§4): CLIP THE ORIGINAL MOTION, scaled to the time
         left, against every plane (Quake 1's SV_FlyMove). The first draft
         clipped the REMAINDER against every plane and walked back and forth
         in a 120 deg corner at 575 mm/s (REFUSAL: the plane list alone is not
         the fix); last-plane-only 572 mm/s there and burns all 4 slides in a
         60 deg corner. `min_approach` 1e-4: at 0, a character running along a
         wall moves at 0.0000 m/s.

         SLOPES (§5): walkable = n.y >= cos(max_slope), 45 deg. along_ground
         t = d - y (d.n)/n.y keeps the horizontal speed exactly (3.0000 m/s
         on 10-40 deg ramps). Gravity slid along the ground instead of stopped
         creeps at g h sin a (0.081746 vs 0.081750 on 30 deg). Flattening a
         wall normal matters only IN THE AIR (REFUSAL): on the ground the
         re-lay along the floor already discards the climb; hopping into 50 deg,
         0.638 m unflattened vs 0.257. A steep slope is slid down at g t sin a
         with no force anywhere (4.3897 vs 4.3895).

         THE ROUND BOTTOM (§6-§8), R = r + skin = 0.31: free curb R(1 - cos t)
         = 90.80 mm (91.83 bisected); overhang R sin t = 219.20 (219.79 placed,
         215.0 walking at 5 mm/step); least step-up forward R(1 - sin t) =
         90.80 (bisected 46.15/84.67/90.89 at three risers vs 46.32/84.94/
         90.80). TALLEST LEDGE = step_height + free curb = 0.39080 (0.39092
         bisected; REFUSAL: not step_height). GJK's normal at a centimetre is
         good to ~0.2 deg (0.189 worst), which is the 1 mm on the curb. AND
         THE CERTIFICATE'S LOOSENESS SCALES WITH THE OBSTACLE'S SIZE, not the
         tolerance (REFUSAL): standing 10.00-10.07 mm off a 6 m ramp,
         10.02-12.32 mm off a 60 m one, at GJK tol 1e-4 and 1e-7 alike.

         SNAPPING (§7): moved flat, a character skips down a 30 deg slope above
         (g h^2 + 2 skin)/(h tan a) = 2.3617 (onset bisected 2.3561 on an 8 m
         ramp, 2.2537 on a 60 m one — the looser certificate eats the probe's
         reach); laid along it, never. A CREST (REFUSAL: "launches like a
         projectile at a jog"): the round bottom rolls over it while v h <=
         sqrt(R^2 - (R - reach)^2) = 0.1165 m, v < 6.99 m/s; above, it flies
         0.833/1.133/1.617 s vs 2v tan a/g 0.883/1.177/1.648. Stairs down: the
         snap ROLLS OFF the edge by R - overhang, then casts down — 0 frames
         airborne, 9 snaps, worst extra forward 77.7 mm (the draft's tangent-
         plane slide lurched 175 mm); no snap: 54 frames. Snap 0.35 m: a 0.30
         drop is snapped, 0.50 falls 16 frames.

         TUNNELLING (§9): rigid capsule through a 10 cm wall with probability
         max(0, 1 - (w/2 + r)/(v h)), 200 phases per speed: 15.5/30/50/65/79%
         vs 16/30/50/65/79. Controller at a 1 cm wall at 10..10,000 m/s: never,
         stops 10.004-10.051 mm from the face.

         CARRY (§10): by the platform's step as a TRANSFORM, read back with the
         integrator (Delta q = advance_orientation(identity, w, h, rule) =
         normalise(1, h w/2) linearised): radius 1.50000 after a revolution,
         0.000 deg lag, facing turns with it. By VELOCITY: |r|^2 *= 1 + (wh)^2
         a step, (1+(wh)^2)^(N/2) ~ e^(pi w h) a revolution — 1.05375 vs
         1.05375 at 1 rad/s, 1.11065 vs 1.11035 at 2 (189 whole steps). A lift
         that only translates: both rules exact (< 10 um in 2 s).

         THE PROXY (§11): kinematic capsule, STEERED by the chord. Steered, a
         20 kg crate moves at 2.0000 m/s WITH velocity 2.0000, overlap 5.00 mm
         (the slop), coasts 0.3562 m = discrete v^2/2mu g 0.3233 + ONE STEP at
         v (the proxy follows a step late) = 0.3566. TELEPORTED (REFUSAL: "the
         crate stops dead"): the crate had fallen asleep and a zero-velocity
         kinematic never wakes it — WALKED THROUGH (8.12's bug class, by a lie
         about velocity); kept awake, it moves at 1.9941 m/s with velocity 0,
         the character sunk slop + v h/beta - v h = 138.33 mm (138.20); on
         release pushed out of the excess ~ v h/beta (0.1649). Baumgarte gives
         the velocity back (coast 0.3565), same 138 mm sunk. 100 kg crate: a
         wall. Standing on a 20 kg crate: grounded on it, one skin above its
         top, carrying none of the weight. A 200 kg boulder at 5 m/s stops dead
         (0.0688 m/s) against a standing character: ONE-WAY COUPLING. The draft
         recover() also pushed out of heavy DYNAMIC bodies and the boulder
         carried the character 2.94 m (observed on the draft): two owners; now
         recover answers only to fixed and kinematic bodies.

         THE BILL (§12): 0.963 us a move on a flat floor (2 casts, 15 GJK
         iterations), 3.27 on stairs, 6.85 pressed into a corner; the AABB cull
         is linear — 847 us at 10,000 boxes, 10.00x the 1,000-box cost for the
         same 2.05 casts. A region query on 8.8's grid is exercise 5.

         EIGHT REFUSALS (the 18th to 25th in Module 8): no skin is merely
         inconvenient; Newton cannot overshoot; the plane list fixes corners;
         flattening matters on the ground; a tighter GJK tolerance buys
         precision; a crest launches at a jog; step_height is the tallest
         ledge; a teleported proxy's crate merely stops dead.
```
