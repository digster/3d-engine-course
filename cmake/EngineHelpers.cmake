# cmake/EngineHelpers.cmake — the things every target in this project needs
# to say, said once.
#
# Lesson 5.1. Before the split there was one target, so "set the warning flags"
# and "copy the assets" were two lines in the middle of the one CMakeLists.txt.
# With four targets in three directories they would be twelve lines in three
# files, drifting apart at the speed of whoever edits one and not the others.
#
# A function is the fix, and it is the same fix as everywhere else in this
# course: one rule, one place, many callers.

# ---- engine_set_warnings ----------------------------------------------------
#
# Our warning discipline (cpp-style §9), applied to OUR targets only and never to
# SDL or stb. Third-party code is compiled with its own flags; holding somebody
# else's library to /W4 produces noise we cannot act on and would eventually
# train us to ignore the ones we can.
#
# Lesson 9.1: `STRICT` is for the engine, whose headers everybody includes and whose
# arithmetic everybody trusts. The demos get the first line. What each flag is for, and
# the two we tried and turned down, is that lesson's §5.
#
#   -Wshadow             a name declared inside hides the one outside
#   -Wconversion         an int put in a float, or a double in a float, unasked
#   -Wsign-conversion    a -1 put in an unsigned
#   -Wdouble-promotion   arithmetic quietly done in double
#   -Wold-style-cast     (T)x, which is whichever of four casts happens to compile
#   -Wnon-virtual-dtor   deleting through a base that cannot find the derived destructor
#   -Woverloaded-virtual a function that looks like an override and is a new function
#   -Wcast-qual, -Wcast-align, -Wundef
#
# WARNINGS ARE ERRORS WHERE NOBODY IS THINKING, AND NOT WHERE SOMEBODY IS.
# ENGINE_WERROR is off by default, so a new compiler with a new warning does not stop
# your evening's work; CI turns it on, so nothing reaches the main branch with one.
function(engine_set_warnings target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "STRICT" "" "")
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /Zc:__cplusplus)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wshadow)
        if(arg_STRICT)
            target_compile_options(${target} PRIVATE
                -Wconversion -Wsign-conversion -Wdouble-promotion -Wold-style-cast
                -Wnon-virtual-dtor -Woverloaded-virtual -Wcast-qual -Wcast-align -Wundef
                # Part of -Wconversion everywhere but in Apple's Clang, which leaves it
                # out and says nothing. tests/build_rules/loses_digits.cpp found that.
                $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wimplicit-int-float-conversion>)
        endif()
    endif()
    set_target_properties(${target} PROPERTIES COMPILE_WARNING_AS_ERROR ${ENGINE_WERROR})
endfunction()

# ---- engine_system_headers ----------------------------------------------------
#
# Say that a library's headers are not ours, so that a warning inside one is not our
# warning. The style guide said we did this from the first lesson; the build did not,
# and it only started to matter when the flags above arrived (Lesson 9.1).
#
# A target remembers its include directories, and separately which of those are SYSTEM.
# CMake 3.25 has a keyword that sets the second when a dependency is fetched. Our floor
# is 3.24, so we copy the one list into the other.
function(engine_system_headers)
    foreach(target IN LISTS ARGN)
        if(NOT TARGET ${target})
            continue()
        endif()
        get_target_property(real ${target} ALIASED_TARGET)   # SDL3::SDL3 is a nickname
        if(NOT real)
            set(real ${target})
        endif()
        get_target_property(dirs ${real} INTERFACE_INCLUDE_DIRECTORIES)
        if(dirs)
            set_property(TARGET ${real} APPEND PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${dirs}")
        endif()
    endforeach()
endfunction()

# ---- engine_copy_dlls -------------------------------------------------------
#
# Lesson 9.2. Call it at the END of a CMakeLists.txt that makes programs: every executable
# made in that directory gets the DLLs it needs copied next to it. Windows looks for a DLL in
# the program's own folder and on PATH, and nowhere near where SDL was built. (Linux and
# macOS write the library's address into the program, so there it does nothing.)
#
# Until 9.2 the course built on Windows and did not run there: "SDL3.dll was not found". CI
# compiled every commit with Visual Studio and never started anything, so nobody knew. The
# first program it ran was the first test.
function(engine_copy_dlls)
    if(NOT WIN32)
        return()
    endif()
    get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS targets)
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE")
            # TARGET_RUNTIME_DLLS is every DLL the program is linked with. It may be empty,
            # and copying nothing is an error, so then it is `cmake -E true` instead.
            set(dlls "$<TARGET_RUNTIME_DLLS:${target}>")
            set(any "$<BOOL:${dlls}>")
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E
                        "$<IF:${any},copy_if_different;${dlls};$<TARGET_FILE_DIR:${target}>,true>"
                COMMAND_EXPAND_LISTS
                VERBATIM)
        endif()
    endforeach()
endfunction()

