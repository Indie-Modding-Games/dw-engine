# The game's UI contract (D3): packages/content/packs/ui/contract.yaml and its screen files, turned by
# packages/tooling/codegen/ui_contract.py into the contract's table and the typed CommandId and OptionId at
# build time.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(contract_dir ${PROJECT_SOURCE_DIR}/packages/content/packs/ui)
file(GLOB contract_files CONFIGURE_DEPENDS ${contract_dir}/contract/*.yaml)
set(generator_dir ${PROJECT_SOURCE_DIR}/packages/tooling/codegen)
set(generated_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(
    OUTPUT ${generated_dir}/CommandId.hpp ${generated_dir}/OptionId.hpp
        ${generated_dir}/UiContractTable.cpp
    COMMAND Python3::Interpreter -B ${generator_dir}/ui_contract.py cpp
        --contract ${contract_dir}/contract.yaml --out ${generated_dir}
    DEPENDS ${contract_dir}/contract.yaml ${contract_files} ${generator_dir}/ui_contract.py
        ${generator_dir}/contract_yaml.py
    COMMENT "Generating the UI contract from contract.yaml"
    VERBATIM)

dwe_add_module(ui_contract
    LAYER presentation
    SOURCES src/UiContract.cpp ${generated_dir}/UiContractTable.cpp ${generated_dir}/CommandId.hpp
        ${generated_dir}/OptionId.hpp
    DEPS ui)
target_include_directories(dwe_ui_contract PUBLIC ${generated_dir})

# The documents' Lua reads the same commands and options from packs/game/ui/api/commands.lua, which is kept in the sources.
if(BUILD_TESTING AND NOT WIN32)
    add_test(NAME "ui contract: commands.lua is the one contract.yaml generates"
        COMMAND Python3::Interpreter -B ${generator_dir}/ui_contract.py lua --check)
    add_test(NAME "ui contract: the generator reads the contract's YAML and writes C++ and Lua"
        COMMAND Python3::Interpreter -B -m unittest -v test_ui_contract
        WORKING_DIRECTORY ${generator_dir}/tests)
endif()
if(BUILD_TESTING)
    target_compile_definitions(dwe_ui_contract_tests
        PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
