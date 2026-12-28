# packaging/split_symbols.cmake — take the debug information out of what goes to people. Lesson 9.12.
#
# Included by the install scripts that cmake/Package.cmake writes, once for each of the two archives:
#
#   part           which archive this is; symbols_part is the one with the symbols
#   files          "where it was installed|where it was built", for each program and library
#   apple, bundle  whether this is macOS, and the .app that must be signed when all is done
#   objcopy strip  the tools
set(root "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result ERROR_VARIABLE error)
    if(NOT result EQUAL 0)
        string(REPLACE ";" " " command "${ARGN}")
        message(FATAL_ERROR "${command}\n${error}")
    endif()
endfunction()

foreach(entry IN LISTS files)
    string(REPLACE "|" ";" entry "${entry}")
    list(GET entry 0 installed)
    list(GET entry 1 built)
    get_filename_component(name "${installed}" NAME)

    if(part STREQUAL symbols_part)
        file(MAKE_DIRECTORY "${root}")
        if(apple)
            run(xcrun dsymutil "${built}" -o "${root}/${name}.dSYM")
        else()
            run("${objcopy}" --only-keep-debug "${built}" "${root}/${name}.debug")
        endif()
    elseif(apple)
        run("${strip}" -S -x "${root}/${installed}")
    else()
        # The note says how the other file is called and what its checksum is. A debugger that has both
        # finds one from the other, and does not take the wrong one.
        set(debug "${CMAKE_CURRENT_BINARY_DIR}/${name}.debug")
        run("${objcopy}" --only-keep-debug "${built}" "${debug}")
        run("${strip}" --strip-unneeded "${root}/${installed}")
        run("${objcopy}" "--add-gnu-debuglink=${debug}" "${root}/${installed}")
        file(REMOVE "${debug}")
    endif()
endforeach()

# A signature covers every byte, so it comes last. This one, "-", names nobody. It only says that
# nothing has changed since, and without it a Mac with Apple's own processor does not start a program.
if(apple AND NOT part STREQUAL symbols_part)
    run(codesign --force --deep --sign - "${root}/${bundle}")
endif()
