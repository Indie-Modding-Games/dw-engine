# The C ABI between the host and a UI backend (apps/docs/architecture/modules.md#the-c-header): dwe_ui_backend.h and
# the contract types it shares with the generated dwe_ui_contract.h, plain C99 headers any module may include, a C++
# wrapper over them and a recording backend that stores settings, queues commands and replays scenarios.
add_library(dwe_ui_backend_abi INTERFACE)
add_library(dwe::ui_backend_abi ALIAS dwe_ui_backend_abi)
target_include_directories(dwe_ui_backend_abi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

dwe_add_module(ui_backend
    LAYER services
    SOURCES src/RecordingBackend.cpp src/Scenario.cpp
    PUBLIC_LIBS dwe::ui_backend_abi)

# The header as plain C99 on the desktop and T0 profiles; compiling it is the check.
if(BUILD_TESTING)
    add_executable(dwe_ui_backend_c99_tests tests/c99/BackendHeader.c tests/c99/BackendHeaderT0.c
        tests/c99/BackendMain.c)
    set_target_properties(dwe_ui_backend_c99_tests PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_link_libraries(dwe_ui_backend_c99_tests PRIVATE dwe::ui_backend_abi)
    set_source_files_properties(tests/c99/BackendHeaderT0.c PROPERTIES COMPILE_DEFINITIONS DWE_UI_PROFILE_PS1)
    dwe_add_to_package(dwe_ui_backend_c99_tests)
    add_test(NAME "ui backend: dwe_ui_backend.h compiles as C99 on the desktop and T0 profiles"
        COMMAND dwe_ui_backend_c99_tests)
endif()
# The recording backend as the library a UI pack can name (dwe_ui_plugin_smoke opens it).
if(BUILD_TESTING)
    add_library(dwe_ui_recording_plugin MODULE tests/plugin/RecordingPlugin.cpp)
    target_link_libraries(dwe_ui_recording_plugin PRIVATE dwe::ui_backend)
    target_compile_definitions(dwe_ui_recording_plugin PRIVATE DWE_UI_BACKEND_BUILD_DLL)
    set_target_properties(dwe_ui_recording_plugin PROPERTIES PREFIX "" OUTPUT_NAME recording_backend
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/plugin)
    dwe_apply_options(dwe_ui_recording_plugin)
    dwe_add_to_package_tests(dwe_ui_recording_plugin)
endif()
