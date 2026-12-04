dwe_add_module(field
    LAYER game
    SOURCES
        src/rules.cpp
        src/script_warps.cpp
        src/npc_spawns.cpp
        src/trigger_bands.cpp
        src/grid.cpp
        src/field.cpp
        src/map/MapEntry.cpp
        src/map/ScriptWarps.cpp
        src/motion/GroundMath.cpp
        src/motion/OtherPlayerMotion.cpp
        src/motion/OtherPlayers.cpp
        src/motion/PartnerCare.cpp
        src/motion/PartnerClips.cpp
        src/motion/PartnerMotion.cpp
        src/motion/PlayerMotion.cpp
        src/triggers/Triggers.cpp
        src/npcs.cpp
        src/field_script.cpp
        src/field_edits.cpp
        src/map/CollisionFixes.cpp
        src/extra_toilets.cpp
        src/map_objects.cpp
        src/field_items.cpp
        src/field_partner_call.cpp
        src/field_positions.cpp
        src/player_trail.cpp
        src/partner_follow.cpp
        src/white_fade.cpp
        src/boss_arrival.cpp
    DEPS core assets scene
    TEST_LIBS dwe::ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_field_tests)
    target_compile_definitions(dwe_field_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
