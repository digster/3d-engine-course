#!/bin/sh
# scratch/build_verify_511.sh — compile and run Lesson 5.11's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_511.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_511.sh # release
#
# NOTE THE IMGUI LIBRARY ON THE LINK LINE. §F touches engine::debug_ui, which is
# the one engine translation unit that calls into ImGui — and a static library
# only contributes the objects somebody references, which is why verify_45..510
# still link without it.
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I scratch -I build/_deps/sdl3-src/include \
    scratch/verify_511.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a build/libimgui.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_511

./build/demos/verify_511 "$@"
