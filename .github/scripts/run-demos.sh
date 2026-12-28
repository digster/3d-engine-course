#!/bin/bash
# run-demos.sh BUILD_DIR OUT_DIR — every software demo's deterministic frame, headless.
#
# `--shot` renders one frame with no window and exits, so each program can be run
# to completion by a machine with no display. A run fails on a non-zero exit, on a
# sanitizer report, on a missing picture, or by not finishing.
#
# The arguments are chosen to reach code, not to look good: the presets that take
# GJK and EPA through their degenerate cases, the glTF viewer with every Module 6
# feature on at once, a second scene where a demo has one.
set -u

build=$(cd "$1" && pwd)
mkdir -p "$2"
out=$(cd "$2" && pwd)

export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1}
export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}

run_one() {
    local build=$1 out=$2 line=$3
    local -a argv=($line)
    local id=${line//[^a-zA-Z0-9]/_}
    local start=$SECONDS
    (cd "$build/demos" && timeout -k 5 90 "./${argv[0]}" "${argv[@]:1}" --shot "$out/$id.ppm") \
        > "$out/$id.log" 2>&1
    local rc=$?
    if [ $rc -ne 0 ] || [ ! -s "$out/$id.ppm" ] \
        || grep -qE 'runtime error:|ERROR: (Address|Leak|Thread)Sanitizer' "$out/$id.log"; then
        echo "FAIL  $line   (exit $rc)"
        sed 's/^/      /' "$out/$id.log" | head -n 40
        return 1
    fi
    echo "ok    $line   ($((SECONDS - start)) s)"
}
export -f run_one

grep -vE '^\s*(#|$)' << 'EOF' | tr '\n' '\0' \
    | xargs -0 -P "$(nproc)" -I{} bash -c 'run_one "$@"' _ "$build" "$out" {}
audio --t 1
bodies --t 2
bodies --mode 1 --t 2
broadphase --t 1
broadphase --preset 2 --t 1
character --auto --t 6
character --scene 1 --t 3
collide --t 1
collide --preset 3
collector --shot-steps 600
ecs_swarm
epa --preset 1
epa --preset 3
gimbal
gjk --preset 1
gjk --preset 3
gltf_view --shadow 1 --cascades 3 --hdr --bloom --env --lights --pcf 2 --bumps 1
gltf_view --alpha --mips --aa 2 --spec-aa --aniso 4
gltf_view --model twisted.obj
gltf_view --model lantern.glb --env --hdr --bloom
hello_cube
impulse --t 1
impulse --scene 1 --t 1
integrate --t 2
joints --t 2
joints --scene 1 --t 2
joints --scene 2 --t 2
manifold --t 1
manifold --preset 2
mannequin --time 0.5
mannequin --clip 1 --time 1.0 --fade 0.5
plane --t 1
queries --auto --t 5
queries --scene 2 --auto --t 5
queries --scene 3 --t 3
ragdoll --t 2
ragdoll --scene 1 --t 2
rig --time 0.5
rig --clip 1 --fade 0.5
sandbox
spin --t 2
stack --t 2
stack --scene 1 --t 2
EOF
status=$?
[ $status -eq 0 ] && echo "every demo ran" || echo "some demos failed"
exit $status
