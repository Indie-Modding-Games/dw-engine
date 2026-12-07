dwe_add_module(partner
    LAYER game
    SOURCES
        src/section_reading.cpp
        src/CareRules.cpp
        src/care/SleepRulesYaml.cpp
        src/care/ToiletRulesYaml.cpp
        src/LifeRules.cpp
        src/TrainingRules.cpp
        src/PartnerStrategies.cpp
        src/PartnerRules.cpp
        src/PartnerAreaResponse.cpp
        src/PartnerSpecies.cpp
        src/Partner.cpp
        src/PartnerCore.cpp
        src/PartnerSchedule.cpp
        src/PartnerDays.cpp
        src/PartnerMood.cpp
        src/PartnerHealth.cpp
        src/PartnerRest.cpp
        src/PartnerHunger.cpp
        src/PartnerToilet.cpp
        src/PartnerActivities.cpp
        src/PartnerGrowth.cpp
        src/PartnerLineage.cpp
        src/PoopPiles.cpp
        src/NeedDeadlines.cpp
        src/NeedGauges.cpp
        src/FieldAnimation.cpp
        src/PartnerStateYaml.cpp
        src/PartnerStateYamlWriter.cpp
    DEPS core assets ruleset species)

# The tests read the game pack and its schemas from the source tree.
if(TARGET dwe_partner_tests)
    target_link_libraries(dwe_partner_tests PRIVATE dwe_test_packs)
    target_compile_definitions(dwe_partner_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
