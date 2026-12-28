# Module 9 — learnings from its lessons

Append new sections at the end, and add each heading to LEARNINGS.md.

## Lesson 9.1: what a flag does not say

- **A setting nobody checks is a sentence.** Four claims in the style guide were false for a hundred lessons, each
  written the day it was decided. Nothing about a missing flag looks wrong.
- **-fno-exceptions does not contain an exception; it stops cleaning up after one.** And it turns `noexcept` off.
- **Echoed command lines make compile-fail tests pass.** The pattern matched the flag's own name.
- **Never count warnings by file path.** Templates are reported where they are written. Make them errors.
- **The same flag means different things to different builds of one compiler.** Apple's -Wconversion is smaller.
- **The gate catches its author first.** Ten minutes after -Wshadow was on, it stopped my own lambda.
- **`add_compile_definitions` is retroactive in its directory and `add_compile_options` is not.**

## Lesson 9.2: what a test is worth

- **Running a line is not checking it.** 13 of the first 23 surviving bugs were in code the tests executed.
- **A function tested against its own inverse shares its mistakes.** Add one case worked out on paper.
- **Random floats never land on the special case.** Draw whole numbers from a small range where people build on grids.
- **An empty container cannot mean both "none" and "all".** The random test hit it on try 86; no human would have.
- **`a*b - c*d` is antisymmetric only if both products are rounded.** ARM fuses one, by default, silently.
  `-mfma -ffp-contract=on` reproduces a Mac on x86-64, from the same seed.
- **A hash of a picture passes on one computer.** Averages over blocks forgive rounding and notice one pixel.
- **If deleting a line fails no test and no test can be written that it fails, the line is dead.**
- **Test what is promised.** My six-crate stack fell; 8.10 promises five.
- **CI that compiles proves that it compiles.** Windows was green for three months and could not start one program.
- **`sleep_for(20 us)` is 15 ms on Windows.** A tight loop on the clock is the short wait that is short everywhere.
- **Git guesses what is binary from a zero byte.** A small picture may not have one.
- **`file(GENERATE)` fails with a multi-config generator unless the content is per-config.** Visual Studio said so.

## Lesson 9.3: what a second thread takes away

- **A lock held for ten nanoseconds can be waited for for sixteen milliseconds.** Its holder may be off the processor.
- **Release and acquire do not order a write before a later read of something else.** Nothing does but seq_cst, or
  both sides writing one variable.
- **ThreadSanitizer asks what was promised, a test asks what happened.** Each finds a bug the other cannot.
- **x86-64 hides missing release and acquire from every test.** The ARM Mac in CI does not: 93 in 100,000.
- **Two processes race too.** For files. Give each run names of its own.
- **"At least N happened" is a claim about the scheduler.** Loop until it has.
- **Two threads spinning at the ends of a small queue on a busy machine: 82 s instead of 1.3.** Yield.
- **A std::thread that calls SDL owes it SDL_CleanupTLS().**
- **ThreadSanitizer must see the libraries too.** SDL's own atomics are arrows it cannot know about otherwise.
- **MSVC's C4324 is alignas doing its job.** Silence it at the class.

## Lesson 9.4: sharing work out

- **Waking a thread costs the one who wakes it.** 9 us each here; a loop of empty pieces took 25 us until it learned
  to do one piece and look at the clock first. And to look again after each piece.
- **Wait for the last worker to leave, not for the last piece to be done.** The loop is on your stack.
- **Four threads more than four times faster means the one was measured wrongly.** Start the program several times.
- **Colour the output by thread.** The benchmark said all was well; the picture was one colour.
- **`SDL_clamp`, `SDL_min` and `SDL_max` are macros.** Never give them `argv[++i]`.
- **A sum in the order threads finish is not a race and is still wrong.** ThreadSanitizer cannot say so.
- **Let C++ end the program.** Members of the derived class go before members of the base, so what a program owns can still use what the engine owns. Shutting SDL down by hand, "because the order matters", is what broke the order: `SDL_WaitThread` after `SDL_Quit` returns without waiting (9.4).

## Lesson 9.5: putting tested parts together

