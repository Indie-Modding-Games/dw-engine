# The game's UI contract (D3): packages/content/packs/ui/contract.yaml and its screen files, turned by
# packages/tooling/codegen/ui_contract.py into the contract's table, the typed CommandId and OptionId and the C data
# (EntryId, dwe_ui_contract.h with its descriptors and hash, the T0 table) with the ids of contract.ids at build time.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(contract_dir ${PROJECT_SOURCE_DIR}/packages/content/packs/ui)
file(GLOB contract_files CONFIGURE_DEPENDS ${contract_dir}/contract/*.yaml)
set(generator_dir ${PROJECT_SOURCE_DIR}/packages/tooling/codegen)
set(generated_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(
    OUTPUT ${generated_dir}/CommandId.hpp ${generated_dir}/OptionId.hpp
        ${generated_dir}/UiContractTable.cpp ${generated_dir}/EntryId.hpp ${generated_dir}/dwe_ui_contract.h
        ${generated_dir}/UiContractDescriptors.cpp ${generated_dir}/dwe_ui_contract_t0.c
    COMMAND Python3::Interpreter -B ${generator_dir}/ui_contract.py cpp
        --contract ${contract_dir}/contract.yaml --out ${generated_dir}
    DEPENDS ${contract_dir}/contract.yaml ${contract_dir}/contract.ids ${contract_files}
        ${generator_dir}/ui_contract.py ${generator_dir}/contract_yaml.py ${generator_dir}/contract_fields.py
        ${generator_dir}/contract_ids.py ${generator_dir}/contract_c.py ${generator_dir}/contract_results.py
        ${PROJECT_SOURCE_DIR}/packages/ui_backend/include/dwe_ui_types.h
    COMMENT "Generating the UI contract from contract.yaml"
    VERBATIM)

dwe_add_module(ui_contract
    LAYER presentation
    SOURCES src/UiContract.cpp ${generated_dir}/UiContractTable.cpp ${generated_dir}/CommandId.hpp
        ${generated_dir}/OptionId.hpp ${generated_dir}/UiContractDescriptors.cpp ${generated_dir}/EntryId.hpp
        ${generated_dir}/dwe_ui_contract.h
    DEPS ui ui_rmlui
    PUBLIC_LIBS dwe::ui_backend_abi)
target_include_directories(dwe_ui_contract PUBLIC ${generated_dir})

# The documents' Lua reads the same commands and options from packs/game/ui/api/commands.lua, which is kept in the sources.
if(BUILD_TESTING AND NOT WIN32)
    add_test(NAME "ui contract: commands.lua is the one contract.yaml generates"
        COMMAND Python3::Interpreter -B ${generator_dir}/ui_contract.py lua --check)
    add_test(NAME "ui contract: the generator reads the contract's YAML and writes C++ and Lua"
        COMMAND Python3::Interpreter -B -m unittest -v test_ui_contract test_contract_data
        WORKING_DIRECTORY ${generator_dir}/tests)
    add_test(NAME "ui contract: contract.ids gives every entry its id"
        COMMAND Python3::Interpreter -B ${generator_dir}/ui_contract.py ids --check)
    add_test(NAME "ui contract: ui_api.d.ts is the one contract.yaml generates"
        COMMAND Python3::Interpreter -B ${generator_dir}/ui_contract.py ts --check)
endif()
# The T0 profile in C99: the packed table of the entries tagged T0 within its budget, and the header as plain C.
if(BUILD_TESTING)
    add_executable(dwe_ui_contract_c99_tests tests/c99/ContractT0Size.c tests/c99/ContractDesktopHeader.c
        ${generated_dir}/dwe_ui_contract_t0.c)
    set_target_properties(dwe_ui_contract_c99_tests PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_include_directories(dwe_ui_contract_c99_tests PRIVATE ${generated_dir})
    target_link_libraries(dwe_ui_contract_c99_tests PRIVATE dwe::ui_backend_abi)
    set_source_files_properties(tests/c99/ContractT0Size.c ${generated_dir}/dwe_ui_contract_t0.c
        PROPERTIES COMPILE_DEFINITIONS DWE_UI_PROFILE_PS1)
    add_dependencies(dwe_ui_contract_c99_tests dwe_ui_contract)
    dwe_add_to_package(dwe_ui_contract_c99_tests)
    add_test(NAME "ui contract: the T0 descriptor table fits its budget" COMMAND dwe_ui_contract_c99_tests)
endif()
if(BUILD_TESTING)
    target_compile_definitions(dwe_ui_contract_tests
        PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
    # The classic UI's scripts use the command constants too.
    target_link_libraries(dwe_ui_contract_tests PRIVATE dwe_test_ui_packs)
    # The same contract round trip on the recording backend and on RmlUi.
    target_link_libraries(dwe_ui_contract_tests PRIVATE dwe::ui_backend)
    # A backend as a shared library in C, and the same built for another contract, that the backend choice opens.
    set(plugin_dir ${CMAKE_CURRENT_BINARY_DIR}/backend_plugins)
    foreach(plugin IN ITEMS backend_plugin other_contract_plugin)
        add_library(dwe_ui_test_${plugin} MODULE tests/plugin/TestBackendPlugin.c)
        target_link_libraries(dwe_ui_test_${plugin} PRIVATE dwe::ui_backend_abi)
        set_target_properties(dwe_ui_test_${plugin} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
            PREFIX "" C_VISIBILITY_PRESET hidden LIBRARY_OUTPUT_DIRECTORY ${plugin_dir})
        target_compile_definitions(dwe_ui_test_${plugin} PRIVATE DWE_UI_BACKEND_BUILD_DLL)
        add_dependencies(dwe_ui_contract_tests dwe_ui_test_${plugin})
    endforeach()
    target_compile_definitions(dwe_ui_test_other_contract_plugin PRIVATE DWE_TEST_PLUGIN_HASH=1u)
    target_compile_definitions(dwe_ui_contract_tests PRIVATE DWE_TEST_BACKEND_PLUGIN_DIR="${plugin_dir}"
        DWE_TEST_BACKEND_PLUGIN="$<TARGET_FILE_NAME:dwe_ui_test_backend_plugin>"
        DWE_TEST_OTHER_CONTRACT_PLUGIN="$<TARGET_FILE_NAME:dwe_ui_test_other_contract_plugin>")
endif()
# A program that opens a backend's library as the game does, with no window, content or test framework, so the same
# check runs on a computer without the sources.
if(BUILD_TESTING)
    add_executable(dwe_ui_plugin_smoke tests/plugin/PluginSmoke.cpp)
    target_link_libraries(dwe_ui_plugin_smoke PRIVATE dwe::ui_contract)
    target_compile_definitions(dwe_ui_plugin_smoke
        PRIVATE DWE_PLUGIN_SMOKE_LIBRARY="$<TARGET_FILE_NAME:dwe_ui_recording_plugin>")
    add_dependencies(dwe_ui_plugin_smoke dwe_ui_recording_plugin)
    dwe_apply_options(dwe_ui_plugin_smoke)
    dwe_add_to_package_tests(dwe_ui_plugin_smoke)
    add_test(NAME "ui contract: the recording backend runs from a shared library"
        COMMAND dwe_ui_plugin_smoke $<TARGET_FILE:dwe_ui_recording_plugin>)
    dwe_label_tests("ui contract: the recording backend runs from a shared library")
endif()
