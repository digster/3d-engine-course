# cmake/BuildRules.cmake — what our code may not do, said to the compiler.
#
# Lessons 9.1 and 9.2. The course has had three rules since its first page: no exceptions, no
# RTTI, and every warning fixed. Until this file the first two were in the style guide
# and nowhere else, so a `throw` in the engine compiled.
#
# DIRECTORY SCOPE, AND THAT IS THE POINT. `add_compile_options` applies to every target
# created after it in this directory and the ones below it: engine/, demos/, tests/, and
# whatever Module 9 adds next. A function each target has to remember to call is a rule
# with a hole in it for every target that forgets. SDL was created in another directory,
# and ImGui before this file is included, so the OPTIONS reach neither. (The DEFINITIONS
# below do reach ImGui, which shares our directory: a definition is added to targets that
# exist already. That is what we want of them, one standard library with one set of rules.)

# ---- No exceptions, no RTTI --------------------------------------------------
#
# WHOLE PROGRAM, NOT ONLY THE ENGINE, and the reason is not tidiness. Compiled like this,
# a function has no list of what to clean up, and an exception thrown on the far side of
# it does NOT stop there: it passes through, running no destructors on the way, to the
# nearest `catch` it can find. (Even `noexcept` stops working: it is that same list.) With
# no `catch` anywhere in the program there is nowhere for it to go, and the runtime ends
# the program at the throw, with the stack still standing for a debugger to look at.
#
# The standard library was compiled with exceptions and may still throw: `new` when
# memory runs out, `.at()` out of range. In a program built this way both are the end of
# it, which is what a game wants of the first and what an assertion would do of the second.
if(MSVC)
    # CMake puts /EHsc in the default flags, and two contradictory /EH options are a
    # warning on every file. _HAS_EXCEPTIONS=0 tells the standard library's headers.
    string(REGEX REPLACE "/EH[a-z]+" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    add_compile_options(/EHs-c- /GR-)
    add_compile_definitions(_HAS_EXCEPTIONS=0)
else()
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
endif()

# ---- The arithmetic that was written ----------------------------------------------
#
# Lesson 9.2. Some processors can do `a * b + c` in one instruction and round once instead of
# twice. Where there is one, GCC and Clang use it without being asked. ARM always has one, so
# on a Mac the same engine did slightly different sums. It is a little faster and a little
# more accurate, and it broke a promise: in `a * b - c * d` only ONE of the products goes
# unrounded, so swapping them no longer gives exactly minus the answer. Two triangles that
# share an edge each concluded that a ray along it belonged to the other, and it fell through
# (8.14). It is also why two machines given the same level drifted apart.
#
# So: off. `std::fma` still means fma, for whoever wants one. Visual Studio 2022 does not fuse
# unless told to (/fp:contract), so there is nothing to say to it.
if(NOT MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-ffp-contract=off>)
endif()

# ---- The standard library checks its arguments ---------------------------------
#
# `v[i]` with i out of range is undefined behaviour, which in practice means it reads
# whatever is there. All three standard libraries can check instead, and stop. None of
# these modes changes the layout of a container, so code built with and without them links.
#
# ON EXCEPT IN Release. It costs one to four per cent of the time of what we measured, and
# about 75 KB of messages (Lesson 9.1 §7), and a development build is where somebody is
# watching. RelWithDebInfo keeps it, because that is what CI and testers run.
set(ENGINE_HARDENED_STL "$<NOT:$<CONFIG:Release>>")
add_compile_definitions(
    $<${ENGINE_HARDENED_STL}:_GLIBCXX_ASSERTIONS>                                       # GCC's
    $<${ENGINE_HARDENED_STL}:_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST>        # Clang's
    $<${ENGINE_HARDENED_STL}:_MSVC_STL_HARDENING=1>)                                    # Microsoft's