- **When a test that must fail passes, find out why before you improve it.** That is how the six equal sides of the sky were found.
- **A copy pass records.** The staging buffer is read after the submit, so what you wrote last is what every copy sees.
- **Parts tested on the CPU have not been tested on the card.** Loading a shader is not using it.
- **A sky contains the sun, and so does the list of lights.** Bake the light from a sky without it.
- **A pointer into a vector is good until the next push.** Hand out pointers from a deque, or hand out handles.
- **Shadow casters are culled by the light, not by the camera.** The bug shows only when you turn your back to the sun.
- **A lamp inside its lantern lights nothing.** To a shadow map glass is a wall: give the lamp a clear radius.
- **Without a swapchain nothing makes you wait.** Keep a fence for each frame.
- **Check a sentence about an old bug by putting the bug back.** Two of mine were wrong.
- **A mutant that is a race may escape once.** Run it three times before it is a survivor.

## Lesson 9.6: measuring our own engine

- **Compare two threads, sample by sample.** One address had 766 samples on the slow one and 5 on the fast one.
- **The compiler's registers have lanes you did not ask for.** What is in them can cost a hundred cycles.
- **White space in a timeline is a question.** Ours was a millisecond of statistics that nobody read.
- **Write the cost as a formula and predict a third measurement with it.** Then you know what to optimise, and for whom.
- **Grouping is not sorting.** Ask whether anybody needs the order.
- **Compare at the same price.** Small physics steps lose to more sweeps at 130 us and win at 400.
- **Look at the build's last line before you measure.** I timed the old program and wondered.
- **Prove a cause by arranging it.** Fill the stack with pointers, and every thread is slow.
- **`engine::trace` was taken** (a matrix has one). Grep a name before you give it.

## Lesson 9.7: memory of our own

- **Count before you build.** Nine modules of `clear()` had left nothing for an allocator to win in a frame.
- **`malloc` is fast on one thread and slow between two.** Look for things made here and thrown away there.
- **`std::function` with more than two pointers captured allocates.** So does `std::stable_sort`, every time.
- **One survivor in a hundred keeps a whole level in the process.** Lifetime is the reason for an arena, not speed.
- **An allocator without poison hides bugs.** Teach it to the sanitizer on the day you write it.
- **A measurement can be optimised away** (0.2 ns for a pool). If a number is too good, look at what was timed.
- **"Best of" hides what usually happens** when two threads meet. Take the middle there.
- **Taking an optimisation out again is a result.** Write down why.

## Lesson 9.8: files that must survive

- **Saving asks every part of an engine for everything.** Four of the five bugs found were not in the new code.
- **Test the failure of a save.** `ulimit -f` is a full disk, and `SDL_SaveFile` said "saved".
- **`SDL_FlushIO` before the rename**, or a power cut can leave the new name on an empty file.
- **The old code is the best test of the new.** Let it write the first file, and compare the pictures.
- **A golden picture sees one unit in the last place** of a camera angle. "Nearly the same number" is another number.
- **Type a file by hand before you decide the grammar.** I wrote two fields on one line at once; hence the `;`.
- **A test can find members nobody described**: cover the bytes, and look at what is left.
- **A warning that nobody sees is not a warning.** Look at what a program prints, not at what it calls.
- **Build "no work to do" after editing an asset** means that the dependency is missing.

## Lesson 9.9: changing things that are in use

- **Rest, not the first sign of life.** A program that saves is caught in the middle two times out of three.
- **Compare with `!=`, not `>`.** An old file moved over a new one has an older time.
- **Two stores give out the same handles by accident**, so a test with one asset in each cannot see a mix-up. Shift one.
- **Test the sentence before you write it.** "The renderer notices" was false until it was tried.
- **Read a child process while you wait for it**, or a full pipe stops both.
- **Watch the mark at the end of a build**, not the hundred files that it writes.
- **Work that is not urgent belongs in every frame, a little of it.**
- **Tests that rename a shared file must have a directory of their own**: mutate.py copies the shaders now.

## Lesson 9.10: tools for people

