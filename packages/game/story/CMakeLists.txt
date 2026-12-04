dwe_add_module(story
    LAYER game
    SOURCES
        src/StoryState.cpp
        src/StoryStateYaml.cpp
        src/StoryOrders.cpp
        src/orders_npc.cpp
        src/StoryRunner.cpp
        src/StoryDialogue.cpp
        src/ScriptMotion.cpp
        src/StoryRoutines.cpp
        src/StoryBattle.cpp
        src/ScreenHistory.cpp
        src/PartnerRoutines.cpp
        src/StoryNewDay.cpp
        src/StoryProsperity.cpp
        src/StoryMedals.cpp
        src/StoryNames.cpp
    DEPS core assets)

# The tests read the game pack from the source tree.
if(TARGET dwe_story_tests)
    target_compile_definitions(dwe_story_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
