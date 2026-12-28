# STATE — resume key

The resume key of CLAUDE.md §9: read CLAUDE.md, then this file, then continue from
`next`. It holds the headlines; **the full text of every section lives verbatim in
`state/`** (see `state/README.md`), and each section here says which file. Merge in
place and never regenerate: a lesson updates `updated:`, `completed:`, `capabilities:`,
`next:` and any headline it changes here, and appends its detail to the matching
`state/` archive.

```STATE
course: Build a Professional 3D Game Engine (SDL3 + C++20)
version: 1.0
updated: 2026-12-28 (9.14 Capstone: Lamplighter;
         ALL MODULES COMPLETE —
         115 of 115 lessons published, ~857 h). History: state/updated.md.)

conventions:   (headline of each key, verbatim; full text: state/conventions.md;
               the reader's version: docs/conventions.html)
  build_rules: EXCEPTIONS AND RTTI ARE OFF IN THE WHOLE PROGRAM, AND THE DIRECTORY SAYS SO, NOT EACH TARGET.
  warnings: A WARNING IS AN ERROR IN CI AND A SUGGESTION ON YOUR MACHINE; THE ENGINE IS STRICT, THE DEMOS ARE NOT.
  compile_fail: A RULE HAS A PROGRAM THAT BREAKS IT, AND THE TEST LOOKS FOR THE COMPILER'S WORDS, NEVER A FLAG'S NAME.
  format: .clang-format DESCRIBES THE CODE THERE IS, AND CHECKS ONLY THE LINES A CHANGE TOUCHES.
  checked_stl: THE STANDARD LIBRARY CHECKS EVERY INDEX EXCEPT IN Release.
  tests: A TEST IS TRUE ON EVERY MACHINE UNLESS SOMETHING IS BROKEN. MEASUREMENTS STAY IN THE HARNESS.
  mutation: A NEW TEST IS WORTH WHAT IT CATCHES: tests/mutate.py PLANTS BUGS AND NAMES THE SURVIVORS.
  goldens: A GOLDEN IS 64 x 36 BLOCK AVERAGES, 0.75 OF A STEP, AND SOMEBODY LOOKED AT IT.
  fp_contract: -ffp-contract=off IN THE WHOLE PROGRAM: a*b - c*d IS EXACTLY -(c*d - a*b).
  dlls: WINDOWS NEEDS SDL3.dll BESIDE EVERY PROGRAM: engine_copy_dlls() ENDS EACH CMakeLists THAT MAKES ONE.
  empty_is_none: AN EMPTY LIST MEANS NONE. "ALL OF THEM" IS ANOTHER FUNCTION.
  threads: EVERYTHING THAT CHANGES HAS ONE OWNING THREAD; WHAT DOES NOT CHANGE IS FREE FOR ALL; THE TABLE IS ON THE CONVENTIONS PAGE.
  no_waiting_audio: THE AUDIO THREAD WAITS FOR NOBODY. NOBODY WITH A DEADLINE WAITS FOR ANYBODY WITHOUT ONE.
  two_writes: TO ASK "WHO CAME FIRST" ACROSS TWO VARIABLES, BOTH SIDES WRITE ONE OF THEM.
  only_ours: A TEST THAT WRITES A FILE PUTS test::only_ours IN ITS NAME, AND NO TEST ASSUMES THAT ANOTHER THREAD HAD A TURN.
  jobs: A FUNCTION THAT CAN SHARE ITS WORK TAKES A job_system* LAST, nullptr BY DEFAULT. THERE IS NO GLOBAL ONE.
  deterministic_threads: THE RESULT DOES NOT DEPEND ON THE NUMBER OF THREADS, TO THE BIT.
  raster_bands: THE RASTERIZER IS SHARED OUT BY ROWS: fill_style::first_row, last_row.
  world_renderer: A PROGRAM DRAWS ON THE CARD THROUGH world_renderer, WHICH READS COMPONENTS AND WRITES NONE.
  scene_pass_order: SOLIDS TOGETHER, SOLIDS ONE BY ONE, SKY, GLASS FROM THE BACK, SPARKS. ONE PASS.
  recorded_uploads: AN UPLOAD IS RECORDED, NOT RUN: WRITE NO PART OF A STAGING BUFFER TWICE IN ONE COMMAND BUFFER.
  no_pointer_into_vector: WHAT HANDS OUT POINTERS TO ITS ELEMENTS MAY NOT BE A VECTOR.
  skipped_is_not_passed: A TEST THAT CANNOT RUN SAYS SKIPPED (EXIT 77), AND ONE PLACE TREATS THAT AS A FAILURE.
  zones: ENGINE_ZONE("name") ROUND WHAT TAKES MICROSECONDS; NEVER INSIDE A LOOP OVER PIXELS. NAMES ARE LITERALS.
  denormals: DENORMALS ARE OFF ON EVERY THREAD OF OURS. A THREAD YOU START YOURSELF CALLS flush_denormals().
  gpu_timing: SDL_GPU HAS NO TIMESTAMPS: execute_one_by_one SUBMITS AND WAITS AFTER EACH PASS. COMPARE, DO NOT ADD UP.
  casters_by_mesh: SHADOW CASTERS ARE DRAWN BY THE MESH: gpu_instanced_depth, PLACEMENTS IN THE ONE INSTANCE BUFFER OF THE FRAME.
  measuring: EXPECT, THEN MEASURE; COMPARE; BEST OR MEDIAN OF SEVERAL STARTS; THE BUILD YOU SHIP; ONE CHANGE.
  memory_choice: CHOOSE BY LIFETIME: VARIABLE, MEMBER, REUSED VECTOR, HANDLE POOL, ARENA, BLOCK POOL, AND new IS FINE.
  scratch_is_lent: A FUNCTION THAT NEEDS SCRATCH MEMORY TAKES AN arena* LAST, AND OPENS A SCOPE. NO static thread_local LISTS.
  poison: AN ALLOCATOR OF OURS TELLS ADDRESSSANITIZER WHAT BELONGS TO NOBODY: ENGINE_FORBID, ENGINE_PERMIT.
  job_closures: A JOB HOLDS WHAT IT CAPTURED, 64 BYTES AT MOST. MORE: CAPTURE A POINTER.
  scene_format: A WORLD IS SAVED AS TEXT, ONE FACT A LINE: engine/scene/scene_file.hpp. THE SAME WORLD GIVES THE SAME BYTES.
  describe_components: A COMPONENT THAT IS SAVED IS DESCRIBED ONCE: types.add<T>("name", {field<&T::member>("member")}). ANY OTHER IS types.skip<T>().
  generated: WHAT THE PROGRAM MAKES AND WILL MAKE AGAIN GETS THE TAG generated, AND IS NOT SAVED, NOR WHAT HANGS ON IT.
  save_file: FILES ARE REPLACED WITH engine::save_file, NOT WITH SDL_SaveFile.
  numbers_as_text: A NUMBER GOES INTO A FILE WITH text_writer::number AND COMES OUT WITH read_number.
  warnings_are_seen: THE ENGINE SHOWS ITS WARNINGS BY DEFAULT (configure_logging BEGINS AT warn).
  new_before_old: WHAT IS REPLACED WHILE RUNNING IS COMPLETE BEFORE THE OLD ONE GOES: FILES, ASSETS, SHADERS, LEVELS.
  handles_stay: A RELOAD KEEPS HANDLES. WHOEVER COPIES DATA OUT OF AN ASSET OWES IT AN UPDATE.
  build_note: build_tree.txt BESIDE A PROGRAM MEANS "IN DEVELOPMENT": ORIGINALS FIRST, AND LIVE RELOAD WORKS. NEVER SHIP IT.
  shader_needs: A NEW SHADER MUST READ AS MANY TEXTURES AND BUFFERS AS THE FIRST ONE DID, OR IT IS REFUSED.
  editor_halves: WHAT AN EDITOR DOES IS IN edit_session (NO ImGui, TESTED); WHAT IT SHOWS IS IN world_editor.
  undo_is_text: A STEP OF UNDO IS THE LEVEL AS TEXT. CALL commit("what") WHEN SOMEBODY HAS LET GO; ONCE TOO OFTEN IS HARMLESS.
  looking_is_no_change: WHAT IS COMPUTED EACH FRAME (A VIEW, AN ANIMATION) GOES INTO world_transform OR A GENERATED ENTITY, NEVER INTO A LEVEL COMPONENT.
  imgui_on_card: ImGui WITH world_renderer: ui.begin_frame, PANELS, ui.send(), THEN draw(…, on_top = ui.record).
  gizmo_no_window: PICKING AND HANDLES GET A lens AND THE MOUSE IN PIXELS, AND KNOW NO WINDOW.
  drag_from_start: A DRAG IS WORKED OUT FROM WHERE IT BEGAN, NOT FROM THE LAST FRAME.
  mouse_order: THE MOUSE BELONGS TO PANELS FIRST, THEN TO A HANDLE, THEN TO THE CAMERA; A CLICK IS A PRESS AND A RELEASE AT ONE PLACE.
  typed_numbers: NUMBERS THAT A HAND HAS MADE ARE ROUNDED TO BELOW ONE PIXEL, BY DIVIDING BY A POWER OF TEN IN double.
  on_its_own: A PROGRAM IS "ON ITS OWN" WHEN build_tree.txt IS NOT BESIDE IT. THEN IT KEEPS A LOG AND SHOWS ITS FIRST ERROR IN A WINDOW.
  write_where: A PROGRAM WRITES TO user_file(...), AND NEVER BESIDE ITSELF.
  ship_build: PACKAGES COME FROM A BUILD DIRECTORY OF THEIR OWN WITH -DENGINE_SHIP=ON; ON LINUX, BUILT IN AN OLD SYSTEM.
  license_where_fetched: engine_license(...) STANDS WHERE THE DEPENDENCY IS FETCHED.
  vs_ps_registers: A PIXEL SHADER MUST READ EVERY OUTPUT OF ITS VERTEX SHADER THAT COMES BEFORE THE LAST ONE IT NEEDS; SV_Position COMES LAST.
  docs_from_headers: docs/api/ AND docs/guide.html ARE WRITTEN BY tools/apidoc.py. NEVER EDIT THEM; RUN IT AFTER CHANGING A PUBLIC HEADER, first_game OR tools/guide.in.html.
  what_needs_a_comment: EVERY PUBLIC TYPE, FREE FUNCTION AND CONSTANT HAS A `///`. MEMBERS, OPERATORS AND name_of NEED NONE.
  blank_line_means: A DECLARATION WITHOUT A COMMENT DIRECTLY UNDER ANOTHER SHARES ITS `///`; A BLANK LINE ENDS THAT; A `///<` IS NEVER SHARED.
  names_in_comments: `type::member` AND `name()` IN A COMMENT MUST EXIST.
  physics_in_a_level: `solid` AND `falling` ARE COMPONENTS; physics_scene READS THEM. ORDER: read_scene, rebuild_and_resolve, begin().
  rules_know_no_window: A GAME'S RULES ARE A LIBRARY OF THEIR OWN, WITHOUT KEYS, CAMERA OR SOUND; main.cpp IS HANDS, EYES AND EARS.
  the_level_can_be_won: A LEVEL HAS ITS AUTHOR'S MARKS (`way N`) IN IT, AND A TEST WALKS ALONG THEM.
  short_taps: A KEY THAT GOES DOWN AND UP BETWEEN TWO FRAMES COUNTS AS DOWN FOR ONE FRAME.
  gpu_lifetime: A GPU OBJECT DIES BEFORE THE DEVICE THAT MADE IT; LET SCOPE DO IT, NEVER A HAND-WRITTEN LIST.
  shader_portability: A SHADER IS DONE WHEN DXC AND glslc BOTH COMPILE IT: ?: TAKES A SCALAR, AND select() IS DXC's ALONE.
  shader_formats: OFFER SDL ONLY THE SHADER FORMATS ON DISK, BECAUSE IT PICKS THE BACKEND FROM THE OFFER.
  pass_description: A PIPELINE DECLARES EVERY ATTACHMENT OF THE PASS IT RUNS IN, USED OR NOT.
  publish_complete: SHARED STATE MUST MAKE SENSE AT EVERY UNLOCK, NOT ONLY AT THE END OF THE FUNCTION.
  file_counts: A COUNT FROM A FILE IS BOUNDED BEFORE IT SIZES ANYTHING.
  headless_time: A HEADLESS FRAME IS ONE FIXED STEP LONG; THE FIRST SHOWS t = 0.
  gltf_material: *** A VALUE IS A FACTOR TIMES A TEXEL; THE SLOT DECIDES THE COLOUR SPACE; OCCLUSION DIMS THE SKY AND NEVER THE SUN.
  index_ceiling: SIXTEEN BITS LIMIT A DRAW AND NOT A MODEL: CUT IT, AND CHECK THE CEILING ON WHAT COMES OUT.
  gltf_rotation: A FILE ROTATION IS x, y, z, w AND BECOMES A quat ONLY THROUGH quat_from_xyzw.
  gltf_skeleton: EVERY NODE ABOVE A JOINT IS A JOINT, THE FILE'S INVERSE BINDS WIN, AND ABSENT MEANS IDENTITY.
  curve_import: A FILE CURVE BECOMES OURS BY SPLITTING TO A TENTH OF reduce's TOLERANCE, JUDGED AT SEVEN PROBES AND NEVER AT THE MIDPOINT.
  compute_layout: A COMPUTE SHADER'S UNIFORMS ARE b[n] IN space2; READ-ONLY STORAGE IS t[n] IN space0, READ-WRITE IS u[n] IN space1 AND IS BOUND WHEN THE PASS BEGINS.
  storage_rows: A STORAGE STRUCT IS 16-BYTE ROWS — EVERY float3 FOLLOWED BY EXACTLY ONE SCALAR, OR A float4 — BECAUSE TWO COMPILERS PAD ANYTHING ELSE TWO WAYS.
  cycle: cycle IS A BUFFER'S LOAD OP: true ONLY FOR A PASS THAT OVERWRITES WHAT IT WRITES; A BUFFER A PASS READS AND WRITES IS NEVER CYCLED.
  gpu_random: A RANDOM NUMBER ON THE GPU IS A HASH OF A NAME (pcg_hash OF A SERIAL, unit_float OF ITS TOP 24 BITS), NEVER THE NEXT VALUE OF A SEQUENCE.
  float_contract: A GPU COMPUTATION IS HELD TO ITS CPU SPECIFICATION EXACTLY ON INTEGERS AND DECISIONS, AND WITHIN A STATED TOLERANCE ON FLOATS.
  quat: w FIRST, w = cos(theta/2), SANDWICH q v conj(q), q*p MEANS "DO p THEN q".
  clip: A CLIP IS A FUNCTION FROM TIME TO POSE, AND IT HAS NO STATE.
  contact: *** THE ARITHMETIC IS IN VELOCITY, AND A COLLISION IS AN EVENT RATHER THAN AN INTERVAL.
  solver: *** THE LOOP IS SEVEN STAGES AND THREE OF THE ORDERINGS ARE LAW.
  joint: *** A CONSTRAINT IS A ROW AND TWO BOUNDS, AND C >= 0 IS THE SATISFIED SIDE.
  swing_twist: *** q = swing * twist, TWIST FIRST, ABOUT THE BONE.
  ragdoll: *** EVERY BODY HAS EXACTLY ONE OWNER.
  cast: *** A CAST IS NEWTON'S METHOD ON A CONVEX DISTANCE, STEPPED FROM GJK'S LOWER BOUND.
  character: *** A CHARACTER IS A QUESTION, NOT A BODY.
  ray: A RAY HAS AN END: t IS A FRACTION OF ITS DISPLACEMENT, AS IN cast; A FILTER ERRS TOWARD "MAYBE".
  query: *** THE GRID IS BUILT AT THE END OF THE STEP, AND A QUERY IS const WITH NO SCRATCH.
  mesh_collider: *** A MESH IS A STATIC ONE-SIDED SHEET, WELDED BEFORE IT IS LINKED, AND ITS NORMALS ARE CLAMPED TO THE WEDGE.
  integrator: *** SEMI-IMPLICIT (SYMPLECTIC) EULER IS THE DEFAULT, AND EXPLICIT EULER IS NEVER CORRECT.
  audio: *** ENERGY ADDS, AMPLITUDES DO NOT.
  skinning: A SKINNING MATRIX IS `model_from_model`, AND EVERYTHING FOLLOWS FROM THAT.
  slerp: THE FORMULA IS a (a^-1 b)^t AND IT IS NOT ABOUT QUATERNIONS.
  euler: INTRINSIC Y-X-Z, ACTIVE, RIGHT-HANDED, RADIANS — and the whole point is that this line exists.
  plane: COMPLEX NUMBERS ARE THE PLANE'S ROTATIONS, AND THE ROTOR IS NOT ONE.
  renderable: THE ENGINE DEFINES A COMPONENT WHEN, AND ONLY WHEN, AN ENGINE SYSTEM READS IT.
  boom: A PARENTED CAMERA IS NOT A FOLLOW CAMERA, AND THE ALGEBRA HAS ONE TRAP.
  local_light: INTENSITY IS THE IRRADIANCE AT ONE METRE, SO A LAMP OF INTENSITY pi AT 1 m IS THE ENGINE'S SUN.
  perspective_bias: UNDER A CAMERA WITH A POSITION, 6.8's BIAS GOES THROUGH THE DEPTH CURVE, WITH THE AXIAL SLOPE, OVER A ROUNDING FLOOR.
  cube_face: A CUBE FACE'S CAMERA IS A MIRROR — rows (u, -v, -major), determinant -1 — NEVER look_at.
  guard_band: NEAR-CLIPPED IS FINITE, NOT SMALL: CLIP AT +-7936 px WHEN A POLYGON LEAVES THE BAND, NEVER CLAMP.
  storage: A LIST SIZED BY THE SCENE IS A STORAGE BUFFER, AND ITS COUNT IS SET BY WHOEVER BINDS IT.
  frustum: SIX PLANES, FROM THE ROWS OF clip_from_world, NEVER FROM A CAMERA.
  conservatism: CONSERVATIVE IN TWO DIRECTIONS, AND ONLY ONE IS ALLOWED TO BE WRONG.
  antialias: LESSON 6.14. TWO PROBLEMS SHARE THE NAME AND THE POPULAR CURE FIXES ONE.
  msaa: LESSON 6.14, AND EVERY FIELD WAS CHECKED AGAINST SDL_gpu.h RATHER THAN ASSUMED.
  bloom: LESSON 6.13. THE THRESHOLD IS IN EXPOSURE-CORRECTED LIGHT AND THE COMPOSITE IS BEFORE THE CURVE — both are physics rather than taste, and both are measured (324 vs 32 clipped pixels; 4,064 of 4,096 changed by an exposure mismatch…
  hdr: LESSON 6.12. THE ENGINE HAD NO HDR BUG — IT WAS AVOIDING THE QUESTION BY CONSTRUCTION, and the two choices that held the lid on are both on record: `k_reference_irradiance` = pi (6.2, so a white surface renders at exactly 1.0) an…
  transparency: LESSON 6.11. ALPHA IS COVERAGE — THE FRACTION OF THE PIXEL'S AREA A SURFACE OCCUPIES — NOT OPACITY, AND NEVER A QUANTITY OF LIGHT.
  actions: AN ACTION IS A NAME; A BINDING MAPS A SIGNAL ONTO IT; A FRAME PUBLISHES THE VALUE.
  concepts: DEPEND ON A SHAPE, NOT A TYPE — first use of a C++20 concept in the course, 5.10, and it was forced by a test that could not otherwise exist.
  hierarchy: THE MATHS WAS FREE; THE ORDER WAS THE LESSON.
  camera: A CAMERA IS AN ENTITY, NOT A KIND OF THING.
  measurement: A/B TIMING HAS FOUR RULES AND engine/core/bench.hpp IS THEM.
  assets: AN ASSET IS FOUND BY NAME, LOADED ONCE, AND EXPLICITLY UNLOADED.
  handles: A REFERENCE INTO THE ENGINE IS AN INDEX PLUS A GENERATION, NEVER A POINTER.
  logging: TWO AXES, NEVER ONE. A CATEGORY says WHO is speaking (a noun, a part of the program); a PRIORITY says HOW MUCH IT MATTERS.
  assertions: AN ASSERTION IS NOT AN ERROR, and one question separates them: COULD A CORRECT PROGRAM, ON A WORKING MACHINE, ENCOUNTER THIS?
  errors: THE ENGINE HAD ALREADY CONVERGED ON THE ANSWER TWICE.
  surfaces: THE SURFACE IS CHOSEN BEFORE ANYTHING EXISTS, in app_config, because by the time you could regret it the window already belongs to somebody.
  samplers: A SAMPLER IS AN OBJECT, WHICH IS THE WHOLE DIFFERENCE FROM 3.9.
  interleave: INTERLEAVED BY DEFAULT, HYBRID IN PRODUCTION, AND BOTH NUMBERS ARE MEASURED on our 1,225-vertex torus with 64-byte lines.
  instancing: ONE ENUM VALUE. input_rate = _INSTANCE instead of _VERTEX; same buffer type, same usage bit, same SDL_BindGPUVertexBuffers, same attributes at ordinary locations.
  pipelines: EVERY PIECE OF RENDER STATE, IN ONE IMMUTABLE OBJECT — 9 top-level fields, 53 expanded, which is exactly the count 4.1 predicted from fill_style.
  shaders: ONE SOURCE, THREE BINARIES, AND SPIR-V IN THE MIDDLE.
  world: right-handed, Y-up, -Z forward
  clip: left-handed, +Y up, z in [0,1] (SDL_GPU-fixed; projection absorbs the flip) sw-rasterizer: targets SDL_GPU's exact NDC (Module 4 port = API change, not maths change)
  matrices: column vectors, v' = M*v, COLUMN-MAJOR storage.
  depth: DEVICE DEPTH, in [0,1], 0 = NEAR, 1 = FAR.
  clipping: NEAR PLANE ONLY, IN CLIP SPACE, BEFORE THE DIVIDE.
  culling: FROM THE SIGN OF THE SCREEN-SPACE SIGNED AREA, in the rasterizer, at the front of fill_triangle.
  interpolation: BARYCENTRIC INTERPOLATION PROMISES ONE THING — the unique AFFINE function of the PIXEL POSITION agreeing with three corner values.
  homogeneous: w SAYS WHAT KIND OF THING THIS IS.
  spaces: A COORDINATE IS THREE FLOATS AND A ROOM.
  transform: struct { vec3 position; mat3 rotation; vec3 scale{1,1,1}; }.
  projection: perspective(fovy, aspect, near, far) -> CLIP space.
  viewport: NDC -> framebuffer pixels + depth, the LAST hop of the chain (2.11).
  meshes: INDEXED GEOMETRY (2.12).
  winding: CCW = front, cull back (per-pipeline state; set explicitly every time)
  units: 1 unit = 1 metre; radians internally; linear colour in the renderer axis colours: x/y/z = red/green/blue (every diagram, no exceptions)
  sdl3: FetchContent, pinned GIT_TAG release-3.4.12 (main is 3.5.0 but unreleased); target SDL3::SDL3; SDL_TEST_LIBRARY OFF sdl3-api: bool SDL_Init / bool SDL_PollEvent; SDL_CreateWindow(title,w,h,flags) — no x/y; SDL_CreateRenderer(wind…
  framebuffer: row-major, index = y*width + x.
  colour: stored channel values are sRGB-ENCODED, not light.
  vec2: an ARROW — direction and length, NO position.
  collision: a discrete overlap test answers about an INSTANT; collision is a fact about an INTERVAL.
  reflect: reflect(v,n) = v - 2*dot(v,n)*n, derived as "subtract the shadow twice".
  determinism: same binary + machine + seed + inputs + STEP SIZE.
  lines: endpoint-INCLUSIVE at BOTH ends (so a rectangle's corners close).
  triangles: edge_function(a,b,p) = (bx-ax)(py-ay) - (by-ay)(px-ax) = z of the 2-D cross product = dot(P-A, perpendicular(B-A)).
  assets: GEOMETRY FROM DISK IS DATA, AND DATA GETS CHECKED.
  lighting: IN WORLD SPACE, PER VERTEX, IN LINEAR LIGHT.
  specular: THE FIRST VIEW-DEPENDENT TERM IN THE COURSE.
  shading: TWO INDEPENDENT AXES, and 3.8 exists because 3.6 shipped them as one enum.
  varyings: vertex = position + VARYINGS as of 3.8.
  barycentric: w_i = area of the sub-triangle OPPOSITE v_i, over the total.
  interpolation: a(P) = w0*a0 + w1*a1 + w2*a2.
  shaders: HLSL -> SDL_shadercross (3.0.0-preview) -> SPIR-V/DXIL/MSL [Module 4+]
  cpp: C++20, no exceptions/RTTI in core, snake_case, private members trailing _, .hpp + #pragma once, [[nodiscard]], -Wall -Wextra // /W4, all warnings fixed
  build: CMake >= 3.24, out-of-source (build/), 64-bit; two phases (configure, build); Debug build = -DCMAKE_BUILD_TYPE=Debug (adds -g); sources listed explicitly (never file(GLOB)); target_include_directories(engine PRIVATE src) state-bl…
  textures: A TEXEL IS A SAMPLE, NOT A SQUARE — its value lives at (i + 0.5)/N.
  measurement: THREE INSTRUMENTS, THREE QUESTIONS (3.10).
  amdahl: speedup = 1/((1-p) + p/s); s -> infinity gives 1/(1-p) and no more.
  cache: MEASURE THE CLIFF, DO NOT ASSERT IT.
  divergence: A WARP RUNS BOTH SIDES OF A BRANCH ITS LANES DISAGREE ABOUT, with the inactive lanes MASKED.
  quads: FRAGMENTS ARE SHADED IN ALIGNED 2x2 BLOCKS, ALWAYS.
  traversal: fill_style::traverse {scanline, quad, quad_debug}, defaulting to SCANLINE — what a CPU rasterizer should do, and what every measurement before 4.1 was taken against.
  measurement: A REFACTOR'S PERFORMANCE CLAIM NEEDS THE SAME CONTROL AS A FEATURE'S.

curriculum: 115 lessons, ~857 h (measured; was ~510), 10 modules   (reshaped 2026-09-08 — see `roadmap:`)
  M0:6  M1:8  M2:12  M3:10  M4:9  M5:12  M6:21  M7:9  M8:14  M9:14   (the 2026-12-28 counts: 6.19 and
  9.5 planned, old 9.5-9.13 now 9.6-9.14)
  (reshapes and their reasons: state/curriculum.md)

completed:
  - 0.1  What a Game Engine Actually Is
  - 0.2  How This Course Works
  - 0.3  Setting Up Your Toolchain
  - 0.4  CMake From Zero
  - 0.5  Your First Window
  - 0.6  Reading Headers & the Debugger
  ===> MODULE 0 COMPLETE <===
  - 1.1  Events, Properly
  - 1.2  Input: State vs Events
  - 1.3  Frames, Delta Time, and Why Naive Loops Lie
  - 1.4  The Fixed Timestep with Interpolation, Derived
  - 1.5  The Framebuffer: Your First Owned Pixels
  - 1.6  Colour, and an Honest Teaser of sRGB
  - 1.7  2D Vectors, Geometrically
  - 1.8  Checkpoint: Pong
  ===> MODULE 1 COMPLETE <===
  - 2.1  Lines: DDA, then Bresenham
  - 2.2  The Triangle: Edge Functions
  - 2.3  Barycentric Coordinates from Signed Areas
  - 2.4  Interpolating Attributes Across a Triangle
  - 2.5  Matrices as Basis Transforms
  - 2.6  Building mat4 by Hand
  - 2.7  Homogeneous Coordinates and What w Really Means
  - 2.8  The Space Chain: Model to World
  - 2.9  The View Matrix: Deriving Look-At
  - 2.10 Perspective from Similar Triangles
  - 2.11 The Viewport Transform
  - 2.12 MILESTONE: A Spinning Wireframe Mesh  (**Module 2 complete**)
  ===> MODULE 2 COMPLETE <===
  - 3.1  The Painter's Problem and the Z-Buffer
  - 3.2  Perspective-Correct Interpolation
  - 3.3  Near-Plane Clipping
  - 3.4  Back-Face Culling
  - 3.5  A Hand-Rolled OBJ Loader
  - 3.6  Normals and Lambert's Cosine Law
  - 3.7  Specular and Blinn-Phong
  - 3.8  Flat, Gouraud and Per-Pixel Shading
  - 3.9  Texture Mapping and Bilinear Filtering
  - 3.10 Profiling, and the Module 3 Capstone
  ===> MODULE 3 COMPLETE — Stage A (the CPU software rasterizer) is DONE <===
  - 4.1  How GPUs Actually Work
  - 4.2  The SDL_GPU Mental Model
  - 4.3  The Shader Toolchain
  - 4.4  The First Triangle
  - 4.5  Vertex Buffers and Layouts
  - 4.6  Uniform Data and the Matrix Upload
  - 4.7  Textures, Samplers, and Depth
  - 4.8  Porting the Module-3 Scene
  - 4.9  Debugging a Frame with RenderDoc
  ===> MODULE 4 COMPLETE — Stage B (the SDL_GPU renderer) draws the scene <===
  - 5.1  The Refactor: Engine, Demos, and the Public API
  - 5.2  The Platform and Application Layer
  - 5.3  Logging, Assertions, and Errors Without Exceptions
  - 5.4  Handles: Generational Indices
  - 5.5  The Asset System v1
  - 5.6  Data-Oriented Design: Why Scene Trees Creak
  - 5.7  An ECS from Scratch: Storage Design
  - 5.8  The ECS Runtime
  - 5.9  Transform Hierarchy and the Camera System
  - 5.10 Input Mapping: Actions, Not Keycodes
  - 5.11 Dear ImGui and the Debug Draw System
  - 5.12 Checkpoint: A Small 3D Game on the Public API
  ===> MODULE 5 COMPLETE — 12 lessons, ~62 h <===
  - 6.1  Linear and sRGB: The Gamma Lesson
  - 6.2  Radiometry-Lite: What a BRDF Is
  - 6.3  Microfacet Theory
  - 6.4  Cook–Torrance PBR, Derived
  - 6.5  A Material System
  - 6.6  glTF 2.0 Loading
  - 6.7  Normal Mapping and the TBN Derivation
  - 6.8  Shadow Mapping: Bias, Acne, and PCF
  - 6.9  Cascaded Shadow Maps
  - 6.10 Mipmaps, LOD, and Anisotropic Filtering
  - 6.11 Transparency: Alpha Modes, Blending, and Draw Order
  - 6.12 HDR and Tonemapping
  - 6.13 Bloom and the Post-Processing Stack
  - 6.14 Antialiasing: Geometric and Shading
  - 6.15 Skybox and Image-Based Lighting
  - 6.16 Frustum Culling and Instanced Submission
  - 6.17 A Lightweight Frame Graph
  - 6.17b Local Lights: Point and Spot, and Their Shadows   (inserted; written 2026-09-28, after 8.13)
  - 6.18 Text and 2D Overlay Rendering
  - 6.18b Compute Shaders: GPU Particles   (inserted; written 2026-09-29, after 8.13)
  - 6.19 The Rest of a Material   (inserted; written 2026-12-28, after 8.14)
  ===> MODULE 6 COMPLETE — 21 lessons, ~177 h. <===
  - 7.1  Euler Angles and Their Pathologies
  - 7.3  Complex Numbers Rotate the Plane
  - 7.2  Axis-Angle and Rodrigues' Rotation Formula
  - 7.4  Quaternions, Derived
  - 7.5  Slerp, and the Storage Swap
  - 7.6  Skeletal Animation: The Skinning Math
  - 7.7  Sampling and Blending Animations
  - 7.7b Animated Characters from glTF: Skins and Clips   (inserted; written 2026-09-30, after 8.13)
  - 7.8  SDL3 Audio: Streams, Mixing, and 3D Sound
  ===> MODULE 7 COMPLETE — 9 lessons, ~80 h (measured); complete again after 7.7b. <===
  - 8.1  Integrators: Why One Explodes
  - 8.3  Angular Dynamics: Torque and the Inertia Tensor
  - 8.2  Forces, Gravity, and Linear Rigid Bodies
  - 8.4  Collision Primitives: Spheres, AABBs, OBBs, and the SAT
  - 8.5  GJK: Convex Distance from a Support Function
  - 8.6  EPA: Penetration Depth
  - 8.7  Contact Manifolds and Persistence
  - 8.8  Broadphase: A Uniform Grid
  - 8.12 Ragdolls: Joints on a Skeleton
  - 8.11 Constraints and Joints: Hinge and Ball-Socket
  - 8.10 Sequential Impulses: Warm Starting, Islands, and Sleeping
  - 8.9  Impulse Response: Restitution and Friction
  - 8.13 A Character Controller
  - 8.14 Scene Queries and a Static Mesh Collider   (written 2026-12-28, after 7.7b)
  - 9.1 Hardening the Build
  - 9.2 A Testing Strategy for Engine Code
  - 9.3 Multithreading: Data Hazards and Safety Rules
  - 9.4 A Job System
  - 9.5 The Renderer, Assembled
  - 9.6 CPU and GPU Profiling: Case Studies
  - 9.7 Custom Allocators: Arena and Pool
  - 9.8 Serialization and a Scene Format
  - 9.9 Hot Reloading
  - 9.10 The Editor: Hierarchy and Inspector
  - 9.11 Transform Gizmos
  - 9.12 Packaging and Distribution
  - 9.13 Documentation
  - 9.14 Capstone: Lamplighter
  ===> MODULE 8 COMPLETE — 14 lessons, ~160 h. Physics built, none imported. <===
  (2026-09-27: 6.17b, 6.18b, 7.7b and 8.14 were inserted into Modules 6–8. 6.17b landed
   2026-09-28 and 6.18b 2026-09-29, completing Module 6 again; 7.7b landed 2026-09-30,
   completing Module 7 again; 8.14 landed 2026-12-28, completing Module 8 again.)

capabilities:   (the first headline of each lesson, verbatim; every entry in full:
                 state/capabilities.md)
  - 9.14 A GAME ON THE PUBLIC API: LAMPLIGHTER. AND physics_scene, figure, SHORT TAPS.
  - 9.13 A REFERENCE OF EVERY PUBLIC NAME, MADE FROM THE HEADERS, AND A GUIDE FOR NEWCOMERS.
  - 9.12 A PACKAGE FOR SOMEBODY ELSE, ON THREE SYSTEMS, AND A TEST THAT TRIES IT.
  - 9.11 HANDLES IN THE PICTURE: PICK, MOVE, TURN, SCALE; LINES ON THE CARD.
  - 9.10 AN EDITOR IN THE RUNNING PROGRAM: TREE, INSPECTOR, UNDO, COPY AS TEXT, PLAY AND STOP.
  - 9.9 LEVELS, MODELS, PICTURES AND SHADERS CHANGE WHILE THE PROGRAM RUNS.
  - 9.8 A WORLD AS A TEXT FILE, COMPONENTS DESCRIBED AS DATA, AND A SAVE THAT NEVER LOSES THE OLD FILE.
  - 9.7 AN ARENA AND A BLOCK POOL, WATCHED BY THE SANITIZER, AND JOBS THAT ASK THE HEAP FOR NOTHING.
  - 9.6 EVERY PROGRAM CAN SHOW WHAT ITS THREADS DID WHEN, AND THE RENDERER NO LONGER DIVIDES POINTERS.
  - 9.5 MODULE 6 IN ONE FRAME: world_renderer DRAWS A REGISTRY ON THE CARD, AND HAS TESTS THAT LOOK AT PIXELS.
  - 9.4 A JOB SYSTEM, AND THE SOFTWARE RENDERER ON EVERY THREAD, BIT FOR BIT THE SAME.
  - 9.3 A MIXER IN WHICH NEITHER THREAD WAITS, AND A RULE FOR EVERY OTHER PART OF THE ENGINE.
  - 9.2 A TEST SUITE THAT IS GREEN WHEN NOTHING IS WRONG: 76 TESTS, 12 PICTURES, 50 PLANTED BUGS.
  - 9.1 THE BUILD KEEPS THE RULES THE DOCUMENTS ONLY STATED, ON FOUR TOOLCHAINS.
  - 8.14 THE WORLD CAN BE ASKED — RAY, SWEPT SHAPE, OVERLAP — AND THE LEVEL CAN BE A TRIANGLE MESH.
  - 8.13 THE ENGINE HAS A CHARACTER CONTROLLER, AND A SHAPE CAST ANY GAMEPLAY CODE CAN USE.
  - 8.12 THE ENGINE HAS RAGDOLLS, AND HANDS A CHARACTER TO THE SOLVER AND BACK.
  - 8.11 THE ENGINE HAS JOINTS, IN THE SAME LOOP AS CONTACTS.
  - 8.10 THE ENGINE CAN HOLD A STACK UP, PARTITION A LEVEL, AND STOP SIMULATING THE PARTS OF IT THAT ARE NOT DOING ANYTHI…
  - 8.9 THE ENGINE CAN RESOLVE A CONTACT, which is the first thing in phys/ that changes the world rather than describing…
  - 8.8 THE ENGINE CAN FIND CANDIDATE PAIRS IN A SCENE OF THOUSANDS OF BODIES WITHOUT TESTING EVERY PAIR, and can prove i…
  - 8.5 THE ENGINE CAN MEASURE THE DISTANCE BETWEEN ANY TWO CONVEX SHAPES and hand back the two surface points that reali…
  - 8.4 THE ENGINE KNOWS HOW BIG THINGS ARE, and can answer "are these two touching, and if so how do I fix it?" for ever…
  - 8.3 THE ENGINE CAN TURN.
  - 8.2 THE ENGINE HAS BODIES, and can be told what is pushing on what.
  - 8.1 THE ENGINE CAN ADVANCE A STATE THROUGH TIME, and can say whether the step size you chose is one that works.
  - 7.8 THE ENGINE CAN HEAR.
  - 6.19 A MODEL SOMEBODY ELSE MADE LOOKS THE WAY THEY MADE IT, AT ANY SIZE.
  - 7.7b THE ENGINE CAN PLAY A CHARACTER IT DID NOT BUILD.
  - 7.7 THE ENGINE CAN PLAY RECORDED MOTION.
  - 7.6 THE ENGINE CAN DEFORM A SURFACE, which is categorically not what 5.9's hierarchy does: that PLACES objects, and t…
  - 7.5 THE ENGINE CAN BLEND TWO ORIENTATIONS, AND IT STORES THEM AS FOUR FLOATS.
  - 7.4 THE ENGINE CAN WRITE DOWN A ROTATION OF SPACE IN FOUR FLOATS.
  - 7.3 THE ENGINE CAN COMPOSE A ROTATION BY MULTIPLYING, AND INTERPOLATE ONE.
  - 7.2 THE ENGINE CAN NAME THE SINGLE TURN A ROTATION IS, AND TRAVEL IT.
  - 7.1 THE ENGINE CAN BE TOLD AN ORIENTATION IN THREE NUMBERS.
  - 6.18b THE ENGINE CAN COMPUTE, AND A SIMULATION CAN LIVE ON THE GPU WITHOUT EVER COMING BACK.
  - 6.18 THE ENGINE CAN SAY SOMETHING.
  - 6.17b THE ENGINE HAS LAMPS, AND EACH ONE CAN CAST A SHADOW.
  - 6.17 THE FRAME IS A DECLARATION, AND FOUR FACTS STOPPED BEING MAINTAINED.
  - 6.16 THE ENGINE DECIDES WHAT NOT TO DRAW, AND DRAWS THE REST IN FEWER CALLS.
  - 6.15 AN ENVIRONMENT LIGHTS THE SCENE AND IS THE SKY BEHIND IT, ON BOTH RENDERERS.
  - 6.14 ANTIALIASING, BOTH KINDS, AND THE HONEST ACCOUNT OF WHAT EACH REACHES.
  - 6.13 A BLOOM IN BOTH RENDERERS, AND THE TWO QUESTIONS 6.12 DEFERRED, ANSWERED.
  - 6.12 AN HDR PIPELINE IN BOTH RENDERERS, AND THE LIGHT-UNITS DEBT PAID.
  - 6.11 TRANSPARENCY IN BOTH RENDERERS, AND THE LAST SILENT GAP IN THE glTF IMPORTER CLOSED.
  - 6.10 MIPMAPPING IN BOTH RENDERERS, AND A DEBT OF SIX PROMISES CLEARED.
  - 6.9 CASCADED SHADOW MAPS IN BOTH RENDERERS, AND AN AUDIT 6.8 PASSED.
  - 6.8 SHADOWS IN BOTH RENDERERS, FROM A BIAS THAT IS DERIVED RATHER THAN TUNED.
  - 6.7 PER-PIXEL NORMALS IN BOTH RENDERERS, AND THE GOLDEN STILL DID NOT MOVE.
  - 6.6 THE ENGINE READS glTF 2.0, AND THE GOLDEN STILL DID NOT MOVE.
  - 6.5 THE ENGINE HAS A MATERIAL, AND THE GOLDEN DID NOT MOVE.
  - 6.4 THE ENGINE HAS A PHYSICALLY-BASED BRDF, LIVE IN BOTH RENDERERS.
  - 6.3 THE ENGINE HAS A STORY ABOUT WHAT A SURFACE IS, AND IT CAN BE CHECKED.
  - 6.2 THE SHADING EQUATION HAS UNITS, AND THEY ARE SEPARABLE.
  - 6.1 THE ENGINE'S OUTPUT STAGE IS CORRECT ON BOTH SURFACES.
  - 5.12 THE ENGINE HAS A GAME BUILT ON IT, BY SOMEBODY STANDING OUTSIDE.
  - 5.11 THE ENGINE CAN DRAW WHAT IT IS THINKING, AND BE ASKED QUESTIONS.
  - 5.10 THE ENGINE CAN BE TOLD WHAT THE PLAYER MEANT.
  - 5.9 THE ENGINE HAS A TRANSFORM HIERARCHY AND A CAMERA THAT IS AN ENTITY.
  - 5.8 THE ENGINE HAS AN ECS, AND IT IS ABOUT 400 LINES OF LOGIC.
  - DESIGN 5.7: THE ECS STORAGE QUESTION IS ANSWERED, WITH EVIDENCE ATTACHED, AND NO ENGINE CODE CHANGED.
  - PERF 5.6: THE ENGINE CAN TIME TWO THINGS FAIRLY.
  - ASSET 5.5: THE ENGINE CAN FIND, SHARE AND FREE THE THINGS IT DRAWS.
  - ARCH 5.4: NOTHING IN THE ENGINE HOLDS A BORROWED POINTER TO GEOMETRY ANY MORE.
  - DIAG 5.3: THE ENGINE CAN BE TURNED DOWN.
  - ARCH 5.2: A PROGRAM NO LONGER HAS TO SAY HOW TO START.
  - ARCH 5.1: THE ENGINE HAS AN OUTSIDE.
  - gfx 4.9: THE ENGINE IS DEBUGGABLE.
  - gfx 4.8: THE ENGINE DRAWS A SCENE, not a thing.
  - gfx 4.7: THE ENGINE CAN HIDE SURFACES AND PAINT THEM.
  - gfx 4.6: THE CAMERA CAN MOVE.
  - gfx 4.5: THE ENGINE CAN DRAW A REAL MESH, MANY TIMES.
  - gfx 4.4: THE ENGINE CAN DRAW.
  - gfx 4.3: THE ENGINE CAN LOAD A SHADER.
  - gfx 4.2: THE ENGINE CAN TALK TO A GPU.
  - gfx 4.1: THE RASTERIZER CAN IMITATE THE HARDWARE, AND COUNT WHAT THAT COSTS.
  - core 3.10: THE ENGINE CAN MEASURE ITSELF.
  - gfx 3.9: COLOUR FROM DATA.
  - gfx 3.6: LIGHT. face_shade's five-step ramp indexed by TRIANGLE NUMBER is retired to a key; surfaces now respond to w…
  - gfx 3.5: GEOMETRY FROM DISK.
  - gfx 3.4: BACK-FACE CULLING.
  - gfx 3.3: NEAR-PLANE CLIPPING.
  - gfx 2.12: src/gfx/mesh.hpp (header-only, NEW) — struct mesh (two spans) + triangle_count(), plus cube_mesh() (8 verts…
  - gfx 2.11: src/gfx/viewport.hpp (header-only, NEW) — struct viewport {x,y,w,h, min_depth,max_depth} mirroring SDL_GPUV…
  - maths 2.10: src/math/vec4.hpp gains perspective_divide(v) = v/v.w — a SEPARATE named function from xyz() (which still…
  - maths 2.9: src/math/vec3.hpp gains cross(a,b) (constexpr; the deferral comment is REVISED — cross now belongs to 2.9,…
  - maths 2.8: src/math/transform.hpp (header-only, NEW) — struct transform { position; rotation(mat3); scale{1,1,1}; } a…
  - maths 2.7: vec4 gains point(v) [w=1] and direction(v) [w=0] as NAMED CONSTRUCTORS — prefer them over to_vec4 everywhe…
  - raster 2.4: is_top_left is now PUBLIC (interpolation has to UNDO the bias, so the rule producing it must be inspectab…
  - demo 2.6: [Tab] now cycles FIVE demos — cube (2.6) / basis (2.5) / triangles / lines / Pong.
  - demo 2.5: [Tab] now cycles FOUR demos — basis (2.5) / triangles (2.2-2.4) / lines (2.1) / Pong (1.8).
  - (39 earlier entries, Modules 0-3, predate lesson tags; they close state/capabilities.md)

decisions:   (headlines; full: state/decisions.md)
  found-by-linux: THE FIRST RUN ON LINUX FOUND ELEVEN DEFECTS A MAC COULD NOT SHOW, AND THE STUDENT'S TREE A TWELFTH; ALL FIXED, AND CI NOW RUNS WHAT FOUND THEM.
  found-by-77b: A REAL EXPORTER AND THE SPECIFICATION REFUTED THREE 7.6 CHECKS, ONE 6.6 SENTENCE AND TWO OF 7.7's FOUR PREDICTIONS; ALL CORRECTED IN PLACE, WITH MARKED NOTES ON THE EARLIER PAGES.
  pending-code-corrections: ONE ENGINE COMMENT IS STILL WRONG (IN frustum.cpp), AND THE NEXT LESSON THAT LISTS IT WHOLE CORRECTS IT. (gpu_scene.cpp's two: corrected by 6.17b.)
  found-by-618b: 6.18b CORRECTED ONE SHIPPED CLAIM (blend_add "commutative and associative") IN FOUR PLACES, GAVE MODULE 6 THE PROJECT TREE IT NEVER HAD, AND FOUND THE 5.12 LINT WAS NEVER CARRIED INTO MODULE 6's PINS.
  found-by-617b: 6.17b FOUND FOUR DEFECTS OUTSIDE ITS SCOPE, AND FIXING THEM FOUND THREE MORE; ALL SEVEN WERE FIXED THE SAME DAY, EACH IN ITS OWN COMMIT, TEST FIRST.
  shipped-lesson-fixes: *** A LATER LESSON THAT FIXES AN EARLIER LESSON'S ENGINE CODE SHIPS THE FIX IN ITS OWN LISTINGS AND TELLS THE STORY; THE EARLIER PAGE STAYS AN ARCHIVE OF WHAT SHIPPED.
  quat-swap-deferred: THE FIELD IS CALLED `rotation` AND ONE CALLER DOES NOT PUT A ROTATION IN IT.
  fill-shot: A RENDER FIGURE KEEPS THE PROGRAM'S OWN BACKGROUND.
  builder-byte-count: 46 OF 47 BUILDERS PRINT A CHARACTER COUNT AND CALL IT BYTES.

files:   (paths only, from `git ls-files`; commentary: state/files.md)
  /: .clang-format, .gitattributes, .gitignore, ARCHITECTURE.md, CHANGELOG.md, CLAUDE.md,
     CMakeLists.txt, LEARNINGS.md, LICENSE, PROMPT.md, README.md, STATE.md
  .github/scripts/: build-shadercross.sh, check-format.sh, run-demos.sh, run-gpu.sh
  .github/workflows/: ci.yml
  assets/: courtyard.glb, cube.bin, cube.gltf, cube.obj, lamplighter.scene, lantern.glb,
     mannequin.glb, quirks.obj, shapes.glb, torus.obj, twisted.obj, uv_grid.png, world.scene
  assets/fonts/: Karla-Regular.ttf, OFL.txt
  cmake/: BuildRules.cmake, EngineHelpers.cmake, Package.cmake, Shaders.cmake
  demos/: CMakeLists.txt
  demos/<name>/main.cpp: audio, bodies, broadphase, character, collector, collide, ecs_swarm, epa,
     first_game, gimbal, gjk, gltf_view, hello_cube, impulse, integrate, joints, manifold,
     mannequin, particles, plane, pong, queries, races, ragdoll, rig, sandbox, spin, stack, world
  demos/common/: demo_scene.cpp, demo_scene.hpp, pong.cpp, pong.hpp
  demos/lamplighter/: game.cpp, game.hpp, main.cpp
  docs/: conventions.html, cpp-style.html, guide.html, index.html, math-toolbox.html
  docs/_template/: README.md, apply-shared.py, build-search-index.py, check-builders.py,
     check-continuity.py, check-curriculum.py, check-page.js, continuity-known.txt,
     estimate-hours.py, lesson-template.html
  docs/_template/tests/: test_checkers.py
  docs/api/: anim-clip.html, anim-import.html, anim-skeleton.html, anim-skin.html,
     asset-asset_store.html, asset-search_path.html, audio-mixer.html, audio-sound.html,
     audio-spatial.html, core-actions.html, core-arena.html, core-assert.html, core-bench.html,
     core-block_pool.html, core-build_tree.html, core-clock.html, core-denormals.html,
     core-file_watcher.html, core-fixed_step.html, core-handle.html, core-input.html,
     core-jobs.html, core-log.html, core-poison.html, core-pool.html, core-profile.html,
     core-save_file.html, core-spsc_queue.html, core-text_tree.html, core-thread_owner.html,
     core-timeline.html, core-user_files.html, ecs-camera.html, ecs-entity.html,
     ecs-hierarchy.html, ecs-name.html, ecs-pool.html, ecs-registry.html, ecs-view.html,
     engine.html, gfx-antialias.html, gfx-blend.html, gfx-bloom.html, gfx-cascade.html,
     gfx-clip.html, gfx-colour.html, gfx-cubemap.html, gfx-cull.html, gfx-debug_draw.html,
     gfx-debug_lines.html, gfx-depth_buffer.html, gfx-draw_order.html, gfx-font.html,
     gfx-frame_graph.html, gfx-framebuffer.html, gfx-frustum.html, gfx-gltf.html,
     gfx-gpu_assets.html, gfx-gpu_buffer.html, gfx-gpu_compute.html, gfx-gpu_debug.html,
     gfx-gpu_device.html, gfx-gpu_lines.html, gfx-gpu_mesh.html, gfx-gpu_overlay.html,
     gfx-gpu_particles.html, gfx-gpu_pipeline.html, gfx-gpu_post.html, gfx-gpu_present.html,
     gfx-gpu_scene.html, gfx-gpu_shader.html, gfx-gpu_shadow.html, gfx-gpu_skybox.html,
     gfx-gpu_texture.html, gfx-gpu_uniform.html, gfx-hdr.html, gfx-image.html,
     gfx-instancing.html, gfx-lens.html, gfx-light.html, gfx-material.html, gfx-mesh.html,
     gfx-microfacet.html, gfx-mipmap.html, gfx-obj.html, gfx-overlay.html, gfx-particles.html,
     gfx-projector.html, gfx-raster.html, gfx-renderable.html, gfx-scene.html, gfx-shadow.html,
     gfx-soft_renderer.html, gfx-texture.html, gfx-viewport.html, gfx-world_renderer.html,
     index.html, math-axis_angle.html, math-bounds.html, math-complex.html, math-euler.html,
     math-mat2.html, math-mat3.html, math-mat4.html, math-quat.html, math-ray.html,
     math-rotation.html, math-transform.html, math-vec2.html, math-vec3.html, math-vec4.html,
     phys-broadphase.html, phys-cast.html, phys-character.html, phys-collide.html,
     phys-constraint.html, phys-convex.html, phys-epa.html, phys-gjk.html, phys-inertia.html,
     phys-integrate.html, phys-manifold.html, phys-mesh_collider.html, phys-query.html,
     phys-ragdoll.html, phys-raycast.html, phys-rigid_body.html, phys-shape.html,
     phys-solver.html, phys-triangle.html, platform-app.html, platform-main.html,
     platform-platform.html, scene-component_types.html, scene-figure.html,
     scene-live_reload.html, scene-physics_scene.html, scene-scene_file.html, ui-debug_ui.html,
     ui-edit_session.html, ui-gizmo.html, ui-pick.html, ui-world_editor.html, ui-world_hands.html
  docs/lessons/: 00-01-what-is-an-engine.html, 00-02-how-this-course-works.html,
     00-03-toolchain.html, 00-04-cmake-from-zero.html, 00-05-first-window.html,
     00-06-headers-and-debugger.html, 01-01-events-properly.html,
     01-02-input-state-vs-events.html, 01-03-delta-time.html, 01-04-fixed-timestep.html,
     01-05-framebuffer.html, 01-06-colour.html, 01-07-vectors-2d.html, 01-08-pong.html,
     02-01-lines.html, 02-02-triangle-edge-functions.html, 02-03-barycentric.html,
     02-04-attribute-interpolation.html, 02-05-matrices.html, 02-06-mat4.html,
     02-07-homogeneous.html, 02-08-space-chain.html, 02-09-view-matrix.html,
     02-10-perspective.html, 02-11-viewport.html, 02-12-wireframe-mesh.html, 03-01-z-buffer.html,
     03-02-perspective-correct.html, 03-03-near-plane-clipping.html, 03-04-back-face-culling.html,
     03-05-obj-loader.html, 03-06-normals-and-lambert.html, 03-07-specular-blinn-phong.html,
     03-08-shading-models.html, 03-09-textures.html, 03-10-profiling-capstone.html,
     04-01-how-gpus-work.html, 04-02-sdl-gpu-model.html, 04-03-shader-toolchain.html,
     04-04-first-triangle.html, 04-05-vertex-buffers.html, 04-06-uniforms.html,
     04-07-textures-and-depth.html, 04-08-porting-the-scene.html, 04-09-renderdoc.html,
     05-01-the-refactor.html, 05-02-platform-layer.html, 05-03-logging-and-errors.html,
     05-04-handles.html, 05-05-asset-system.html, 05-06-data-oriented-design.html,
     05-07-ecs-storage.html, 05-08-ecs-runtime.html, 05-09-transform-hierarchy.html,
     05-10-input-mapping.html, 05-11-imgui-debug-draw.html, 05-12-checkpoint-game.html,
     06-01-linear-and-srgb.html, 06-02-what-a-brdf-is.html, 06-03-microfacet-theory.html,
     06-04-cook-torrance.html, 06-05-material-system.html, 06-06-gltf.html,
     06-07-normal-mapping.html, 06-08-shadow-mapping.html, 06-09-cascaded-shadows.html,
     06-10-mipmaps.html, 06-11-transparency.html, 06-12-hdr-tonemapping.html,
     06-13-bloom-post-stack.html, 06-14-antialiasing.html, 06-15-skybox-ibl.html,
     06-16-frustum-culling.html, 06-17-frame-graph.html, 06-17b-local-lights.html,
     06-18-text-overlay.html, 06-18b-compute-particles.html, 06-19-rest-of-a-material.html,
     07-01-euler-angles.html, 07-02-axis-angle.html, 07-03-complex-numbers.html,
     07-04-quaternions.html, 07-05-slerp.html, 07-06-skeletal-animation.html,
     07-07-sampling-blending.html, 07-07b-gltf-characters.html, 07-08-audio.html,
     08-01-integrators.html, 08-02-forces-and-bodies.html, 08-03-angular-dynamics.html,
     08-04-collision-primitives.html, 08-05-gjk.html, 08-06-epa.html,
     08-07-contact-manifolds.html, 08-08-broadphase.html, 08-09-impulse-response.html,
     08-10-sequential-impulses.html, 08-11-constraints-and-joints.html, 08-12-ragdolls.html,
     08-13-character-controller.html, 08-14-scene-queries.html, 09-01-hardening-the-build.html,
     09-02-testing-strategy.html, 09-03-multithreading.html, 09-04-job-system.html,
     09-05-renderer-assembled.html, 09-06-profiling.html, 09-07-allocators.html,
     09-08-scene-format.html, 09-09-hot-reloading.html, 09-10-editor.html, 09-11-gizmos.html,
     09-12-packaging.html, 09-13-documentation.html, 09-14-capstone.html
  docs/shared/: api.css, course.css, course.js, favicon.svg, first-game.jpg, search-index.js,
     search.js
  engine/: CMakeLists.txt
  engine/include/engine/: engine.hpp
  engine/include/engine/anim/: clip.hpp, import.hpp, skeleton.hpp, skin.hpp
  engine/include/engine/asset/: asset_store.hpp, search_path.hpp
  engine/include/engine/audio/: mixer.hpp, sound.hpp, spatial.hpp
  engine/include/engine/core/: actions.hpp, arena.hpp, assert.hpp, bench.hpp, block_pool.hpp,
     build_tree.hpp, clock.hpp, denormals.hpp, file_watcher.hpp, fixed_step.hpp, handle.hpp,
     input.hpp, jobs.hpp, log.hpp, poison.hpp, pool.hpp, profile.hpp, save_file.hpp,
     spsc_queue.hpp, text_tree.hpp, thread_owner.hpp, timeline.hpp, user_files.hpp
  engine/include/engine/ecs/: camera.hpp, entity.hpp, hierarchy.hpp, name.hpp, pool.hpp,
     registry.hpp, view.hpp
  engine/include/engine/gfx/: antialias.hpp, blend.hpp, bloom.hpp, cascade.hpp, clip.hpp,
     colour.hpp, cubemap.hpp, cull.hpp, debug_draw.hpp, debug_lines.hpp, depth_buffer.hpp,
     draw_order.hpp, font.hpp, frame_graph.hpp, framebuffer.hpp, frustum.hpp, gltf.hpp,
     gpu_assets.hpp, gpu_buffer.hpp, gpu_compute.hpp, gpu_debug.hpp, gpu_device.hpp,
     gpu_lines.hpp, gpu_mesh.hpp, gpu_overlay.hpp, gpu_particles.hpp, gpu_pipeline.hpp,
     gpu_post.hpp, gpu_present.hpp, gpu_scene.hpp, gpu_shader.hpp, gpu_shadow.hpp, gpu_skybox.hpp,
     gpu_texture.hpp, gpu_uniform.hpp, hdr.hpp, image.hpp, instancing.hpp, lens.hpp, light.hpp,
     material.hpp, mesh.hpp, microfacet.hpp, mipmap.hpp, obj.hpp, overlay.hpp, particles.hpp,
     projector.hpp, raster.hpp, renderable.hpp, scene.hpp, shadow.hpp, soft_renderer.hpp,
     texture.hpp, viewport.hpp, world_renderer.hpp
  engine/include/engine/math/: axis_angle.hpp, bounds.hpp, complex.hpp, euler.hpp, mat2.hpp,
     mat3.hpp, mat4.hpp, quat.hpp, ray.hpp, rotation.hpp, transform.hpp, vec2.hpp, vec3.hpp,
     vec4.hpp
  engine/include/engine/phys/: broadphase.hpp, cast.hpp, character.hpp, collide.hpp,
     constraint.hpp, convex.hpp, epa.hpp, gjk.hpp, inertia.hpp, integrate.hpp, manifold.hpp,
     mesh_collider.hpp, query.hpp, ragdoll.hpp, raycast.hpp, rigid_body.hpp, shape.hpp,
     solver.hpp, triangle.hpp
  engine/include/engine/platform/: app.hpp, main.hpp, platform.hpp
  engine/include/engine/scene/: component_types.hpp, figure.hpp, live_reload.hpp,
     physics_scene.hpp, scene_file.hpp
  engine/include/engine/ui/: debug_ui.hpp, edit_session.hpp, gizmo.hpp, pick.hpp,
     world_editor.hpp, world_hands.hpp
  engine/src/anim/: clip.cpp, import.cpp, skeleton.cpp, skin.cpp
  engine/src/asset/: asset_store.cpp, search_path.cpp
  engine/src/audio/: mixer.cpp, sound.cpp, spatial.cpp
  engine/src/core/: actions.cpp, arena.cpp, build_tree.cpp, clock.cpp, denormals.cpp,
     file_watcher.cpp, fixed_step.cpp, input.cpp, jobs.cpp, log.cpp, profile.cpp, save_file.cpp,
     text_tree.cpp, timeline.cpp, user_files.cpp
  engine/src/gfx/: antialias.cpp, blend.cpp, bloom.cpp, cascade.cpp, clip.cpp, colour.cpp,
     cubemap.cpp, debug_draw.cpp, debug_lines.cpp, depth_buffer.cpp, draw_order.cpp, font.cpp,
     frame_graph.cpp, framebuffer.cpp, frustum.cpp, gltf.cpp, gpu_assets.cpp, gpu_buffer.cpp,
     gpu_compute.cpp, gpu_debug.cpp, gpu_device.cpp, gpu_lines.cpp, gpu_mesh.cpp, gpu_overlay.cpp,
     gpu_particles.cpp, gpu_pipeline.cpp, gpu_post.cpp, gpu_present.cpp, gpu_scene.cpp,
     gpu_shader.cpp, gpu_shadow.cpp, gpu_skybox.cpp, gpu_texture.cpp, hdr.cpp, image.cpp,
     instancing.cpp, mesh.cpp, mipmap.cpp, obj.cpp, overlay.cpp, particles.cpp, raster.cpp,
     renderable.cpp, shadow.cpp, soft_renderer.cpp, texture.cpp, world_renderer.cpp
  engine/src/phys/: broadphase.cpp, cast.cpp, character.cpp, collide.cpp, constraint.cpp, epa.cpp,
     gjk.cpp, inertia.cpp, integrate.cpp, manifold.cpp, mesh_collider.cpp, query.cpp, ragdoll.cpp,
     raycast.cpp, rigid_body.cpp, shape.cpp, solver.cpp, triangle.cpp
  engine/src/platform/: app.cpp, platform.cpp
  engine/src/scene/: figure.cpp, live_reload.cpp, physics_scene.cpp, scene_file.cpp
  engine/src/ui/: debug_ui.cpp, edit_session.cpp, gizmo.cpp, pick.cpp, world_editor.cpp,
     world_hands.cpp
  packaging/: Info.plist.in, README.txt.in, old-linux.Dockerfile, split_symbols.cmake
  shaders/: bloom_bright.frag.hlsl, bloom_down.frag.hlsl, bloom_up.frag.hlsl,
     depth_probe.frag.hlsl, depth_probe.vert.hlsl, fullscreen.vert.hlsl, lines.frag.hlsl,
     lines.vert.hlsl, matrix_probe.frag.hlsl, mesh.frag.hlsl, mesh.vert.hlsl, overlay.frag.hlsl,
     overlay.vert.hlsl, particle.frag.hlsl, particle.vert.hlsl, particles_clear.comp.hlsl,
     particles_compact.comp.hlsl, particles_probe.comp.hlsl, particles_step.comp.hlsl,
     scene.frag.hlsl, scene.vert.hlsl, scene_instanced.vert.hlsl, shadow.frag.hlsl,
     shadow.vert.hlsl, skybox.frag.hlsl, skybox.vert.hlsl, texture_probe.frag.hlsl,
     textured.frag.hlsl, textured.vert.hlsl, tonemap.frag.hlsl, triangle.frag.hlsl,
     triangle.vert.hlsl, uniform_probe.frag.hlsl, uniform_probe.vert.hlsl
  tests/: CMakeLists.txt, mutate.py, package.py, shader_linkage.py, teardown.cpp
  tests/build_rules/: casts_down.cpp, control.cpp, indexes_past_the_end.cpp, loses_digits.cpp,
     shadows.cpp, throws.cpp
  tests/game/: lamplighter.cpp
  tests/golden/: bodies.ppm, bumps.ppm, character.ppm, collector.ppm, compare.cpp, courtyard.ppm,
     glass.ppm, hello_cube.ppm, lamplighter.ppm, lamps.ppm, lantern.ppm, mannequin.ppm,
     ragdoll.ppm, run.cmake, sandbox.ppm, world.ppm
  tests/gpu/: renderer.cpp
  tests/unit/: anim.cpp, assets.cpp, audio.cpp, check.hpp, core.cpp, editor.cpp, gfx.cpp,
     gizmo.cpp, main.cpp, math.cpp, phys.cpp, play.cpp, raster.cpp, scene.cpp, threads.cpp
  tools/: apidoc.py, cpp_reader.py, guide.in.html, test_cpp_reader.py
  memory/: 63 dated session logs (memory/YYYY-MM-DD.md)
  scratch/: 2501 authoring sources, force-added (builders, fragments, figures, pins, harnesses)
  learnings/: foundations.md, module-2.md … module-9.md, tooling.md
  state/: README.md, capabilities.md, completed.md, conventions.md, curriculum.md, decisions.md, files.md, roadmap.md, updated.md

roadmap: RESHAPED 2026-09-08, AFTER TWO EXTERNAL REVIEWS OF THE PUBLISHED OUTLINE.
         (the whole of it: state/roadmap.md)

next: nothing. All 115 lessons are published, and the course is complete.

      CLAUDE.md §12 has been gone through line by line in 9.14 §8, with where each item is. What remains is maintenance: a mistake
      that somebody finds gets a test first, then a correction in the code, then an erratum on the page that taught it (never a
      silent change), and the pins and fragments behind that page. A new lesson needs the band in CLAUDE.md §5 amended: it is full.
      Worth doing first, if anything: let PEOPLE play Lamplighter (9.14 exercise 5), and listen to where they get lost.

      LEFT BY 9.14 (state/capabilities.md has the detail):
        - No person had played the game when the page was written: 22 seconds of flame is a guess with a measured lower limit.
        - physics_scene has no joints, ragdolls, triggers or densities; whoever needs them uses the parts.
        - No gamepad, no menu, no other language than English.
        - The harnesses of 3.1 to 5.3 (tracked since c48289d) need the code of their own time, not HEAD: state/completed.md, 9.14.
        - For a large game: streaming of levels, prefabs, a network, an interface, skinning on the card, occlusion, navigation, scripts.

      LEFT BY 9.13 (state/capabilities.md has the detail):
        - The examples in comments are sketches and are not compiled: only their names are checked.
        - The two searches (lessons, API) are separate: exercise 3.
        - `add_hierarchy_components` must not be forgotten: exercise 4.
        - ui/ and docs in other languages than English: no.

      LEFT BY 9.12 (state/capabilities.md has the detail):
        - No icon: exercise 3. No crash handler: exercise 4.
        - All of assets/ is packed, test files as well: exercise 2.
        - Nothing is signed with a certificate: that costs money.
        - install(EXPORT) for the engine as a library: a game is a directory in this project, as 9.14 is.

      LEFT BY 9.11 (state/capabilities.md has the detail):
        - One thing at a time (9.10 exercise 3), so no handles for a group.
        - Lines are not hidden by what is before them: exercise 3.
        - No handles for lamps (range, angle) and colliders.
        - collector and gltf_view still draw no lines on the card.

      LEFT BY 9.10 (state/capabilities.md has the detail):
        - One thing at a time can be selected: exercise 3. A step is the whole text: exercise 4. No prefabs: exercise 5.
        - The editor does not show frame_settings (tone, bloom, shadows): they are no components.
        - collector and gltf_view have no editor.

      LEFT BY 9.9 (state/capabilities.md has the detail):
        - Colliders made from a mesh are not told: exercise 3. State is lost with a level: exercise 4.
        - A .gltf with a .bin: only the .gltf is watched.
        - reload_shaders stalls for 0.3 s on lavapipe; it could make the new passes on a job.
        - collector and gltf_view are not live.

      LEFT BY 9.8 (state/capabilities.md has the detail):
        - Fields that cannot be read are reported and lost at the next save; 9.10 should ask first.
        - No materials of their own in the file: exercise 4. No migration yet: exercise 3.
        - collector and the other demos still build their worlds in C++.
        - The OBJ loader and cgltf still read numbers with the C library of the country (strtof, atof).

      LEFT BY 9.7 (state/capabilities.md has the detail):
        - manifold_cache builds a new table every frame, and drive_to_pose a vector: exercise 2, a few lines each.
        - No arena for a level: exercise 3. No scratch arena per worker: exercise 4.
        - import_rig is 522 us, of which 387 requests are no longer the point.

      LEFT BY 9.6 (state/capabilities.md has the detail):
        - `gather` copies 400 bytes per entity: exercise 4. `fit shadows` is the longest of our stages with a crowd (3.7 ms).
        - No percentiles and no ring that is always recording: exercise 3. No ImGui panel for the timeline: 9.10 may want one.
        - gltf_view: shadow and collect are still on one thread, 5.3 ms of 18.5 (9.4 exercise 2).
        - lavapipe 25.2.8 crashes past about 30,000 draws in a frame.

      LEFT BY 9.5 (state/capabilities.md has the detail):
        - material::samp is ignored: every surface is read with one sampler. gpu_scene_renderer takes one per call.
        - Shadow draws are not instanced: exercise 3. No lines on the card: exercise 4, and 9.11 needs them.
        - Which lamps get a shadow map is the order of the registry: exercise 2.
        - gltf_view and collector still draw on the CPU. collector could move to world_renderer; the capstone starts there.
        - sandbox and particles still release by hand in on_stop; since 9.4 their members could do it.

      LEFT BY 9.4 (state/capabilities.md has the detail):
        - shadow_map::render (4.5 ms) and collect_triangles (0.7) are still serial: exercise 2.
        - No binning: exercise 3. No streaming of music, though submit() is there for it.
        - Islands in the solver could be a parallel_for; nothing in phys takes a job_system yet.
        - The main thread that runs at two speeds: 9.6, with what has been ruled out in verify_94.py, STARTS.

      LEFT BY 9.3 (state/capabilities.md has the detail):
        - The mixer still scans all channels each buffer, 3 % slower than the dense table; nobody can hear it.
        - No fades: exercise 3. No streaming: exercise 4, and 9.4 has the thread for it.
        - thread_owner is used by the mixer only; asset_store and registry could have one.
        - races on CI is informational; nothing fails if ARM changes its mind.

      LEFT BY 9.2 (state/capabilities.md has the detail):
        - 61 % of the lines no GPU touches are run by no unit test: font, clip import, shadow, cubemap, cascade, particles. The goldens see most of them.
        - mutate.py is not in CI (45 s, and red would mean "write a test", not "you broke it").
        - The goldens are all software renders. 9.5 needs one of the assembled GPU frame, with a tolerance between two GPUs: exercise 4.
        - No fuzzing of the loaders: exercise 3.
        - phys.five_crates_stand pins 8.10's promise; 9.6's sub-stepping should raise the number.

      LEFT BY 9.1 (state/capabilities.md has the detail):
        - Demos are not STRICT: 28 conversions, nearly all inside printed messages.
        - clang-tidy reports 17 `(int)(x + 0.5f)`, correctly; left, because fixing them moves published pixels.
        - ThreadSanitizer is the sixth net (9.1 exercise 2): 9.3.
        - Nothing stops a throwing callback when the game compiles with exceptions: 9.1 exercise 3 (engine::callback).

      LEFT BY 6.19 (state/capabilities.md has the detail):
        - No program draws a glTF through gpu_scene_renderer; the harness is what holds the shader
          to the rasterizer. 9.5 assembles it, and must upload base colour and emissive as _SRGB and
          the other maps as UNORM: `texture::space()` says which.
        - `gltf_texture_ref::wants_mips` is read and nobody acts on it; one sampler per material.
        - No TEXCOORD_1, no KHR_texture_transform (counted). Generated tangents are per piece.

      LEFT BY 8.14 (state/capabilities.md has the detail):
        - Fast props still pass through a mesh at 1 - r/(v h); exercise 4 is the sweep that stops it.
        - A crate on fine terrain gives the solver one manifold per triangle; exercise 5 merges them.
        - No instanced meshes (exercise 3). No ray against a hull in query_world: shape_kind has none.

      FOUND BY 7.7b AND NOT FIXED (decisions: found-by-77b): verify_85 and verify_86 do
      not compile at HEAD (8.7 added `face_fn` to the convex struct; their aggregate
      initialisers were never updated). They are on the author's machine only; 9.2 promotes
      harnesses into a suite and meets them there.

      PENDING CODE CORRECTIONS (decisions: pending-code-corrections): frustum.cpp's
      near-plane comment waits for whichever lesson lists it whole.

      The standing defect list and the notes for Module 9's multithreading
      lesson (now 9.3) are in state/roadmap.md, under "CARRIED FROM STATE.md".

```
