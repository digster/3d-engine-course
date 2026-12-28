#!/bin/sh
# scratch/build_verify_619.sh — build and run Lesson 6.19's harness.
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
#   sh scratch/build_verify_619.sh
#   sh scratch/build_verify_619.sh --big path/to/a/big/model.glb   # §9, on your own file
#
# Run from the repository root. §11 needs a GPU device and the compiled shaders
# (Lesson 4.3); without either it says so and the rest still runs.
#
# The binary goes in build/demos/ because the engine finds `shaders/` beside the
# executable. On Windows, link SDL3.lib and leave out the rpath.
#
# -DVERIFY_619_SKINS adds one check that needs Lesson 7.7b's skinned primitives: that a
# vertex keeps its joints when its primitive is cut. Add it once you have them.
set -e
cd "$(dirname "$0")/.."
skins=""
if grep -q "influence_sets" engine/include/engine/gfx/gltf.hpp; then skins="-DVERIFY_619_SKINS"; fi

# shellcheck disable=SC2086
c++ -std=c++20 -O2 -Wall -Wextra $skins \
    -I engine/include -I build/_deps/sdl3-src/include \
    scratch/verify_619.cpp build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_619
exec ./build/demos/verify_619 "$@"
