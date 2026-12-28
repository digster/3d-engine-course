# tests/CMakeLists.txt — run with:  ctest --test-dir build --output-on-failure
#
# Lesson 9.1 opens this directory with the strangest kind of test there is: programs that
# must NOT compile. Lesson 9.2 fills the rest of it.

# ---- The build rules ------------------------------------------------------------
#
# A flag in a CMakeLists.txt is a rule only while somebody keeps it there, and removing
# one breaks nothing. So each rule gets a file that breaks it, compiled with the engine's
# own flags by the engine's own build, and a test that wants the build to fail.
#
# "THE BUILD FAILED" IS NOT ENOUGH: a typo fails too. PASS_REGULAR_EXPRESSION makes the
# test pass only if the compiler gave the reason we expect, in any of our three compilers'
# words. `control` is the other half: the same flags, nothing wrong, and it must succeed.
#
# AND THE REASON HAS TO BE THE COMPILER'S. A build tool prints the command that failed, and
# the command has every flag in it, so a pattern as loose as "Wshadow" matches any failure
# at all. The first version of these tests had that bug and passed. Each pattern below is a
# phrase only a diagnostic contains (MSVC's is "warning C4456" even when it is an error: it
# prints "error C2220: the following warning is treated as an error", and then the warning), and scratch/verify_91.py takes each rule away in turn
# to see its test fail.
#
# OBJECT libraries, because there is nothing to link, and EXCLUDE_FROM_ALL so that an
# ordinary build never tries them. RESOURCE_LOCK, because each test runs the build tool
# inside the build directory, and two at once would trip over each other.
function(engine_build_rule name reason)
    add_library(rule_${name} OBJECT EXCLUDE_FROM_ALL build_rules/${name}.cpp)
    engine_set_warnings(rule_${name} STRICT)
    set_target_properties(rule_${name} PROPERTIES COMPILE_WARNING_AS_ERROR ON)
    add_test(NAME build_rules.${name}
             COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target rule_${name} --config $<CONFIG>)
    set_tests_properties(build_rules.${name} PROPERTIES RESOURCE_LOCK build_directory)
    if(reason)
        set_tests_properties(build_rules.${name} PROPERTIES PASS_REGULAR_EXPRESSION "${reason}")
    endif()
endfunction()

engine_build_rule(control      "")
engine_build_rule(throws       "exception handling disabled|exceptions disabled|warning C4530")
engine_build_rule(casts_down   "not permitted with|requires -frtti|warning C4541")
engine_build_rule(shadows      "Werror=shadow|Werror,-Wshadow|warning C4456")
engine_build_rule(loses_digits "Werror=conversion|Werror,-W[a-z-]*conversion|warning C4244")

# The standard library's own checks are a run-time rule, so this one is built and run. It
# succeeds if indexing past the end STOPS the program. (On Windows the stop is a fast-fail
# no handler can see, so the test there would only ever crash; and Release is unchecked.)
if(NOT MSVC)
    add_executable(rule_indexes_past_the_end build_rules/indexes_past_the_end.cpp)
    engine_set_warnings(rule_indexes_past_the_end)
    add_test(NAME build_rules.indexes_past_the_end COMMAND rule_indexes_past_the_end)
endif()

# ---- The unit tests (Lesson 9.2) -------------------------------------------------
#
# One program, with a test for ctest per GROUP and not per test: a group is what you run
# while working on a subsystem, and forty processes would spend longer starting than testing.
#
#     ctest --test-dir build -L unit             these
#     build/tests/engine_tests raster            one group, by hand
#     python3 tests/mutate.py                    would they notice a bug?
set(engine_test_groups anim assets audio core editor gfx gizmo math phys play raster scene threads)

