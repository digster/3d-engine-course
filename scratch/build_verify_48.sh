#!/bin/sh
# scratch/build_verify_48.sh — compile and run Lesson 4.8's harness.
#
# REWRITTEN BY LESSON 5.1. It used to list every engine translation unit the
# harness needed, by hand, and grow by a line whenever the engine gained a file.
# There is a library now, so it names one include directory and links one archive.
set -e
cd "$(dirname "$0")/.."

c++ -std=c++20 -O2 -Wall -Wextra \
    -I engine/include -I build/_deps/sdl3-src/include \
    scratch/verify_48.cpp build/engine/libengine.a \
    -L build/_deps/sdl3-build -lSDL3 -Wl,-rpath,"$PWD/build/_deps/sdl3-build" \
    -o build/demos/verify_48

./build/demos/verify_48 "$@"
