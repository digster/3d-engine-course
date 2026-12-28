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
