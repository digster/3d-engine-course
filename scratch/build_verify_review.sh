#!/bin/sh
# scratch/build_verify_review.sh — compile and run the December 2026 review's harness.
#
# Run from the repository root, after `cmake --build build`:
#
#   sh scratch/build_verify_review.sh
#   ENGINE_BUILD=build-asan ENGINE_CFLAGS="-O1 -fsanitize=address,undefined" \
#       sh scratch/build_verify_review.sh          # against a sanitized libengine.a
#
# Exact at any optimisation: nothing here is timed.
set -e
cd "$(dirname "$0")/.."

: "${ENGINE_BUILD:=build}"
: "${ENGINE_SDL:=build/_deps}"

# shellcheck disable=SC2086
${CXX:-c++} -std=c++20 -Wall -Wextra ${ENGINE_CFLAGS:--O1} \
    -I engine/include -I "$ENGINE_SDL/sdl3-src/include" \
    scratch/verify_review.cpp \
    "$ENGINE_BUILD/engine/libengine.a" \
    -L "$ENGINE_SDL/sdl3-build" -lSDL3 -Wl,-rpath,"$(cd "$ENGINE_SDL/sdl3-build" && pwd)" \
    -o "$ENGINE_BUILD/demos/verify_review"

"$ENGINE_BUILD/demos/verify_review" "$@"
