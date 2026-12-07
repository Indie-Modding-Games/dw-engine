dwe_add_module(evolution
    LAYER game
    SOURCES
        src/EvolutionRules.cpp
        src/rules/EvolutionSceneYaml.cpp
        src/EvolutionTables.cpp
        src/EvolutionSpecies.cpp
        src/EvolutionRoutes.cpp
        src/EvolutionReferences.cpp
        src/EvolutionExtra.cpp
        src/EvolutionMega.cpp
        src/tables/TableResolver.cpp
        src/EvolutionStrategies.cpp
        src/EvolutionState.cpp
        src/evolution_effects.cpp
        src/Evolution.cpp
        src/rules/RuleIdChecks.cpp
        src/rules/SpecialTargets.cpp
        src/EvolutionSimulation.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_evolution_tests)
    target_compile_definitions(dwe_evolution_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
