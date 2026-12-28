#!/bin/sh
# scratch/build_verify_62.sh — compile and run Lesson 6.2's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_62.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_62.sh # release
#
# UNLIKE 6.1's, THIS HARNESS NEEDS NO GPU AND NO WINDOW. Its subject is
# arithmetic — integrals over a hemisphere, and one comparison of two
# parameterisations of the same product — and arithmetic that can only be checked
# on a machine with a display is arithmetic that stops being checked. §G still
# writes the reference shot, which is the software renderer and needs nothing.
#
# It is still built into build/demos/, because demo_common's reference shot loads
# torus.obj through the asset search path and SDL_GetBasePath() reports the
# EXECUTABLE's directory (Lesson 3.5). Run from the repository root, like every
# other harness, so §G's scratch/shot_52.ppm resolves.
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I scratch -I build/_deps/sdl3-src/include \
    scratch/verify_62.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_62

./build/demos/verify_62 "$@"
