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
