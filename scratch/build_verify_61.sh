#!/bin/sh
# scratch/build_verify_61.sh — compile and run Lesson 6.1's harness.
#
# Run from the repository root, after `cmake --build build`.
#
#   sh scratch/build_verify_61.sh                              # as configured
#   ENGINE_CFLAGS="-O2 -DNDEBUG" sh scratch/build_verify_61.sh # release
#
# §E and §F need a GPU device and the compiled scene shaders, so the binary is
# built into build/demos/ where SDL_GetBasePath() finds shaders/ beside it. With
# no device, or with no shaders, both sections say so and skip rather than fail:
# a harness that cannot tell "this machine has no GPU" from "the engine is
# broken" is a harness nobody trusts on a build server.
set -e
cd "$(dirname "$0")/.."

# shellcheck disable=SC2086
c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O0} \
    -I engine/include -I scratch -I build/_deps/sdl3-src/include \
    scratch/verify_61.cpp \
    build/demos/libdemo_common.a build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_61

# RUN FROM THE REPOSITORY ROOT, like every other harness: §G reads
# scratch/shot_52.ppm by a path relative to the root. The shaders are still found,
# because SDL_GetBasePath() reports the EXECUTABLE's directory rather than the
# working one — which is Lesson 3.5's rule, and the reason the binary is built
# into build/demos/ in the first place.
./build/demos/verify_61 "$@"
