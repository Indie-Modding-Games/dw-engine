# Build speed (apps/docs/getting-started/setup.md#build-speed): precompiled headers (DWE_PCH) for every target of
# dwe_apply_options. They change how often the compiler reads the same headers, never what the code does.

# Every target precompiles DwePrecompiled.hpp, the standard headers most sources include. A source that uses only a
# few of them still wins: loading the precompiled header costs far less than parsing one of its headers.
option(DWE_PCH "Precompile the standard library headers in every target" ON)
set(DWE_PCH_HEADER "${CMAKE_CURRENT_LIST_DIR}/DwePrecompiled.hpp")
# The test programs' sources all include doctest, configured by dwe_test_main's definitions, which every test program
# sees. dwe_test_main itself implements doctest (DOCTEST_CONFIG_IMPLEMENT before the include), so it never takes it
# precompiled.
set(DWE_PCH_TEST_HEADERS <doctest/doctest.h>)

# Applies DWE_PCH to a target of the project.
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
