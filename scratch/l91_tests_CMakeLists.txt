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
