#!/bin/sh
# scratch/build_verify_614.sh — compile and run Lesson 6.13's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_614.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_614.sh # release
#
# §H WANTS A GPU DEVICE and skips itself cleanly without one. §I needs
# demo_common for the reference shot, so run this FROM THE REPOSITORY ROOT or
# scratch/shot_52.ppm will not resolve.
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I scratch -I build/_deps/sdl3-src/include \
    scratch/verify_614.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_614

./build/demos/verify_614 "$@"
