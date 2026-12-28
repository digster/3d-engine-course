#!/bin/sh
# scratch/build_verify_615.sh — compile and run Lesson 6.15's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_615.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_615.sh # release
#
# §J WANTS A GPU DEVICE and skips itself cleanly without one. §I renders the
# reference shot through demo_common, which resolves `assets/` RELATIVE TO THE
# EXECUTABLE — which is why the binary is written into build/demos/ and not
# build/. Put it anywhere else and torus.obj fails to load, seven of the eight
# frames still render, and the golden comes back as a mismatch that looks like a
# regression. That cost fifteen minutes during this lesson; the fix is the -o
# path below.
#
# §E RUNS TWENTY BRUTE-FORCE INTEGRALS AT A MILLION SAMPLES EACH, so build with
# ENGINE_CFLAGS="-O2" unless you enjoy waiting.
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I scratch -I build/_deps/sdl3-src/include \
    scratch/verify_615.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_615

./build/demos/verify_615 "$@"
