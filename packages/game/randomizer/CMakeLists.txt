dwe_add_module(randomizer
    LAYER game
    SOURCES
        src/RunSettings.cpp
        src/Randomizer.cpp
        src/rules.cpp
        src/RandomizerMapEnemies.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_randomizer_tests)
    target_compile_definitions(dwe_randomizer_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
