#!/bin/sh
# scratch/build_verify_53.sh — compile and run Lesson 5.3's harness.
#
# Run from the repository root, after `cmake --build build`.
#
# Pass extra compiler flags to test another configuration, which §F and §G are
# specifically written to survive:
#
#   sh scratch/build_verify_53.sh                 # as configured (debug)
#   ENGINE_CFLAGS="-O2" sh scratch/build_verify_53.sh          # asserts drop to level 1
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_53.sh # …and trace/debug vanish
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I build/_deps/sdl3-src/include \
    scratch/verify_53.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_53

./build/demos/verify_53 "$@"
