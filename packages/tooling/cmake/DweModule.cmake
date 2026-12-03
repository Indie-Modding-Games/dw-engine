# Module helpers. Every engine and game module is declared with dwe_add_module, which applies the project options
# and enforces the layer rules of apps/docs/architecture/dependency-rules.md at configure time.

# The layers, from the bottom up. A module may depend on its own layer or the layers below it.
set(DWE_LAYERS core base systems services game session presentation features apps)
# The modules a layer may not use although they are below it, and what to do instead
# (apps/docs/architecture/modules.md#layers). modules is the module framework (packages/engine/modules).
set(DWE_LAYER_FORBIDS_game rhi platform modules)
set(DWE_LAYER_FORBIDS_session rhi platform render)
set(DWE_LAYER_FORBIDS_presentation rhi platform render)
set(DWE_LAYER_FORBIDS_features rhi platform)
set(DWE_LAYER_INSTEAD_game "the domain declares a port and its feature fills it and registers it with the modules")
set(DWE_LAYER_INSTEAD_session "it runs without a window (dwe-sim, tests): take a port the app fills")
set(DWE_LAYER_INSTEAD_presentation "build view models and let the app draw them")
set(DWE_LAYER_INSTEAD_features "take a port that the app, the composition root, fills")
# The only module that links SDL; the rest reach the window and the devices through it.
set(DWE_SDL_OWNER platform)
set(DWE_SDL_LIBRARY "^SDL3::")
set(DWE_RULES_DOC "apps/docs/architecture/modules.md")
# The folders hold the layers too: packages/engine the engine's (core to services), packages/game the game's,
# packages/features the features', the rest of packages/ the libraries above them, and apps/ the programs. A package
# never depends on something under apps/. Each folder group, by the first prefix that matches.
set(DWE_ENGINE_LAYERS core base systems services)
set(DWE_FOLDER_GROUPS "packages/engine/=engine" "packages/game/=game" "packages/features/=feature" "packages/=package"
    "apps/=app")
set(DWE_GROUP_LAYER_game game)
set(DWE_GROUP_LAYER_feature features)
# A feature's package shares its folder name with its game module, so its name takes this suffix (packages/tooling/packages.py).
set(DWE_FEATURE_PACKAGE_SUFFIX _feature)
# The exit code of a test run whose every case skipped (packages/testing/support/src/TestSkip.hpp).
set(DWE_SKIPPED_TEST_EXIT_CODE 77)

# CMake's default flags for MSVC-style compilers turn exceptions on; the project builds without them (ADR 0007).
if(MSVC)
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

# CMake has no system include flag for clang-cl, so the headers of the dependencies come in with -I and their
# warnings fail the build. -imsvc makes them system headers, as -isystem does on Linux.
if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT CMAKE_INCLUDE_SYSTEM_FLAG_CXX)
    set(CMAKE_INCLUDE_SYSTEM_FLAG_C "-imsvc ")
    set(CMAKE_INCLUDE_SYSTEM_FLAG_CXX "-imsvc ")
endif()

# On Windows a program's char strings (argv, paths made from std::string, the CRT's file functions) use the system's
# ANSI code page unless its manifest asks for UTF-8 (Windows 10 1903 and later). Every program of the project embeds
# this manifest, the tests too, so a path is UTF-8 on every system: one under %APPDATA% with a user name outside the
# ANSI code page works.
set(DWE_UTF8_MANIFEST "${CMAKE_CURRENT_LIST_DIR}/windows/utf8.manifest")

function(dwe_use_utf8 target)
    if(WIN32)
        target_sources(${target} PRIVATE ${DWE_UTF8_MANIFEST})
    endif()
endfunction()

