dwe_add_module(fishing
    LAYER game
    SOURCES
        src/FishingRules.cpp
        src/Fishing.cpp
        src/steps/BobberMotion.cpp
        src/steps/FishingCamera.cpp
        src/steps/FishingFrame.cpp
        src/steps/FishPopulation.cpp
        src/steps/HookedFishFight.cpp
        src/steps/RodCasting.cpp
        src/steps/RodMachine.cpp
        src/steps/RodReeling.cpp
        src/FishingView.cpp
        src/FishingEffects.cpp
        src/FishingLook.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_fishing_tests)
    target_compile_definitions(dwe_fishing_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
