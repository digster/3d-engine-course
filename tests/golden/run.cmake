# tests/golden/run.cmake — draw a demo's picture and compare it with its golden.
#
#     cmake -DDEMO=path/to/demo "-DARGS=--t 2" -DCOMPARE=path/to/golden_compare
#           -DGOLDEN=bodies.ppm -DSHOT=where/to/put/it.ppm [-DBLESS=ON] -P run.cmake
#
# A CMake script because it is the one shell all three platforms have.
separate_arguments(arguments NATIVE_COMMAND "${ARGS}")
file(REMOVE "${SHOT}")
set(ENV{SDL_VIDEODRIVER} dummy)   # no window, and no sound card
set(ENV{SDL_AUDIODRIVER} dummy)
set(ENV{SDL_ASSERT} abort)        # and nobody to answer a debug build's question
execute_process(COMMAND "${DEMO}" ${arguments} --shot "${SHOT}" RESULT_VARIABLE drew OUTPUT_VARIABLE said ERROR_VARIABLE said TIMEOUT 120)
if(NOT drew EQUAL 0 OR NOT EXISTS "${SHOT}")
    message(FATAL_ERROR "the demo did not draw a picture (${drew}):\n${said}")
endif()
if(BLESS)
    execute_process(COMMAND "${COMPARE}" "${SHOT}" "${GOLDEN}" --write COMMAND_ERROR_IS_FATAL ANY)
else()
    execute_process(COMMAND "${COMPARE}" "${SHOT}" "${GOLDEN}" RESULT_VARIABLE same OUTPUT_VARIABLE verdict)
    message(STATUS "${verdict}")
    if(NOT same EQUAL 0)
        message(FATAL_ERROR "the picture has changed. If it should have:  cmake --build build --target bless")
    endif()
endif()
