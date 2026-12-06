dwe_add_module(field
    LAYER game
    SOURCES
        src/FieldRules.cpp
        src/FieldScriptWarps.cpp
        src/map/GuardYaml.cpp
        src/map/ScriptSourceYaml.cpp
        src/FieldNpcSpawns.cpp
        src/TriggerBands.cpp
        src/FieldGrid.cpp
        src/Field.cpp
        src/map/MapEntry.cpp
        src/motion/GroundMath.cpp
        src/motion/PartnerClips.cpp
        src/motion/ActorSpacing.cpp
        src/motion/Bodies.cpp
        src/motion/CareWalks.cpp
        src/motion/CharacterState.cpp
        src/motion/FieldCharacters.cpp
        src/motion/FieldPartner.cpp
        src/motion/FieldTiming.cpp
        src/motion/GuestMotion.cpp
        src/motion/GuestPlayers.cpp
        src/motion/HostPlayer.cpp
        src/motion/MoveTarget.cpp
        src/motion/OverlapWatch.cpp
        src/motion/PartnerPlacement.cpp
        src/motion/PlayerWalk.cpp
        src/stage/FieldHolds.cpp
        src/tick/FieldTick.cpp
        src/triggers/ExitGate.cpp
        src/triggers/FieldTriggers.cpp
        src/triggers/FreeExploration.cpp
        src/triggers/ScriptWarpRouter.cpp
        src/triggers/TalkReach.cpp
        src/FieldNpcs.cpp
        src/npcs/NpcAbsences.cpp
        src/npcs/NpcGeometry.cpp
        src/npcs/NpcMirrors.cpp
        src/npcs/NpcPath.cpp
        src/npcs/NpcRoster.cpp
        src/npcs/NpcScripts.cpp
        src/npcs/NpcTalk.cpp
        src/npcs/NpcTracking.cpp
        src/npcs/NpcWalk.cpp
        src/terrain/ExtraToiletPlaces.cpp
        src/terrain/FieldTerrain.cpp
        src/stage/StageCamera.cpp
        src/map/CollisionFixes.cpp
        src/FieldExtraToilets.cpp
        src/stage/MapObjects.cpp
        src/stage/ScriptActors.cpp
        src/transition/FadeIn.cpp
        src/transition/FadeOut.cpp
        src/transition/MapTransition.cpp
        src/FieldItems.cpp
        src/items/FieldChests.cpp
        src/items/GroundItems.cpp
        src/PlayerTrail.cpp
        src/PartnerFollow.cpp
        src/partner/PartnerBody.cpp
        src/partner/PartnerGait.cpp
        src/partner/PartnerSteps.cpp
        src/partner/PartnerTrail.cpp
        src/WhiteFade.cpp
        src/BossArrival.cpp
        src/boss/BossArrivalEffects.cpp
    DEPS core assets scene
    TEST_LIBS dwe::ruleset)

# The tests read the game pack from the source tree.
if(TARGET dwe_field_tests)
    target_compile_definitions(dwe_field_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