# ---- engine_use_assets ------------------------------------------------------
#
# Put assets/ next to the executable. Lesson 3.5's rule is that the program finds
# its data with SDL_GetBasePath() — the directory the binary lives in — and never
# relative to the working directory, which is wherever the user happened to be
# standing. So the data has to BE there, and putting it there is the build's job.
#
# $<TARGET_FILE_DIR:...> is a GENERATOR EXPRESSION: a value CMake cannot know at
# configure time and resolves when it writes the build rules. It matters because
# multi-config generators (Visual Studio, Xcode) put the binary in Debug/ or
# Release/, and a hard-coded path would be right in at most one of them.
# Until Lesson 9.8 this was a command that ran after LINKING, so it copied when code had changed
# and not when an asset had: edit a level, build, and see the old one. Now the copy depends on the
# files. It is one target for all programs of a directory, because they share the copy, and because
# two programs that were linked at the same moment used to copy the same files at the same moment.
function(engine_use_assets target)
    cmake_path(GET CMAKE_CURRENT_BINARY_DIR FILENAME here)
    set(assets "assets_of_${here}")
    if(NOT TARGET ${assets})
        file(GLOB_RECURSE files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/*")
        set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${assets}_$<CONFIG>.stamp")
        add_custom_command(
            OUTPUT "${stamp}"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:${target}>/assets"
            COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
            DEPENDS ${files}
            COMMENT "Copying assets beside the programs in ${here}/"
            VERBATIM)
        add_custom_target(${assets} DEPENDS "${stamp}")

        # Lesson 9.9. And a note about where the originals are, so that a program in development
        # reads those and notices when they change. See engine/core/build_tree.hpp.
        file(GENERATE OUTPUT "$<TARGET_FILE_DIR:${target}>/build_tree.txt" CONTENT
"// Written by CMake. A program that finds this beside it reads the originals and not the copies.
// Do not send it to anybody.
source \"${CMAKE_SOURCE_DIR}\"
build \"${CMAKE_BINARY_DIR}\"
cmake \"${CMAKE_COMMAND}\"
config \"$<CONFIG>\"
shaders shaders_of_${here}
shaders_done \"${CMAKE_CURRENT_BINARY_DIR}/shaders_of_${here}_$<CONFIG>.stamp\"
")
    endif()
    add_dependencies(${target} ${assets})
endfunction()

# ---- engine_use_shaders -----------------------------------------------------
#
# Depend on every compiled shader, and copy them next to the executable for the
# same reason assets go there.
#
# The dependency half is not optional. The custom commands in Shaders.cmake
# produce files nobody asked for; a custom command with no consumer is never run,
# and the result is a build that succeeds and produces nothing — the classic
# CMake shader mistake. `add_dependencies` is what gives them a consumer.
function(engine_use_shaders target)
    get_property(shader_targets GLOBAL PROPERTY ENGINE_SHADER_TARGETS)
    if(shader_targets)
        add_dependencies(${target} ${shader_targets})
    endif()

    # ---- The copy, and why it is NOT a POST_BUILD command -------------------
    #
    # It was one until Lesson 6.13, and the bug that changed it is worth keeping
    # in front of you because it is silent and it survives a full rebuild.
    #
    # A POST_BUILD command runs when ITS TARGET is rebuilt. Edit only a shader and
    # the shader target recompiles — but no demo has any reason to relink, so the
    # POST_BUILD never fires and every program keeps the copy of the shader it was
    # last linked beside. The build reports success, the new HLSL is genuinely
    # compiled and sitting in build/shaders/, and the running program uses the old
    # one. 6.13's harness spent an afternoon measuring a bloom composite that the
    # deployed shader did not contain.
    #
    # The fix is the standard CMake shape: a command whose OUTPUT is a stamp file
    # and whose DEPENDS are the compiled shader FILES, wrapped in a target the
    # executable depends on. Now a changed shader makes the stamp out of date,
    # which makes the copy run, which happens BEFORE the executable is considered
    # built rather than after.
    #
    # Must not fail when the toolchain was missing and nothing was compiled. It
    # does not, because Shaders.cmake creates the output directory at configure
    # time, BEFORE it decides whether it can compile anything — so the worst case
    # here is copying an empty directory, and the program then reports the
    # absence at startup. A better error, in a course that teaches acquiring the
    # tool, than a build that stops.
    #
    # One copy for all the programs of a directory, since Lesson 9.9, for the reason that
    # `engine_use_assets` gives. And a running program can ask for this target by its name.
    cmake_path(GET CMAKE_CURRENT_BINARY_DIR FILENAME here)
    set(copies "shaders_of_${here}")
    if(TARGET ${copies})
        add_dependencies(${target} ${copies})
        return()
    endif()
    get_property(shader_outputs GLOBAL PROPERTY ENGINE_SHADER_OUTPUTS)
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${copies}_$<CONFIG>.stamp")

    add_custom_command(
        OUTPUT "${stamp}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${ENGINE_SHADER_OUTPUT_DIR}" "$<TARGET_FILE_DIR:${target}>/shaders"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
        DEPENDS ${shader_outputs}
        COMMENT "Copying compiled shaders beside the programs in ${here}/"
        VERBATIM)

    add_custom_target(${copies} DEPENDS "${stamp}")

    # ---- Lesson 6.15 found this one, and it only bites on a NEW shader ------
    #
    # The stamp above DEPENDS on shader FILES, and those files are produced by
    # custom commands declared in the TOP-LEVEL directory while this target lives
    # in `demos/`. The Makefile generator cannot resolve a cross-directory file
    # dependency on its own: it needs a target-level edge as well, or it emits
    #
    #     No rule to make target `shaders/skybox.frag.json',
    #     needed by `demos/sandbox_shaders.stamp'
    #
    # **And the reason nobody hit it for fourteen lessons is the nastiest part.**
    # Once a shader has been built once, the file EXISTS, and make is perfectly
    # happy to depend on an existing file it has no rule for. So every shader
    # added before this one worked from the second build onward, and the bug sat
    # there waiting for the next person to add a shader — or for anyone to build
    # from a clean tree, where it would have fired on all twenty-three at once.
    #
    # The fix is one line: depend on the shader TARGETS too, not just their
    # output files. `add_dependencies` between targets is what the generator
    # needs to place the rules in an order it can follow.
    if(shader_targets)
        add_dependencies(${copies} ${shader_targets})
    endif()

    add_dependencies(${target} ${copies})
endfunction()
