dwe_add_module(inventory
    LAYER game
    TEST_SHARDS 2
    SOURCES
        src/FairTrades.cpp
        src/InventoryRules.cpp
        src/InventoryStacking.cpp
        src/Inventory.cpp
        src/InventoryBagMenu.cpp
        src/InventoryDefeatLoss.cpp
        src/InventoryTrade.cpp
        src/ItemEffects.cpp
        src/InventoryUse.cpp
        src/InventoryShop.cpp
        src/InventoryYaml.cpp
        src/InventoryCards.cpp
        src/InventoryCardShop.cpp
        src/InventoryMeritShop.cpp
        src/InventoryTools.cpp
    DEPS core assets ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_inventory_tests)
    target_link_libraries(dwe_inventory_tests PRIVATE dwe_test_packs)
    target_compile_definitions(dwe_inventory_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
