dwe_add_module(curling
    LAYER game
    SOURCES
        src/AimLine.cpp
        src/Match.cpp
        src/PromptBox.cpp
        src/ScoreTally.cpp
        src/rules.cpp
        src/flow/IntroPhases.cpp
        src/flow/MatchFlow.cpp
        src/flow/ThrowPhases.cpp
        src/flow/TurnEndPhases.cpp
        src/opponent/OpponentShot.cpp
        src/rink/Rink.cpp
        src/rink/RinkPhysics.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_curling_tests)
    target_compile_definitions(dwe_curling_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