file(GLOB engine_test_sources CONFIGURE_DEPENDS unit/*.cpp)
add_executable(engine_tests ${engine_test_sources})
target_link_libraries(engine_tests PRIVATE engine::engine)
engine_set_warnings(engine_tests STRICT)

# From the source directory, so that "assets/lantern.glb" is the repository's own.
foreach(group IN LISTS engine_test_groups)
    add_test(NAME unit.${group} COMMAND engine_tests ${group} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    set_tests_properties(unit.${group} PROPERTIES LABELS unit)
endforeach()

# The list above and the groups in the program, compared. A group missing here would never
# run, and nothing about a test that does not run is red.
add_test(NAME unit.every_group_is_listed COMMAND engine_tests --groups ${engine_test_groups})
set_tests_properties(unit.every_group_is_listed PROPERTIES LABELS unit)

# The capstone, played from the beginning to the end (Lesson 9.14). A program of its own: the engine's tests know no game.
add_executable(game_tests unit/main.cpp game/lamplighter.cpp)
target_link_libraries(game_tests PRIVATE lamplighter_game)
engine_set_warnings(game_tests STRICT)
add_test(NAME game.lamplighter COMMAND game_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(game.lamplighter PROPERTIES LABELS unit)

# How a program ends, which is a test no test program can make of itself (Lesson 9.4).
add_executable(teardown teardown.cpp)
target_link_libraries(teardown PRIVATE engine::engine)
engine_set_warnings(teardown STRICT)
add_test(NAME teardown COMMAND teardown)

# ---- The renderer's own (Lesson 9.5) ---------------------------------------------
#
#     ctest --test-dir build -L gpu
#
# These need a graphics card and the compiled shaders. Without either they exit with 77 and
# ctest says "Skipped", which is not "Passed": read the word. SDL's `offscreen` driver needs no
# display, so they run on a machine that has a card and no screen.
file(GLOB gpu_test_sources CONFIGURE_DEPENDS gpu/*.cpp)
add_executable(gpu_tests unit/main.cpp ${gpu_test_sources})
target_link_libraries(gpu_tests PRIVATE engine::engine)
engine_set_warnings(gpu_tests STRICT)
engine_use_shaders(gpu_tests)
add_test(NAME gpu.renderer COMMAND gpu_tests)
set_tests_properties(gpu.renderer PROPERTIES LABELS gpu SKIP_RETURN_CODE 77)

# Lesson 9.12: what Direct3D 12 will say about our shaders, asked on any system that has compiled them.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    add_test(NAME shaders.fit_together
             COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/shader_linkage.py" "${ENGINE_SHADER_OUTPUT_DIR}")
    set_tests_properties(shaders.fit_together PROPERTIES LABELS "gpu;unit" SKIP_RETURN_CODE 77)

    # Lesson 9.13: docs/api/ says what the headers say, every type and free function has a comment, and no comment
    # speaks of something that does not exist.
    add_test(NAME docs.api_is_current COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/apidoc.py" --check)
    add_test(NAME docs.reader_of_headers COMMAND Python3::Interpreter -m unittest discover "${CMAKE_SOURCE_DIR}/tools")
    set_tests_properties(docs.api_is_current docs.reader_of_headers PROPERTIES LABELS unit)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_tests_properties(gpu.renderer PROPERTIES ENVIRONMENT SDL_VIDEODRIVER=offscreen)
endif()

# For tests/mutate.py: how the two programs were linked, so that they can be linked again with
# one object swapped. Makefiles and Ninja only, like compile_commands.json, which it also needs.
if(NOT CMAKE_CONFIGURATION_TYPES)
    set(link_line "$<TARGET_LINKER_FILE:engine>;$<TARGET_LINKER_FILE:imgui>;$<TARGET_LINKER_FILE:SDL3::SDL3>;-Wl,-rpath,$<TARGET_FILE_DIR:SDL3::SDL3>;-pthread")
    foreach(pair IN ITEMS "engine_tests link.txt" "gpu_tests link_gpu.txt")
        separate_arguments(pair)
        list(GET pair 0 program)
        list(GET pair 1 file)
        file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${file}
             CONTENT "$<TARGET_OBJECTS:${program}>\n${link_line}\n" TARGET ${program})
    endforeach()
endif()

# ---- Pictures (Lesson 9.2) ---------------------------------------------------------
#
# Whole programs, judged by what they draw. They catch what the unit tests cannot see,
# which is everything BETWEEN the parts, and they cannot say what is wrong. Chosen so that
# each shows something the others do not; every demo that prints a timing is left out.
#
#     ctest --test-dir build -L golden
#     cmake --build build --target bless      the pictures as they are now become the goldens
#
# Blessing is a decision, so look first: the new goldens show up in `git diff`.
#
# Every one must be the same on every machine, and physics is the hard case: at --t 2 the
# ragdoll has landed, and which way an arm falls depends on the last bit of somebody's sinf.
# `python3 scratch/verify_92.py --elsewhere` tries them all against a slightly wrong one.
add_executable(golden_compare golden/compare.cpp)
engine_set_warnings(golden_compare STRICT)
add_custom_target(bless)

function(engine_golden name demo args)   # and then any -DVIDEO= or -DALLOW= for run.cmake
    set(run ${CMAKE_COMMAND} -DDEMO=$<TARGET_FILE:${demo}> "-DARGS=${args}" -DCOMPARE=$<TARGET_FILE:golden_compare> ${ARGN}
            -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/golden/${name}.ppm -DSHOT=${CMAKE_CURRENT_BINARY_DIR}/${name}.ppm)
    add_test(NAME golden.${name} COMMAND ${run} -P ${CMAKE_CURRENT_SOURCE_DIR}/golden/run.cmake)
    set_tests_properties(golden.${name} PROPERTIES LABELS golden)
    add_custom_target(bless_${name} COMMAND ${run} -DBLESS=ON -P ${CMAKE_CURRENT_SOURCE_DIR}/golden/run.cmake VERBATIM)
    add_dependencies(bless_${name} ${demo} golden_compare)
    add_dependencies(bless bless_${name})
endfunction()

engine_golden(sandbox    sandbox    "")                                              # Modules 2 and 3
engine_golden(hello_cube hello_cube "")                                              # 5.1
engine_golden(collector  collector  "--shot-steps 600")                              # 5.12: a game, played
engine_golden(lantern    gltf_view  "--model lantern.glb --env --hdr --bloom")       # 6.12, 6.13, 6.15, 6.19
engine_golden(glass      gltf_view  "--alpha --mips --aa 2 --spec-aa --aniso 4")     # 6.10, 6.11, 6.14
engine_golden(lamps      gltf_view  "--shadow 1024 --cascades 3 --lights --pcf 2")   # 6.8, 6.9, 6.17b
engine_golden(bumps      gltf_view  "--bumps 6")                                     # 6.7
engine_golden(mannequin  mannequin  "--clip 1 --time 1.0 --fade 0.5")                # 7.6, 7.7, 7.7b
engine_golden(bodies     bodies     "--t 2")                                         # 8.2
engine_golden(ragdoll    ragdoll    "--t 1")                                         # 8.10 to 8.12
engine_golden(character  character  "--auto --t 6")                                  # 8.13
engine_golden(courtyard  queries    "--auto --t 5")                                  # 8.14

# One that a graphics card draws (Lesson 9.5). Cards may round as they like, and put the samples
# of a pixel where they like, so this one may be out by three whole steps, and by those rules
# only: remove any one thing from the frame and it is out by twenty at least.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(video -DVIDEO=offscreen)
else()
    set(video -DVIDEO=)   # whatever the system has: there is a screen, or there is no card either
endif()
engine_golden(world world "" ${video} -DALLOW=3)
engine_golden(lamplighter lamplighter "--at 3.5" ${video} -DALLOW=3)                 # 9.14: a game, played
set_tests_properties(golden.world golden.lamplighter PROPERTIES LABELS gpu SKIP_REGULAR_EXPRESSION "SKIPPED")

engine_copy_dlls()   # last: it looks at every program made above
