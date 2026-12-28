#!/bin/sh
# scratch/build_verify_50.sh — compile and run Lesson 5.1's harness.
#
# LOOK AT HOW SHORT THIS IS. Lesson 4.9's equivalent listed EIGHTEEN source files
# by hand, because there was no library to link — every harness had to rebuild the
# engine's translation units into itself, and every new engine file meant editing
# every harness's build script. This one names one include directory and two
# libraries.
#
# That shrinkage is the refactor's most mundane benefit and its most repeated one:
# a boundary is also a thing you can point a build system at.
#
# Run from the repository root, after `cmake --build build`.
set -e
cd "$(dirname "$0")/.."

c++ -std=c++20 -O2 -Wall -Wextra \
    -I engine/include -I build/_deps/sdl3-src/include \
    scratch/verify_50.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_50

./build/demos/verify_50 "$@"
