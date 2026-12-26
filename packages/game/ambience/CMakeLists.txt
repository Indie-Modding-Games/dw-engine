dwe_add_module(ambience
    LAYER game
    SOURCES
        src/MapAmbience.cpp
        src/AmbienceSpace.cpp
        src/BedMix.cpp
        src/SourceMix.cpp
        src/AnimalCalls.cpp
        src/ShoreWaves.cpp
        src/AmbienceDirector.cpp
    DEPS core assets)

# The tests read the game pack and its schemas from the source tree.
if(TARGET dwe_ambience_tests)
    target_compile_definitions(dwe_ambience_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
