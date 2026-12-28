#!/bin/sh
# scratch/build_verify_66.sh — compile and run Lesson 6.6's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_66.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_66.sh # release
#
# NO GPU AND NO WINDOW. The subject is a file format and the arithmetic that
# reads it, and §G's reference shot is the software renderer, which needs
# neither. verify_48 §F still owns CPU/GPU agreement.
#
# IT MUST RUN FROM THE REPOSITORY ROOT, and more so than any previous harness:
# it opens assets/cube.gltf and assets/shapes.glb by relative path, and
# §F builds a search_path rooted at "assets" so the external cube.bin and
# uv_grid.png resolve beside them.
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
    scratch/verify_66.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_66

./build/demos/verify_66 "$@"
