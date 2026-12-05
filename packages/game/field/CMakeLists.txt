dwe_add_module(field
    LAYER game
    SOURCES
        src/FieldRules.cpp
        src/FieldScriptWarps.cpp
        src/map/GuardYaml.cpp
        src/FieldNpcSpawns.cpp
        src/TriggerBands.cpp
        src/FieldGrid.cpp
        src/Field.cpp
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
        src/FieldNpcs.cpp
        src/field_script.cpp
        src/field_edits.cpp
        src/map/CollisionFixes.cpp
        src/FieldExtraToilets.cpp
        src/map_objects.cpp
        src/FieldItems.cpp
        src/field_partner_call.cpp
        src/field_positions.cpp
        src/PlayerTrail.cpp
        src/PartnerFollow.cpp
        src/WhiteFade.cpp
        src/BossArrival.cpp
    DEPS core assets scene
    TEST_LIBS dwe::ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_field_tests)
    target_compile_definitions(dwe_field_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
