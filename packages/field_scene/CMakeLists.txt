find_package(lodepng CONFIG REQUIRED)

# The field's drawn scene (FieldFeature, FieldScene and its parts) and the drawing value types the game's other
# scenes share with it (ScenePrims, FighterFigure, EvolutionEffects, GraphicsOptions...). It fills the ports of
# packages/features/field and draws through render and rhi, so it sits in the apps layer, under apps/game.
dwe_add_module(field_scene
    LAYER apps
    SOURCES
        src/BattleClips.cpp
        src/ChibiStyle.cpp
        src/EvolutionEffects.cpp
        src/EvolutionPrims.cpp
        src/FieldEffects.cpp
        src/FieldEffectsDraw.cpp
        src/FieldFeature.cpp
        src/FieldFighters.cpp
        src/FieldParts.cpp
        src/GraphicsOptions.cpp
        src/MapChangeView.cpp
        src/MouseSteering.cpp
        src/PartnerClipFallbacks.cpp
        src/PlaceCommand.cpp
        src/ScenePrims.cpp
        src/SpeciesBox.cpp
        src/SpriteCharacters.cpp
        src/WeatherParticles.cpp
        src/actors/ActorAnimation.cpp
        src/actors/ActorFlames.cpp
        src/actors/ActorPoses.cpp
        src/actors/ClipFade.cpp
        src/actors/ClipSounds.cpp
        src/actors/FieldActors.cpp
        src/actors/FieldCast.cpp
        src/actors/FlameTexture.cpp
        src/actors/MapNpcActors.cpp
        src/actors/PartnerFollowLook.cpp
        src/actors/PartnerSceneClip.cpp
        src/actors/PlayerSceneClip.cpp
        src/actors/SmoothClips.cpp
        src/actors/SpeciesModels.cpp
        src/actors/TamerLooks.cpp
        src/actors/SpriteStandIns.cpp
        src/battle/BattleGlide.cpp
        src/battle/BattleSpace.cpp
        src/battle/BattleVisualModels.cpp
        src/battle/BattleVisualPrims.cpp
        src/battle/BattleVisuals.cpp
        src/battle/EffectModels.cpp
        src/battle/EffectPrims.cpp
        src/battle/EffectSheets.cpp
        src/battle/FieldBattle.cpp
        src/battle/FieldTechniques.cpp
        src/battle/FighterViews.cpp
        src/battle/StageFighters.cpp
        src/battle/StatusBillboards.cpp
        src/battle/StatusModels.cpp
        src/battle/TechniqueEffects.cpp
        src/camera/FieldCamera.cpp
        src/camera/FieldView.cpp
        src/coop/CoopBodies.cpp
        src/coop/CoopViews.cpp
        src/coop/FieldCoop.cpp
        src/effects/FieldFx.cpp
        src/effects/FieldOverlays.cpp
        src/effects/PartnerBody.cpp
        src/effects/SceneImages.cpp
        src/light/CharacterShadows.cpp
        src/light/FieldGraphics.cpp
        src/light/FieldLook.cpp
        src/light/GroundTint.cpp
        src/light/TimeOfDayLight.cpp
        src/map/FieldMaps.cpp
        src/map/FieldProps.cpp
        src/map/FieldRules.cpp
        src/map/FieldSigns.cpp
        src/map/MapEntry.cpp
        src/map/MapObjectModels.cpp
        src/map/MapPreviewer.cpp
        src/map/MapReadAhead.cpp
        src/map/PropCrown.cpp
        src/map/PropModels.cpp
        src/map/ToiletBooths.cpp
        src/scene/FieldAdapters.cpp
        src/scene/FieldDrawers.cpp
        src/scene/FieldQueriesView.cpp
        src/scene/FieldScene.cpp
        src/scene/FieldSceneUpdate.cpp
        src/scene/TextureImages.cpp
        src/sprites/ItemSprites.cpp
        src/sprites/StoryOverlay.cpp
        src/weather/CustomWeather.cpp
        src/weather/FieldMist.cpp
        src/weather/FieldMistLayer.cpp
        src/weather/MistCover.cpp
        src/weather/FieldSeasons.cpp
        src/weather/FieldWeather.cpp
        src/weather/SoftMist.cpp
        src/weather/FogDepth.cpp
        src/weather/WeatherDrawer.cpp
        src/weather/WeatherDrift.cpp
        src/weather/WeatherGround.cpp
        src/weather/WeatherLight.cpp
        src/weather/WeatherNoise.cpp
        src/weather/WeatherShelter.cpp
    DEPS core platform rhi render animation assets species localization scene signs ui ruleset ui_contract field partner
         polish battle weather story session screens field_feature
    TEST_LIBS lodepng
    NESTED_TESTS)

dwe_add_shaders(dwe_field_scene FILES shaders/scene_prims.slang shaders/weather.slang)

if(TARGET dwe_field_scene_tests)
    target_compile_definitions(dwe_field_scene_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
    # The systems' made-up tables and test models, as "packages/<...>/tests/<fixture>.hpp".
    target_include_directories(dwe_field_scene_tests PRIVATE "${PROJECT_SOURCE_DIR}")
    # The check of a document against its schema (schema_check.hpp).
    target_include_directories(dwe_field_scene_tests PRIVATE "${DWE_EXTRACTOR_DIR}/formats/tests")
endif()
