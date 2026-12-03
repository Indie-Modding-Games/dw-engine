dwe_add_module(inventory
    LAYER game
    SOURCES
        src/rules.cpp
        src/stacking.cpp
        src/inventory.cpp
        src/item_effects.cpp
        src/use.cpp
        src/shop.cpp
        src/inventory_yaml.cpp
        src/cards.cpp
        src/card_shop.cpp
        src/merit_shop.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_inventory_tests)
    target_link_libraries(dwe_inventory_tests PRIVATE dwe_test_packs)
    target_compile_definitions(dwe_inventory_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
