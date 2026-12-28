# cmake/Package.cmake — from a program that runs here to one that runs anywhere.
#
# Lesson 9.12.
#
#     engine_package(world NAME "World" VERSION 1.0.0 IDENTIFIER org.engine-course.world)
#
# and then
#
#     cmake -S . -B build-ship -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENGINE_SHIP=ON
#     cmake --build build-ship --target package_world
#
# writes two archives into build-ship/packages/. One is for people, and one is for us:
#
#     World-1.0.0-linux-x86_64.tar.gz             the program and everything it needs
#     World-1.0.0-linux-x86_64-symbols.tar.gz     which address is which line. Keep it.
#
# In the first one, on Linux and Windows:            on macOS:
#
#     World-1.0.0-linux-x86_64/                      World-1.0.0-macos-arm64/
#         world                                          World.app/Contents/MacOS/world
#         libSDL3.so.0                                                      Frameworks/libSDL3.0.dylib
#         assets/  shaders/                                                 Resources/assets/ shaders/
#         licenses/                                                         Resources/licenses/
#         README.txt                                     README.txt
#
# THE BUILD DIRECTORY STAYS AS IT WAS. Everything here happens in `install`, which copies out of it.
# CPack would make the archives as well, and installers on top. Two commands are enough for us, and
# one can see what they do.

set(ENGINE_PACKAGING_DIR "${PROJECT_SOURCE_DIR}/packaging")

# For people who have no terminal, no compiler, and another system than we have.
option(ENGINE_SHIP "Build programs that are going to somebody else" OFF)

# ---- Licences ----------------------------------------------------------------
#
# `engine_license(SDL3 path/to/LICENSE.txt)`: said once, where the dependency is fetched, and copied into
# every package. All of ours may be given away with a program, and all of them ask for one
# thing in return: that their text goes with it.
function(engine_license name file)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "engine_license(${name}): there is no ${file}")
    endif()
    set_property(GLOBAL APPEND PROPERTY ENGINE_LICENSES "${name}|${file}")
endfunction()

# ---- What this system calls things -------------------------------------------
if(APPLE)
    set(engine_package_system macos)
elseif(WIN32)
    set(engine_package_system windows)
else()
    string(TOLOWER "${CMAKE_SYSTEM_NAME}" engine_package_system)
endif()
set(engine_package_processor "${CMAKE_SYSTEM_PROCESSOR}")
if(engine_package_processor STREQUAL "AMD64")
    set(engine_package_processor x86_64)   # Windows' name for the same thing
endif()

# SDL is a file of ours, too, as soon as we have compiled it. Microsoft's compiler writes the full path of
# each source file into it, for the messages of its assertions, and the path to its .pdb. SDL has thought of the
# first: whoever does not want that may say what `SDL_FILE` is (SDL_assert.h).
if(ENGINE_SHIP AND MSVC AND TARGET SDL3-shared)
    target_compile_definitions(SDL3-shared PRIVATE "SDL_FILE=\"SDL\"")
    target_link_options(SDL3-shared PRIVATE /PDBALTPATH:%_PDB%)
endif()

