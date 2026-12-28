#!/bin/sh
# scratch/build_verify_610.sh — compile and run Lesson 6.10's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_610.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_610.sh # release
#
# NO GPU DEVICE. Every claim here is arithmetic — an average, a logarithm, a
# derivative and a lerp — so the file is pure engine code and links without a
# window. §H needs demo_common for the reference shot, and therefore needs to be
# run FROM THE REPOSITORY ROOT so scratch/shot_52.ppm resolves.
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I scratch -I build/_deps/sdl3-src/include \
    scratch/verify_610.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_610

./build/demos/verify_610 "$@"
