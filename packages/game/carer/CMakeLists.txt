dwe_add_module(carer
    LAYER game
    SOURCES
        src/rules.cpp
        src/Carer.cpp
        src/CarerBins.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_carer_tests)
    target_compile_definitions(dwe_carer_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
