dwe_add_module(save
    LAYER game
    SOURCES
        src/SaveMigration.cpp
        src/SaveFile.cpp
        src/SaveSections.cpp
        src/SaveStorage.cpp
        src/SaveSettings.cpp
        src/SaveAutosave.cpp
        src/SaveTextKeys.cpp
        src/SaveSlots.cpp
        src/SaveRecovery.cpp
    DEPS core assets ruleset)

# The tests read the game pack and the fixtures from the source tree.
if(TARGET dwe_save_tests)
    target_compile_definitions(dwe_save_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SAVE_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
endif()
