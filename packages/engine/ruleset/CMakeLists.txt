# The ruleset format: what every game system reads its rules from (apps/docs/architecture/rulesets.md). A service, so the
# game modules can all use it without using each other.
dwe_add_module(ruleset
    LAYER services
    SOURCES
        src/loading/RulesetManifest.cpp
        src/Ruleset.cpp
        src/RulesetStore.cpp
        src/GameCalendar.cpp
        src/GameClock.cpp
        src/RulesetValues.cpp
        src/RulesetSectionFile.cpp
        src/RulesetPatches.cpp
        src/SpeciesExtra.cpp
        src/Specialties.cpp
        src/Traits.cpp
        src/TamerPerks.cpp
        src/SpeciesTablePatches.cpp
        src/AbsentSpecies.cpp
        src/InstalledEdges.cpp
    DEPS core assets species)

# The tests read the game pack and the schemas from the source tree.
if(TARGET dwe_ruleset_tests)
    target_compile_definitions(dwe_ruleset_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
