dwe_add_module(card_market
    LAYER game
    SOURCES
        src/Album.cpp
        src/Packs.cpp
        src/Rules.cpp
        src/RulesYaml.cpp
    DEPS core assets ruleset)

# The tests read the original rules from the source tree.
if(TARGET dwe_card_market_tests)
    target_compile_definitions(dwe_card_market_tests PRIVATE
        DWE_ORIGINAL_RULES="${PROJECT_SOURCE_DIR}/packages/content/packs/game/rules/original")
endif()
