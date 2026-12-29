find_package(SDL3 CONFIG REQUIRED)
# SDL3's package marks its headers as not being system headers, so their warnings would fail the build where they
# are hit, as in its MSVC code paths. They are a dependency like any other.
set_property(TARGET SDL3::Headers PROPERTY SYSTEM 1)

dwe_add_module(platform
    LAYER base
    SOURCES
        src/executable.cpp
        src/PlatformFileCopy.cpp
        src/PlatformLocale.cpp
        src/PlatformMemory.cpp
        src/BackgroundWatch.cpp
        src/Platform.cpp
        src/PlatformCursor.cpp
        src/process/argument_pointers.cpp
        src/process/child_process.cpp
        src/process/process_backend.cpp
        src/utf8_path.cpp
        src/PlatformWindow.cpp
    DEPS core
    PUBLIC_LIBS SDL3::SDL3)

if(WIN32)
    dwe_unity_exclude("windows.h macros must not reach the sources after it" src/PlatformMemory.cpp)
endif()

# SDL has no process support on Android, so programs are started there with posix_spawn.
if(ANDROID)
    target_sources(dwe_platform PRIVATE
        src/android/android_paths.cpp
        src/process/posix/file_descriptor.cpp
        src/process/posix/process_posix.cpp
        src/process/posix/spawn_actions.cpp)
else()
    target_sources(dwe_platform PRIVATE
        src/desktop/desktop_paths.cpp
        src/process/process_sdl.cpp)
endif()

if(BUILD_TESTING)
    # A program for the process tests to run: it writes its arguments and ends with the code it is given.
    add_executable(dwe_process_probe tests/probe/process_probe.cpp)
    dwe_apply_options(dwe_process_probe)
    dwe_use_utf8(dwe_process_probe)
    add_dependencies(dwe_platform_tests dwe_process_probe)
    target_compile_definitions(dwe_platform_tests PRIVATE DWE_PROCESS_PROBE="$<TARGET_FILE:dwe_process_probe>")
    if(WIN32)
        dwe_unity_exclude("windows.h macros must not reach the sources after it" tests/code_page_tests.cpp)
    endif()
endif()