function(engine_package target)
    cmake_parse_arguments(PARSE_ARGV 1 p "" "NAME;VERSION;IDENTIFIER" "")
    set(component "${target}")
    set(full "${p_NAME}-${p_VERSION}-${engine_package_system}-${engine_package_processor}")

    # The program knows its own name: for the directory of its files, and for its log.
    target_compile_definitions(${target} PRIVATE
        "ENGINE_APP_NAME=\"${p_NAME}\"" "ENGINE_APP_VERSION=\"${p_VERSION}\"" "ENGINE_APP_IDENTIFIER=\"${p_IDENTIFIER}\"")

    if(ENGINE_SHIP)
        if(MSVC)
            # No black window beside ours. The path to the .pdb would be written into the program, with
            # the name of whoever built it: only the file's name, please. And a program with debug
            # information keeps everything that nobody calls, unless told otherwise.
            set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE ON)
            target_link_options(${target} PRIVATE /PDBALTPATH:%_PDB% /OPT:REF /OPT:ICF /INCREMENTAL:NO)
        elseif(APPLE)
            target_link_options(${target} PRIVATE -Wl,-dead_strip)
        else()
            # The C++ library goes into the program: ours may be newer than theirs. The C library cannot,
            # so build where that one is old (see the lesson, and .github/workflows/ci.yml).
            #
            # And leave out what nobody calls. That is not about size: a function of the C++ library that
            # we never use, `random_device`, wanted a newer C library than all the rest.
            target_link_options(${target} PRIVATE -static-libstdc++ -static-libgcc -Wl,--gc-sections)
        endif()
    endif()

    # ---- Where things go
    if(APPLE)
        set(app "${p_NAME}.app/Contents")
        set(program_dir "${app}/MacOS")
        set(library_dir "${app}/Frameworks")
        set(data_dir "${app}/Resources")   # SDL_GetBasePath() says this one, in a bundle
        set_target_properties(${target} PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
    else()
        set(program_dir ".")
        set(library_dir ".")
        set(data_dir ".")
        # "Look for libraries where I am." Without it, the loader looks where the system keeps its own,
        # and in the directory where this was BUILT.
        set_target_properties(${target} PROPERTIES INSTALL_RPATH "$ORIGIN")
    endif()

    install(TARGETS ${target} RUNTIME DESTINATION "${program_dir}" COMPONENT ${component})
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/assets" DESTINATION "${data_dir}" COMPONENT ${component})

    # Only the shaders that this system can read, and what SDL has to know about each.
    if(APPLE)
        set(formats PATTERN "*.msl")
    elseif(WIN32)
        set(formats PATTERN "*.dxil" PATTERN "*.spv")   # Direct3D, or Vulkan where there is a driver
    else()
        set(formats PATTERN "*.spv")
    endif()
    install(DIRECTORY "${ENGINE_SHADER_OUTPUT_DIR}/" DESTINATION "${data_dir}/shaders" COMPONENT ${component}
            FILES_MATCHING ${formats} PATTERN "*.json")

    install(CODE "
        file(GLOB shaders \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${data_dir}/shaders/*.json\")
        if(NOT shaders)
            message(FATAL_ERROR \"There are no compiled shaders to pack. Install shadercross (4.3), or say -DENGINE_PREBUILT_SHADERS=directory\")
        endif()"
        COMPONENT ${component})

    # SDL, beside the program and not in it: whoever has a newer one may put it there instead. The
    # file, under the name that the loader asks for; the others are links to it.
    if(TARGET SDL3::SDL3-shared)
        if(WIN32)
            install(FILES "$<TARGET_FILE:SDL3::SDL3-shared>" DESTINATION "${library_dir}" COMPONENT ${component})
        else()
            install(PROGRAMS "$<TARGET_FILE:SDL3::SDL3-shared>" DESTINATION "${library_dir}"
                    RENAME "$<TARGET_SONAME_FILE_NAME:SDL3::SDL3-shared>" COMPONENT ${component})
        endif()
    endif()

    # Microsoft's C++ library is not a part of Windows. It may be given away beside a program.
    if(MSVC)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
        include(InstallRequiredSystemLibraries)
        install(PROGRAMS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION "${library_dir}" COMPONENT ${component})
    endif()

    get_property(licenses GLOBAL PROPERTY ENGINE_LICENSES)
    foreach(entry IN LISTS licenses)
        string(REPLACE "|" ";" entry "${entry}")
        list(GET entry 0 name)
        list(GET entry 1 file)
        install(FILES "${file}" DESTINATION "${data_dir}/licenses" RENAME "${name}.txt" COMPONENT ${component})
    endforeach()

    # ---- For people
    if(APPLE)
        set(package_start "Open World.app. It is not signed by a developer whom Apple knows, so macOS refuses the first\ntime: System Settings, Privacy & Security, Open Anyway.")
        set(package_needs "a Mac with macOS ${CMAKE_OSX_DEPLOYMENT_TARGET} or newer, and Metal")
        set(package_files "~/Library/Application Support/${p_NAME}")
    elseif(WIN32)
        set(package_start "Unpack all of it, and start ${target}.exe. Windows does not know who made it, and asks: More info, Run anyway.")
        set(package_needs "Windows 10 or newer, and a graphics card with Direct3D 12 or Vulkan")
        set(package_files "%APPDATA%\\${p_NAME}")
    else()
        set(package_start "Start ${target}, from wherever you have unpacked it.")
        set(package_needs "a graphics card with a Vulkan driver")
        set(package_files "~/.local/share/${p_NAME}")
    endif()
    set(package_name "${p_NAME}")
    set(package_version "${p_VERSION}")
    set(package_target "${target}")
    set(package_identifier "${p_IDENTIFIER}")
    set(out "${CMAKE_CURRENT_BINARY_DIR}/${target}_package")
    configure_file("${ENGINE_PACKAGING_DIR}/README.txt.in" "${out}/README.txt" @ONLY NEWLINE_STYLE UNIX)
    install(FILES "${out}/README.txt" DESTINATION "." COMPONENT ${component})
    if(APPLE)
        configure_file("${ENGINE_PACKAGING_DIR}/Info.plist.in" "${out}/Info.plist" @ONLY)
        install(FILES "${out}/Info.plist" DESTINATION "${app}" COMPONENT ${component})
    endif()

    # ---- For us: which address is which line
    #
    # On Windows that is a file of its own already. Elsewhere it is in the program, and ten times as
    # large as the program itself. So: a copy of it in the archive with the symbols, and out of the one
    # that goes to people.
    if(MSVC)
        install(FILES "$<TARGET_PDB_FILE:${target}>" DESTINATION "." COMPONENT ${component}-symbols)
    else()
        set(files "${program_dir}/$<TARGET_FILE_NAME:${target}>|$<TARGET_FILE:${target}>")
        if(TARGET SDL3::SDL3-shared)
            list(APPEND files "${library_dir}/$<TARGET_SONAME_FILE_NAME:SDL3::SDL3-shared>|$<TARGET_FILE:SDL3::SDL3-shared>")
        endif()
        set(apple FALSE)
        set(bundle "")
        if(APPLE)
            set(apple TRUE)
            set(bundle "${p_NAME}.app")
        endif()
        foreach(part ${component} ${component}-symbols)
            install(CODE "
                set(part \"${part}\")
                set(symbols_part \"${component}-symbols\")
                set(files \"${files}\")
                set(apple ${apple})
                set(bundle \"${bundle}\")
                set(objcopy \"${CMAKE_OBJCOPY}\")
                set(strip \"${CMAKE_STRIP}\")
                include(\"${ENGINE_PACKAGING_DIR}/split_symbols.cmake\")"
                COMPONENT ${part})
        endforeach()
    endif()

    # ---- The two archives
    set(packages "${CMAKE_BINARY_DIR}/packages")
    if(WIN32 OR APPLE)
        set(archive zip)
        set(archive_flags cf)
        set(archive_format --format=zip)
    else()
        set(archive tar.gz)
        set(archive_flags czf)
        set(archive_format)
    endif()
    set(commands "")
    foreach(part ${component} ${component}-symbols)
        set(folder "${full}")
        if(NOT part STREQUAL component)
            string(APPEND folder "-symbols")
        endif()
        list(APPEND commands
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${packages}/${folder}" "${packages}/${folder}.${archive}"
            COMMAND ${CMAKE_COMMAND} --install "${CMAKE_BINARY_DIR}" --config $<CONFIG> --component ${part} --prefix "${packages}/${folder}"
            COMMAND ${CMAKE_COMMAND} -E chdir "${packages}" ${CMAKE_COMMAND} -E tar ${archive_flags} "${folder}.${archive}" ${archive_format} "${folder}")
    endforeach()
    add_custom_target(package_${target} ${commands} VERBATIM COMMENT "Packing ${full}")
    add_dependencies(package_${target} ${target})
endfunction()