option(DWE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
# A package build (packages/tooling/package_*.sh) names no folder of the build machine: the programs find their packs next
# to the executable instead of in the source tree, and source file names (__FILE__) are relative to it.
option(DWE_PACKAGE "Build the programs of a package, without the build machine's folders" OFF)
if(DWE_PACKAGE AND NOT MSVC)
    add_compile_options("-ffile-prefix-map=${PROJECT_SOURCE_DIR}/=")
elseif(DWE_PACKAGE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    # clang-cl takes clang's own options through /clang:.
    add_compile_options("/clang:-ffile-prefix-map=${PROJECT_SOURCE_DIR}/=")
endif()
if(DWE_PACKAGE AND MSVC)
    # A Windows program names its debug file (.pdb) in its header; the package's names only the file, which is shipped
    # apart (packages/tooling/package_windows.sh), and not the build folder.
    add_link_options("/PDBALTPATH:%_PDB%")
endif()
set(DWE_SANITIZERS "" CACHE STRING "Sanitizers to enable, separated by semicolons (address;undefined)")

function(_dwe_layer_index layer out)
    list(FIND DWE_LAYERS "${layer}" index)
    if(index EQUAL -1)
        message(FATAL_ERROR "Unknown layer '${layer}'. Known layers: ${DWE_LAYERS}")
    endif()
    set(${out} ${index} PARENT_SCOPE)
endfunction()

# The folder group of the current directory (DWE_FOLDER_GROUPS), or other.
function(_dwe_folder_group out)
    cmake_path(RELATIVE_PATH CMAKE_CURRENT_SOURCE_DIR BASE_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE folder)
    foreach(entry IN LISTS DWE_FOLDER_GROUPS)
        string(REPLACE "=" ";" entry "${entry}")
        list(GET entry 0 prefix)
        list(GET entry 1 group)
        string(FIND "${folder}/" "${prefix}" at)
        if(at EQUAL 0)
            set(${out} ${group} PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${out} other PARENT_SCOPE)
endfunction()

# Fails the configuration if <name> in <layer>, declared in the current directory, may not depend on each of <deps>.
function(_dwe_check_deps name layer)
    _dwe_layer_index(${layer} own)
    _dwe_folder_group(group)
    if(group STREQUAL "engine" AND NOT layer IN_LIST DWE_ENGINE_LAYERS)
        message(FATAL_ERROR "${name}: a module of packages/engine must be in one of the layers ${DWE_ENGINE_LAYERS}")
    endif()
    if(DEFINED DWE_GROUP_LAYER_${group} AND NOT layer STREQUAL DWE_GROUP_LAYER_${group})
        message(FATAL_ERROR "${name}: a module of the ${group} folders must be in the ${DWE_GROUP_LAYER_${group}} "
            "layer. See ${DWE_RULES_DOC}#layers")
    endif()
    foreach(dep IN LISTS ARGN)
        get_property(dep_layer GLOBAL PROPERTY DWE_LAYER_${dep})
        if(NOT dep_layer)
            message(FATAL_ERROR "${name}: unknown module '${dep}'; declare it before its users")
        endif()
        get_property(dep_group GLOBAL PROPERTY DWE_GROUP_${dep})
        if(group STREQUAL "engine" AND NOT dep_group STREQUAL "engine")
            message(FATAL_ERROR "${name}: the engine may only use the engine, not ${dep} (${dep_group}); keep the "
                "engine free of game knowledge and let the game fill an engine port. See ${DWE_RULES_DOC}#layers")
        endif()
        if(NOT group STREQUAL "app" AND dep_group STREQUAL "app")
            message(FATAL_ERROR "${name}: a package may not depend on ${dep}, which is under apps/; move what you "
                "need into a package. See ${DWE_RULES_DOC}#folders")
        endif()
        if(dep STREQUAL "formats" AND NOT name STREQUAL "dwx")
            message(FATAL_ERROR "${name}: only dwx may use formats; the runtime never reads PS1 formats")
        endif()
        _dwe_layer_index(${dep_layer} theirs)
        if(theirs GREATER own)
            message(FATAL_ERROR "${name} (${layer}) may not depend on ${dep} (${dep_layer}): dependencies only go "
                "down; move the shared part down or declare a port the upper layer fills. See ${DWE_RULES_DOC}#layers")
        endif()
        if(layer STREQUAL "game" AND dep_layer STREQUAL "game")
            message(FATAL_ERROR "${name}: game modules may not use each other directly (${dep}); declare the "
                "interface you need in ${name} and let session join them. See ${DWE_RULES_DOC}#exports")
        endif()
        if(dep IN_LIST DWE_LAYER_FORBIDS_${layer})
            message(FATAL_ERROR "${name}: the ${layer} layer may not use ${dep}; ${DWE_LAYER_INSTEAD_${layer}}. "
                "See ${DWE_RULES_DOC}#layers")
        endif()
    endforeach()
endfunction()

# Fails the configuration if <name> links SDL and is not its owner.
function(_dwe_check_libs name)
    foreach(lib IN LISTS ARGN)
        if(lib MATCHES "${DWE_SDL_LIBRARY}" AND NOT name STREQUAL DWE_SDL_OWNER)
            message(FATAL_ERROR "${name}: only ${DWE_SDL_OWNER} links SDL (${lib}); use the ${DWE_SDL_OWNER} "
                "module's API, or add what you need to it. See ${DWE_RULES_DOC}#platform")
        endif()
    endforeach()
endfunction()

# Applies the language level, warnings, exceptions policy and sanitizers to a target of the project.
function(dwe_apply_options target)
    target_compile_features(${target} PUBLIC cxx_std_26)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    set(warnings -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wnon-virtual-dtor -Wold-style-cast
        -Wimplicit-fallthrough)
    if(MSVC)
        # clang-cl takes clang's -W options as they are, but its -Wall means -Weverything, as cl's /Wall does: /W4 is
        # clang's -Wall -Wextra. Exceptions are off in the compiler and in the MSVC STL.
        target_compile_options(${target} PRIVATE /W4 ${warnings} /EHs-c-)
        # Without exceptions at() cannot report anything, so the STL checks indexing instead: debug builds already
        # do with _ITERATOR_DEBUG_LEVEL=2, and hardening adds the cheap checks to the others.
        target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0 _MSVC_STL_HARDENING=1)
        # The CRT marks standard functions such as getenv as deprecated in favour of its own _s variants, which the
        # code does not use: it stays standard C++.
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
        if(DWE_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra ${warnings} -fno-exceptions)
        # Without exceptions at() cannot report anything, so libc++ checks indexing and other preconditions instead.
        target_compile_definitions(${target} PRIVATE
            _LIBCPP_HARDENING_MODE=$<IF:$<CONFIG:Debug>,_LIBCPP_HARDENING_MODE_EXTENSIVE,_LIBCPP_HARDENING_MODE_FAST>)
        if(DWE_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
    if(DWE_SANITIZERS)
        list(JOIN DWE_SANITIZERS "," sanitizers)
        target_compile_options(${target} PRIVATE -fsanitize=${sanitizers} -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=${sanitizers})
    endif()
endfunction()

# The test cases on the user's disc are named "the user's disc: ..." and read the whole disc, which takes minutes. Each
# one is a test of its own, labelled slow, so they run in parallel and the check of every commit can leave them out
# (ctest -LE slow); without DWE_DISC they pass at once. The cases are found by reading the sources when configuring,
# and <name>.disc runs any case added since, so none is ever skipped. An entry whose filter matches no case fails
# (packages/testing/main.cpp). With shards above 1 the other cases run as <name>.1 to <name>.<shards>, side by side, and
# <name>.shards checks that together they run every case once.
function(_dwe_add_tests name target shards)
    set(disc "the user's disc")
    set(others "--test-case-exclude=${disc}*")
    if(shards GREATER 1)
        set(tests "")
        foreach(shard RANGE 1 ${shards})
            add_test(NAME ${name}.${shard} COMMAND ${target} ${others} --dwe-shard=${shard}/${shards})
            list(APPEND tests ${name}.${shard})
        endforeach()
        add_test(NAME ${name}.shards
            COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:${target}> "-DARGUMENT=${others}" -DSHARDS=${shards}
                -P ${PROJECT_SOURCE_DIR}/packages/tooling/cmake/check_shards.cmake)
        list(APPEND tests ${name}.shards)
    else()
        add_test(NAME ${name} COMMAND ${target} ${others})
        set(tests ${name})
    endif()
    set(found "")
    foreach(source IN LISTS ARGN)
        # The whole file, so a name that clang-format moves to the line after TEST_CASE( is found too.
        file(READ ${source} text)
        string(REGEX MATCHALL "TEST_CASE\\([ \t\r\n]*\"${disc}[^\"]*\"" cases "${text}")
        # Editing a source with disc cases configures again, so a renamed case gets its entry on the next build.
        if(cases)
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${source})
        endif()
        foreach(case IN LISTS cases)
            string(REGEX REPLACE "^TEST_CASE\\([ \t\r\n]*\"([^\"]*)\"$" "\\1" case_name "${case}")
            # A comma separates doctest's filters: ? matches it.
            string(REPLACE "," "?" filter "${case_name}")
            add_test(NAME "${name}: ${case_name}" COMMAND ${target} "--test-case=${filter}")
            set_tests_properties("${name}: ${case_name}" PROPERTIES LABELS slow COST 1000)
            list(APPEND tests "${name}: ${case_name}")
            list(APPEND found "${filter}")
        endforeach()
    endforeach()
    set(rest "--test-case=${disc}*")
    if(found)
        list(JOIN found "," found)
        list(APPEND rest "--test-case-exclude=${found}")
    endif()
    # The catch-all usually matches nothing: packages/testing/main.cpp lets it pass then.
    add_test(NAME ${name}.disc COMMAND ${target} ${rest} --dwe-allow-no-match)
    set_tests_properties(${name}.disc PROPERTIES LABELS slow)
    list(APPEND tests ${name}.disc)
    set_tests_properties(${tests} PROPERTIES SKIP_RETURN_CODE ${DWE_SKIPPED_TEST_EXIT_CODE})
    dwe_label_tests(${tests})
endfunction()

# The package of the current directory is the name of its folder (packages/engine/core is core, apps/game is game; a
# feature's takes DWE_FEATURE_PACKAGE_SUFFIX). Its tests carry it as a ctest label and its targets are built by the
# target pkg_<package>, so packages/tooling/dev.sh can build and test one package (--filter): pkg_<package>_code builds its
# libraries and programs, pkg_<package>_tests its test programs and what they run (--part).
function(_dwe_package out)
    cmake_path(GET CMAKE_CURRENT_SOURCE_DIR FILENAME package)
    _dwe_folder_group(group)
    if(group STREQUAL "feature")
        string(APPEND package ${DWE_FEATURE_PACKAGE_SUFFIX})
    endif()
    set(${out} ${package} PARENT_SCOPE)
endfunction()

# dwe_label_tests(<tests...>): labels tests with the package of the current directory.
function(dwe_label_tests)
    _dwe_package(package)
    set_property(TEST ${ARGN} APPEND PROPERTY LABELS ${package})
endfunction()

function(_dwe_package_targets package)
    if(NOT TARGET pkg_${package})
        add_custom_target(pkg_${package})
        add_custom_target(pkg_${package}_code)
        add_custom_target(pkg_${package}_tests)
        add_dependencies(pkg_${package} pkg_${package}_code pkg_${package}_tests)
    endif()
endfunction()

# dwe_add_to_package(<targets...>): builds the targets with pkg_<package> of the current directory, a test program
# (named *_tests) with its tests part and the rest with its code part.
function(dwe_add_to_package)
    _dwe_package(package)
    _dwe_package_targets(${package})
    foreach(target IN LISTS ARGN)
        if(target MATCHES "_tests$")
            add_dependencies(pkg_${package}_tests ${target})
        else()
            add_dependencies(pkg_${package}_code ${target})
        endif()
    endforeach()
endfunction()

# dwe_add_to_package_tests(<targets...>): builds programs that the package's tests run with its tests part too.
function(dwe_add_to_package_tests)
    _dwe_package(package)
    _dwe_package_targets(${package})
    add_dependencies(pkg_${package}_tests ${ARGN})
endfunction()

# dwe_add_module(<name> LAYER <layer> SOURCES <files...> [DEPS <modules...>] [PUBLIC_LIBS <libs...>]
#                [PRIVATE_LIBS <libs...>] [TEST_LIBS <libs...>] [NESTED_TESTS] [TEST_SHARDS <count>])
# Declares the static library dwe::<name> from the current directory: include/ is public, src/ is private, and every
# tests/*.cpp file becomes part of the module's test executable. A flat package (D14, no include/ folder) exports its
# src/ instead: its public headers sit at the root of src/ and are included by name. NESTED_TESTS takes the tests/ subfolders too, for a
# module whose tests mirror its feature folders. TEST_SHARDS splits its cases in that many ctest entries, for a module
# whose tests take minutes.
function(dwe_add_module name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "NESTED_TESTS" "LAYER;TEST_SHARDS"
        "SOURCES;DEPS;PUBLIC_LIBS;PRIVATE_LIBS;TEST_LIBS")
    if(NOT arg_TEST_SHARDS)
        set(arg_TEST_SHARDS 1)
    endif()
    _dwe_check_deps(${name} ${arg_LAYER} ${arg_DEPS})
    _dwe_check_libs(${name} ${arg_PUBLIC_LIBS} ${arg_PRIVATE_LIBS} ${arg_TEST_LIBS})
    set_property(GLOBAL PROPERTY DWE_LAYER_${name} ${arg_LAYER})
    _dwe_folder_group(group)
    set_property(GLOBAL PROPERTY DWE_GROUP_${name} ${group})
    # The game modules, for the apps that may use them all (dwe-sim's scenarios).
    if(arg_LAYER STREQUAL "game")
        set_property(GLOBAL APPEND PROPERTY DWE_GAME_MODULES ${name})
    endif()

    add_library(dwe_${name} STATIC ${arg_SOURCES})
    add_library(dwe::${name} ALIAS dwe_${name})
    # A thin archive only names its objects, so a changed source does not rewrite all of them.
    if(CMAKE_AR MATCHES "llvm-ar(-[0-9]+)?$")
        set(CMAKE_CXX_ARCHIVE_CREATE "<CMAKE_AR> qcT <TARGET> <LINK_FLAGS> <OBJECTS>" PARENT_SCOPE)
        set(CMAKE_CXX_ARCHIVE_APPEND "<CMAKE_AR> qT <TARGET> <LINK_FLAGS> <OBJECTS>" PARENT_SCOPE)
    endif()
    if(IS_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include)
        target_include_directories(dwe_${name}
            PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
            PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    else()
        target_include_directories(dwe_${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    endif()
    list(TRANSFORM arg_DEPS PREPEND dwe:: OUTPUT_VARIABLE dep_targets)
    target_link_libraries(dwe_${name} PUBLIC ${dep_targets} ${arg_PUBLIC_LIBS} PRIVATE ${arg_PRIVATE_LIBS})
    dwe_apply_options(dwe_${name})
    dwe_add_to_package(dwe_${name})

    if(arg_NESTED_TESTS)
        file(GLOB_RECURSE test_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
    else()
        file(GLOB test_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
    endif()
    if(BUILD_TESTING AND test_sources)
        add_executable(dwe_${name}_tests ${test_sources})
        target_link_libraries(dwe_${name}_tests PRIVATE dwe::${name} dwe_test_main ${arg_TEST_LIBS})
        target_include_directories(dwe_${name}_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        dwe_apply_options(dwe_${name}_tests)
        dwe_use_utf8(dwe_${name}_tests)
        dwe_add_to_package(dwe_${name}_tests)
        _dwe_add_tests(${name} dwe_${name}_tests ${arg_TEST_SHARDS} ${test_sources})
    endif()
endfunction()

# dwe_add_app_core(<name> LAYER <layer> SOURCES <files...> DEPS <modules...>)
# Declares the static library dwe::<name> with an app's sources, compiled once for the program and its tests: src/ is
# public to both. Only the apps may use it.
function(dwe_add_app_core name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "LAYER" "SOURCES;DEPS")
    _dwe_check_deps(${name} ${arg_LAYER} ${arg_DEPS})
    set_property(GLOBAL PROPERTY DWE_LAYER_${name} ${arg_LAYER})
    _dwe_folder_group(group)
    set_property(GLOBAL PROPERTY DWE_GROUP_${name} ${group})
    add_library(dwe_${name} STATIC ${arg_SOURCES})
    add_library(dwe::${name} ALIAS dwe_${name})
    # A thin archive only names its objects, so a changed source does not rewrite all of them.
    if(CMAKE_AR MATCHES "llvm-ar(-[0-9]+)?$")
        set(CMAKE_CXX_ARCHIVE_CREATE "<CMAKE_AR> qcT <TARGET> <LINK_FLAGS> <OBJECTS>" PARENT_SCOPE)
        set(CMAKE_CXX_ARCHIVE_APPEND "<CMAKE_AR> qT <TARGET> <LINK_FLAGS> <OBJECTS>" PARENT_SCOPE)
    endif()
    target_include_directories(dwe_${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    list(TRANSFORM arg_DEPS PREPEND dwe:: OUTPUT_VARIABLE dep_targets)
    target_link_libraries(dwe_${name} PUBLIC ${dep_targets})
    dwe_apply_options(dwe_${name})
    dwe_add_to_package(dwe_${name})
endfunction()

# dwe_add_app(<name> LAYER <layer> SOURCES <files...> [DEPS <modules...>] [CORE <core>] [OUTPUT_NAME <name>]
#             [ANDROID_ACTIVITY])
# Declares an executable. On Linux libc++ is linked statically so the binary runs on a host without it; on Windows the
# toolchain selects the static CRT. On Android an app has no executable to start: with ANDROID_ACTIVITY it is a shared
# library that the activity of the APK (android/) loads and whose main() it runs, and SDL (static) comes inside it.
# CORE links a library of dwe_add_app_core whole, so the objects that only register themselves are kept.
function(dwe_add_app name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "ANDROID_ACTIVITY" "LAYER;OUTPUT_NAME;CORE" "SOURCES;DEPS")
    _dwe_check_deps(${name} ${arg_LAYER} ${arg_DEPS} ${arg_CORE})
    if(ANDROID AND arg_ANDROID_ACTIVITY)
        add_library(${name} SHARED ${arg_SOURCES})
        # JNI_OnLoad and the Java_org_libsdl_* functions live in an object of the static SDL that nothing in the app
        # names, so the linker would leave it out. main() is what the activity looks up by name.
        target_link_options(${name} PRIVATE -Wl,-u,JNI_OnLoad -Wl,--export-dynamic-symbol=main -Wl,--no-undefined)
    else()
        add_executable(${name} ${arg_SOURCES})
    endif()
    list(TRANSFORM arg_DEPS PREPEND dwe:: OUTPUT_VARIABLE dep_targets)
    target_link_libraries(${name} PRIVATE ${dep_targets})
    if(arg_CORE)
        target_link_libraries(${name} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,dwe::${arg_CORE}>")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(${name} PRIVATE -static-libstdc++)
    endif()
    if(arg_OUTPUT_NAME)
        set_target_properties(${name} PROPERTIES OUTPUT_NAME ${arg_OUTPUT_NAME})
    endif()
    dwe_apply_options(${name})
    dwe_use_utf8(${name})
    dwe_add_to_package(${name})
endfunction()
