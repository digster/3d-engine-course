#!/bin/bash
# run-gpu.sh BUILD_DIR OUT_DIR — the GPU programs, on Vulkan, with validation on.
#
# No runner has a GPU, and none is needed: Mesa's lavapipe is a conformant Vulkan
# device that runs on the CPU. It is slow and it is strict in the way that matters
# here, because the Khronos validation layer checks the CALLS, whoever draws them.
#
# Three things are checked, and each has caught a real bug (December 2026):
#   - the program exits. Two of them hung on exit, releasing objects made by a
#     device they had already destroyed;
#   - the validation layer has nothing to say. It objected 875 times to a pipeline
#     that did not declare its pass's depth target;
#   - it exits with 0.
#
# Needs a display (xvfb-run is enough), mesa-vulkan-drivers, and
# vulkan-validationlayers. Run from the repository root.
set -u

build=$(cd "$1" && pwd)
mkdir -p "$2"
out=$(cd "$2" && pwd)

export SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy
export VK_ICD_FILENAMES=${VK_ICD_FILENAMES:-$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -n 1)}
export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
failed=0

judge() {   # judge NAME EXIT_CODE
    local name=$1 rc=$2 vuids
    vuids=$(grep -coE '^(VUID|UNASSIGNED|SYNC)' "$out/$name.log")
    if [ "$rc" -ne 0 ] || [ "$vuids" -ne 0 ]; then
        echo "FAIL  $name   (exit $rc, $vuids validation message(s))"
        [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ] && echo "      it had to be killed: does it hang on exit?"
        grep -E '^(VUID|UNASSIGNED|SYNC)|\[FAIL\]|ERROR' "$out/$name.log" | sort -u | cut -c1-400 | head -n 10
        tail -n 5 "$out/$name.log" | cut -c1-200
        failed=1
    else
        echo "ok    $name"
    fi
}

# `timeout` asks with SIGTERM, which SDL turns into an ordinary quit event — so a
# program that quits properly exits 0 (reported as 124 by timeout itself), and one
# that hangs is killed five seconds later and reports 137.
demo() {    # demo NAME ARGS…
    local name=$1; shift
    (cd "$build/demos" && timeout -k 5 90 "$@") > "$out/$name.log" 2>&1
    judge "$name" $?
}
demo_for() {    # demo_for SECONDS NAME ARGS…: a program with no end of its own
    local seconds=$1 name=$2; shift 2
    (cd "$build/demos" && timeout -k 10 "$seconds" "$@") > "$out/$name.log" 2>&1
    local rc=$?
    [ $rc -eq 124 ] && rc=0
    judge "$name" $rc
}

# Did the build write all three formats for every shader? DXIL is the one that goes
# missing quietly, because only DXC makes it and only Windows reads it.
sources=$(ls shaders/*.hlsl | wc -l)
for ext in spv dxil msl json; do
    built=$(ls "$build"/demos/shaders/*."$ext" 2> /dev/null | wc -l)
    if [ "$built" -eq "$sources" ]; then echo "ok    $built .$ext files"
    else echo "FAIL  $built .$ext files for $sources shaders"; failed=1; fi
done

demo particles     ./particles --shot "$out/particles.ppm"
demo world         ./world --shot "$out/world.ppm"
demo sandbox-trace ./sandbox --trace
demo_for 5 sandbox-probe ./sandbox --probe
demo_for 5 sandbox-live  ./sandbox
demo_for 5 first-game    ./first_game
demo_for 20 lamplighter  ./lamplighter --bot

# The renderer's tests and its golden (Lesson 9.5). Where there is no card ctest says
# "Skipped", which is not red. Here there is one, so that word is a failure. -V, so that
# whatever the validation layer says is in the log for `judge` to count.
(cd "$build" && ctest -L gpu -V) > "$out/ctest.log" 2>&1
rc=$?
grep -q "Skipped" "$out/ctest.log" && rc=1
judge ctest-gpu $rc

# The lessons' own harnesses, for the GPU half of each. Their build scripts expect
# the build in build/, and they judge themselves: the exit code is the verdict.
if [ "$build" = "$(pwd)/build" ]; then
    mkdir -p scratch/_618b
    for n in 616 617 617b 618b 619 68 69; do
        VK_INSTANCE_LAYERS= timeout -k 5 120 sh "scratch/build_verify_$n.sh" > "$out/verify_$n.log" 2>&1
        judge "verify_$n" $?
    done
fi

[ $failed -eq 0 ] && echo "every GPU program ran clean"
exit $failed
