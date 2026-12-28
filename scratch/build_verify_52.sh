#!/bin/sh
# scratch/build_verify_52.sh — compile and run Lesson 5.2's harness.
#
# Same shape as 5.1's: one include directory, two libraries. Note that it does
# NOT define SDL_MAIN_USE_CALLBACKS and does not include <engine/platform/main.hpp>
# — it has its own main() and calls app_runner's four functions directly, which
# is the whole point of §D.
#
# Run from the repository root, after `cmake --build build`.
set -e
cd "$(dirname "$0")/.."

c++ -std=c++20 -O2 -Wall -Wextra \
    -I engine/include -I build/_deps/sdl3-src/include \
    scratch/verify_52.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_52

./build/demos/verify_52 "$@"
