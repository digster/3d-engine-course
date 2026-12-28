# packaging/old-linux.Dockerfile — an old Linux to build in. Lesson 9.12.
#
# A program needs the C library of the machine that made it, or a newer one. So the machine that makes it
# should be an old one, and nobody wants to work on that. With this it is one command away:
#
#     docker build -t old-linux -f packaging/old-linux.Dockerfile packaging
#     docker run --rm -v "$PWD":/src -w /src old-linux
#
# The second one writes into build-old/packages/. It takes the shaders that build/ has compiled.
FROM debian:12
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ cmake ninja-build git ca-certificates python3 binutils pkg-config libasound2-dev libpulse-dev \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev \
    libgl1-mesa-dev libegl1-mesa-dev libdbus-1-dev libudev-dev
RUN git config --global --add safe.directory '*'
CMD cmake -S . -B build-old -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENGINE_SHIP=ON \
        -DENGINE_PREBUILT_SHADERS="$PWD/build/shaders" \
    && cmake --build build-old --target package_world
