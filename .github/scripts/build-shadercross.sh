#!/bin/sh
# build-shadercross.sh PREFIX SDL3_DIR — SDL_shadercross WITH DXC, on a Linux runner.
#
# Lesson 4.3 has a reader build this tool by hand; CI builds the same thing the
# quick way. Two facts make it quick. DXC does not have to be compiled: Microsoft
# publishes binaries and shadercross ships a script that fetches them, by hash. And
# SPIRV-Cross is a minute's build on its own.
#
# PINNED. shadercross has no releases, so the commit is the version.
#
#   PREFIX    where to install; add PREFIX/bin to PATH afterwards
#   SDL3_DIR  a directory holding SDL3Config.cmake — our own build/_deps/sdl3-build
set -eu

prefix=$1
sdl3_dir=$2
commit=45ffcfb83004651755c816c196666d0d7456ee63
src=${RUNNER_TEMP:-/tmp}/shadercross-src

mkdir -p "$prefix"
prefix=$(cd "$prefix" && pwd)
sdl3_dir=$(cd "$sdl3_dir" && pwd)

if [ -x "$prefix/bin/shadercross" ]; then
    echo "shadercross: already at $prefix"
    exit 0
fi

rm -rf "$src"
git init -q "$src"
git -C "$src" remote add origin https://github.com/libsdl-org/SDL_shadercross.git
git -C "$src" fetch -q --depth 1 origin "$commit"
git -C "$src" checkout -q FETCH_HEAD
git -C "$src" submodule update --init --depth 1 external/SPIRV-Cross

(cd "$src" && cmake -DCMAKE_SYSTEM_NAME=Linux \
    -P build-scripts/download-prebuilt-DirectXShaderCompiler.cmake)
dxc="$src/external/DirectXShaderCompiler-binaries"

cmake -S "$src/external/SPIRV-Cross" -B "$src/build-spirv-cross" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DSPIRV_CROSS_SHARED=ON -DSPIRV_CROSS_ENABLE_TESTS=OFF
cmake --build "$src/build-spirv-cross" --target install

cmake -S "$src" -B "$src/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_PREFIX_PATH="$prefix" -DSDL3_DIR="$sdl3_dir" \
    -DSDLSHADERCROSS_VENDORED=OFF -DSDLSHADERCROSS_DXC=ON -DSDLSHADERCROSS_INSTALL=ON
cmake --build "$src/build" --target install

# Everything the tool loads goes beside it. cmake/Shaders.cmake runs it with the
# sibling lib/ on the loader path, so nothing else has to know where it lives.
cp -P "$dxc"/linux/lib/*.so* "$prefix/lib/"
cp -P "$sdl3_dir"/libSDL3.so* "$prefix/lib/"

LD_LIBRARY_PATH="$prefix/lib" "$prefix/bin/shadercross" --help > /dev/null
echo "shadercross: $commit installed at $prefix"
