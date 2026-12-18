# Build speed (apps/docs/getting-started/setup.md#build-speed): precompiled headers (DWE_PCH) and unity builds
# (DWE_UNITY) for every target of dwe_apply_options. They change how often the compiler reads the same headers, never
# what the code does.

# Every target precompiles DwePrecompiled.hpp, the standard headers most sources include. A source that uses only a
# few of them still wins: loading the precompiled header costs far less than parsing one of its headers.
option(DWE_PCH "Precompile the standard library headers in every target" ON)
set(DWE_PCH_HEADER "${CMAKE_CURRENT_LIST_DIR}/DwePrecompiled.hpp")
# The test programs' sources all include doctest, configured by dwe_test_main's definitions, which every test program
# sees. dwe_test_main itself implements doctest (DOCTEST_CONFIG_IMPLEMENT before the include), so it never takes it
# precompiled.
set(DWE_PCH_TEST_HEADERS <doctest/doctest.h>)

# ccache caches a source that loads a precompiled header only when the header has no timestamp and the cache ignores
# its defines and time macros; it never caches clang-cl's /Yu, so a cached clang-cl build parses its headers instead.
if(DWE_PCH AND CMAKE_CXX_COMPILER_LAUNCHER MATCHES "ccache")
    if(MSVC)
        set(DWE_PCH OFF)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        foreach(lang C CXX)
            if(CMAKE_${lang}_COMPILER_LAUNCHER MATCHES "ccache")
                list(GET CMAKE_${lang}_COMPILER_LAUNCHER 0 dwe_ccache)
                set(CMAKE_${lang}_COMPILER_LAUNCHER
                    "${dwe_ccache};sloppiness=pch_defines,time_macros,include_file_mtime,include_file_ctime")
            endif()
        endforeach()
        add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:SHELL:-Xclang -fno-pch-timestamp>")
    endif()
endif()

# A unity build compiles a target's sources in batches, each batch one translation unit, so the headers they share are
# parsed once per batch. It is for clean builds (CI, packages): a change to one source compiles its whole batch, and
# compile_commands.json names the batches instead of the sources, which clang-tidy and clangd need. So it is on by
# default only in package builds; DWE_UNITY=OFF builds every source on its own. Sources of one target share a
# translation unit, so no two of them may define the same name with internal linkage (see the setup guide).
if(DWE_PACKAGE)
    set(dwe_unity_default ON)
else()
    set(dwe_unity_default OFF)
endif()
option(DWE_UNITY "Compile each target's sources in batches (unity build)" ${dwe_unity_default})
set(DWE_UNITY_BATCH_SIZE 16 CACHE STRING "Sources per batch of a unity build (DWE_UNITY); 0 puts a whole target in one")

# Applies DWE_PCH and DWE_UNITY to a target of the project.
function(dwe_apply_build_speed target)
    get_target_property(type ${target} TYPE)
    if(type STREQUAL "INTERFACE_LIBRARY")
        return()
    endif()
    if(DWE_PCH)
        set(headers "${DWE_PCH_HEADER}")
        if(target MATCHES "_tests$")
            list(APPEND headers ${DWE_PCH_TEST_HEADERS})
        endif()
        list(TRANSFORM headers REPLACE "^(.+)$" "$<$<COMPILE_LANGUAGE:CXX>:\\1>")
        target_precompile_headers(${target} PRIVATE ${headers})
        set_property(GLOBAL APPEND PROPERTY DWE_PCH_TARGETS ${target})
    endif()
    if(DWE_UNITY)
        set_target_properties(${target} PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE ${DWE_UNITY_BATCH_SIZE})
    endif()
endfunction()

# dwe_unity_exclude(<reason> <sources...>): compiles the sources on their own in a unity build, for the few that cannot
# share a translation unit; the reason says why.
function(dwe_unity_exclude reason)
    if(NOT reason)
        message(FATAL_ERROR "dwe_unity_exclude: say why the sources cannot share a translation unit")
    endif()
    set_source_files_properties(${ARGN} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
endfunction()

# doctest names each test case after DOCTEST_COUNTER, which is __LINE__ on clang 22 (whose __COUNTER__ warns as a C2y
# extension): two test sources of one batch would then define the same names. A unity build counts with __COUNTER__.
function(dwe_unity_doctest target)
    if(NOT DWE_UNITY)
        return()
    endif()
    target_compile_definitions(${target} PUBLIC DOCTEST_COUNTER=__COUNTER__)
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag(-Wc2y-extensions DWE_HAS_C2Y_EXTENSIONS_WARNING)
    if(DWE_HAS_C2Y_EXTENSIONS_WARNING)
        target_compile_options(${target} PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wno-c2y-extensions>)
    endif()
endfunction()

# A source compiled with options of its own (an optimisation level, say) cannot load its target's precompiled header,
# built with the target's options: it parses its headers itself. Checked once every directory has set its sources'
# properties.
function(_dwe_pch_skip_own_options)
    get_property(targets GLOBAL PROPERTY DWE_PCH_TARGETS)
    foreach(target IN LISTS targets)
        get_target_property(sources ${target} SOURCES)
        get_target_property(folder ${target} SOURCE_DIR)
        foreach(source IN LISTS sources)
            cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY ${folder})
            get_source_file_property(options ${source} DIRECTORY ${folder} COMPILE_OPTIONS)
            get_source_file_property(flags ${source} DIRECTORY ${folder} COMPILE_FLAGS)
            if(options OR flags)
                set_source_files_properties(${source} DIRECTORY ${folder} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
            endif()
        endforeach()
    endforeach()
endfunction()
if(DWE_PCH)
    cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL _dwe_pch_skip_own_options)
endif()