- **Separate the head from the hands**, and people's work is protected by ordinary tests.
- **Snapshots beat commands when a snapshot is cheap.** Measure it: 0.2 ms and 19 KB for a level.
- **Show what was typed, not what follows from it**: three angles have more in them than the rotation.
- **Defer whatever changes the shape of a list** until nobody stands on it.
- **`shrink_to_fit` is a wish.** With `-fno-exceptions` libstdc++ does nothing. Copy the string instead.
- **Test the tester.** Count what a random test has done, and fail if it was nothing.
- **Do not compare `f() == g()` when one of them changes what the other reads**: the order is not defined.
- **A feature is small if another one already exists.** Saving first, editor second.

## Lesson 9.11: hands

- **If an answer is not reliable, take away the question.** An arrow that points at you is neither drawn nor caught.
- **Test what you promise, not the formula**: is the grip still under the mouse?
- **Work a drag out from its beginning.** Steps, cancel and "nothing changed" are free then.
- **Divide by a power of ten; do not multiply by a tenth, hundredth, thousandth.**
- **Carry the ray into the mesh, not the mesh into the world**, and keep the length of the ray: `t` stays comparable.
- **A good tool that one has is not a reason to use it**: no tree for one click a second.
- **`float a; float3 b;` in a constant buffer**: b is at 16. It runs, and only the validation layer says so.
- **A mutant that survives a picking test** (the last triangle and not the first) means: compare with brute force.

## Lesson 9.12: somebody else's computer

- **"It compiles there" and "it runs there" are two sentences.** CI built for Windows for months and never drew there.
- **Direct3D 12 joins shaders by register.** An input that is not read is compiled away, and what follows moves up.
- **Read the artefact, not the source.** Registers in .dxil, libraries in .exe, labels in ELF: all of it can be read anywhere.
- **Unflushed is lost.** `fflush` is enough for a crash and costs nothing; `fsync` is for a power cut and costs 0.1 ms.
- **Show the first error, not the last.** The others repeat it.
- **Build on the oldest system you support.** glibc looks at the newest label, whether the function is called or not.
- **Libraries that are linked in bring their needs with them.** Drop what nobody calls.
- **SDL opens files for writing without sharing on Windows**: nobody can read a log while the program runs.
- **Sign last.** Every byte changed afterwards makes a Mac say "damaged".
- **Test a package where nothing is**: another directory, a space and an umlaut in the path, no write access, an empty home.

## Lesson 9.13: documentation

- **One place.** What the compiler does not read goes out of date.
- **Compare with another program, and explain every difference.** "Nearly the same" hides the interesting ones.
- **A reader for the part of a language that one uses** is a tenth of a parser, if one says where it ends.
- **Do not demand comments on everything.** `/// Returns the size.` teaches people to skip comments.
- **A check that is wrong nine times out of ten is switched off.** Narrow it down until every finding counts.
- **An example that nobody compiles is a rumour.** Cut examples out of programs.
- **A guide is the first impatient user of an API.** "Before that you must also..." is a finding about the engine.
- **A forward declaration between a comment and its type** takes the comment away.
- **Look at the picture that you put in the lesson.** Figure 4 showed that `///<` was handed on to the next line.
- **`.a span` also meets what is inside the links**: use `>` (the navigation of every page was grey for that reason).
- **`pkill -f NAME` in a script also meets the shell that runs the script.** Use the process id.

## Lesson 9.14: a game, and what it says about the engine

- **A facade is better found than invented.** physics_scene is what a demo did by hand, minus what only that demo needed.
- **Let a test play.** Rules without a window cost nothing and give a test that a level can be won.
- **Put the author's intention into the data** (`way 1` … `way 20`), and check it with each build.
- **A surviving mutant can mean that the code is not needed.** Then remove the code, not the mutant.
- **Play it in a real window too**, with simulated keys at a bad frame rate: the lost taps were seen only there.
- **Read what an old lesson says before you call it wrong.** 1.2 had named the limit and the remedy.
- **Do not write that something was tried when it was not.** "No person has played it yet" is a fact, and useful.
- **A CI job that builds named targets does not build your new one**, and ctest then says "Not Run".
- **What stands in a program's own way may be itself:** the lantern hid its own flame.
- **A check that is skipped when a file is missing runs on the day somebody adds the file.** Before saying that a file is used by nothing, search for its name.
