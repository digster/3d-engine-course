#!/bin/sh
# scratch/build_verify_814.sh — compile and run Lesson 8.14's harness.
#
# Run from the repository root, because the harness loads assets/courtyard.glb:
#
#   sh scratch/build_verify_814.sh
#   sh scratch/build_verify_814.sh --only=eg     # sections E and G
#
# Every section times code that lives in libengine.a, where this script's own -O2
# cannot reach, and THE REPOSITORY'S DEFAULT CONFIGURE HAS NO BUILD TYPE: `cmake -S .
# -B build` puts no -O flag on the library at all (7.6 measured that at 18x). So the
# script refuses a library with no build type rather than printing its numbers.
#
#   cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-rel --target engine
#
# Set ENGINE_BUILD to choose the tree; it defaults to build-rel when that exists.
# Set ENGINE_ALLOW_UNOPTIMISED=1 to measure the slow one on purpose.
set -e
cd "$(dirname "$0")/.."

: "${ENGINE_BUILD:=}"
if [ -z "$ENGINE_BUILD" ]; then
    if [ -f build-rel/engine/libengine.a ]; then ENGINE_BUILD=build-rel; else ENGINE_BUILD=build; fi
fi

build_type=$(sed -n 's/^CMAKE_BUILD_TYPE:STRING=//p' "$ENGINE_BUILD/CMakeCache.txt")
if [ -z "$build_type" ] && [ -z "$ENGINE_ALLOW_UNOPTIMISED" ]; then
    echo "verify_814: $ENGINE_BUILD has an EMPTY CMAKE_BUILD_TYPE, so libengine.a"
    echo "  carries no -O flag and every timing would be a debug build's."
    echo "  cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release"
    echo "  cmake --build build-rel --target engine"
    echo "  (or set ENGINE_ALLOW_UNOPTIMISED=1 to measure it anyway)"
    exit 2
fi

echo "verify_814: $ENGINE_BUILD/engine/libengine.a (${build_type:-no type})"

mkdir -p "$ENGINE_BUILD/demos"

c++ -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O2} \
    -I engine/include -I "$ENGINE_BUILD/_deps/sdl3-src/include" \
    scratch/verify_814.cpp \
    "$ENGINE_BUILD/engine/libengine.a" \
    -L "$ENGINE_BUILD/_deps/sdl3-build" -lSDL3 \
    -Wl,-rpath,"$PWD/$ENGINE_BUILD/_deps/sdl3-build" \
    -o "$ENGINE_BUILD/demos/verify_814"

"$ENGINE_BUILD/demos/verify_814" "$@"
