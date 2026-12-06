dwe_add_module(story
    LAYER game
    SOURCES
        src/StoryState.cpp
        src/StoryStateYaml.cpp
        src/StoryOrders.cpp
        src/orders/StoryVariables.cpp
        src/orders_npc.cpp
        src/StoryRunner.cpp
        src/runner/FlowVariables.cpp
        src/runner/MapScript.cpp
        src/runner/PlayerHold.cpp
        src/runner/ScriptAudience.cpp
        src/runner/ScriptContinuations.cpp
        src/runner/ScriptFlow.cpp
        src/runner/SectionFlow.cpp
        src/runner/SectionStack.cpp
        src/runner/SectionWait.cpp
        src/StoryDialogue.cpp
        src/dialogue/DialogueOrders.cpp
        src/dialogue/DialogueOutput.cpp
        src/dialogue/DialogueTicks.cpp
        src/dialogue/DialogueView.cpp
        src/ScriptMotion.cpp
        src/motion/MotionSlots.cpp
        src/motion/MotionWaits.cpp
        src/motion/MoveTicker.cpp
        src/motion/PoseOrders.cpp
        src/motion/SceneOrders.cpp
        src/motion/SlideOrders.cpp
        src/motion/WalkOrders.cpp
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
