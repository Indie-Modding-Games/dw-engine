# Only for the link order of tests/link_test.cpp.
find_package(vk-bootstrap CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)

dwe_add_module(render
    LAYER systems
    SOURCES
        src/RenderCamera.cpp
        src/ModelRenderer.cpp
        src/QuadBatch.cpp
        src/ScreenFade.cpp
        src/Renderer.cpp
        src/SceneTextures.cpp
        src/renderer/FrameRecorder.cpp
        src/renderer/FrameTargets.cpp
        src/renderer/MultisampledImages.cpp
        src/renderer/StretchPass.cpp
        src/renderer/TextureStore.cpp
        src/renderer/TextureUploads.cpp
        src/MapCamera.cpp
        src/MapViewpoint.cpp
        src/MapLayerInstances.cpp
        src/MapLayerPart.cpp
        src/RenderMapLayers.cpp
        src/RenderMapScene.cpp
        src/MapCutouts.cpp
        src/RenderSceneryUpscale.cpp
        src/upscale/UpscaleDoubling.cpp
        src/upscale/UpscaleFilters.cpp
        src/upscale/UpscaleWork.cpp
        src/UpscaleCache.cpp
        src/TextureUpscaleJob.cpp
        src/MapRenderer.cpp
        src/MapBillboards.cpp
        src/MapColors.cpp
        src/MapHdScenery.cpp
        src/MapPaletteFade.cpp
        src/MapDayLight.cpp
        src/MapGroundLight.cpp
        src/MapView.cpp
        src/WaveArrivals.cpp
        src/map/MapBackgroundDrawer.cpp
        src/map/MapBillboardQuads.cpp
        src/map/MapContent.cpp
        src/map/MapGroundDrawer.cpp
        src/map/MapHdDrawer.cpp
        src/map/MapHdPass.cpp
        src/map/MapHdTarget.cpp
        src/map/MapHdUpscale.cpp
        src/map/MapLayerDrawer.cpp
        src/map/MapSmallPicture.cpp
        src/map/MapLayeredCover.cpp
        src/map/LayeredBox.cpp
        src/map/MapLayeredFalls.cpp
        src/map/MapLayeredCurrent.cpp
        src/map/MapLayeredFlows.cpp
        src/map/MapLayeredLight.cpp
        src/map/CloudShadows.cpp
        src/map/MapHaze.cpp
        src/map/LampMoments.cpp
        src/map/LightPictures.cpp
        src/map/MapLayeredMotion.cpp
        src/map/MapLayeredPicture.cpp
        src/map/MapLayeredPieces.cpp
        src/map/MapLayeredPipelines.cpp
        src/map/MapLayeredPlanes.cpp
        src/map/MapLayeredPoints.cpp
        src/map/PieceCover.cpp
        src/map/PieceOpenings.cpp
        src/map/InsectPath.cpp
        src/map/InsectWander.cpp
        src/map/MapLayeredGrit.cpp
        src/map/MapLayeredInsects.cpp
        src/map/MapLayeredJets.cpp
        src/map/MapLayeredQuads.cpp
        src/map/MapLayeredScene.cpp
        src/MapLayeredTextures.cpp
        src/map/MapLayeredWater.cpp
        src/MapWaterShore.cpp
        src/map/WaterEye.cpp
        src/map/WaterNoise.cpp
        src/map/WaterWaves.cpp
        src/map/MapFacings.cpp
        src/map/MapPieceState.cpp
        src/map/MapPipelines.cpp
        src/map/MapQuads.cpp
        src/map/MapResolvedColors.cpp
        src/map/MapTexels.cpp
        src/map/MapUpscaledTextures.cpp
        src/map/MapUpscaler.cpp
        src/model/ModelDrawers.cpp
        src/model/ModelFrame.cpp
        src/model/ModelGpu.cpp
        src/model/ModelPipelines.cpp
        src/model/ModelTextures.cpp
        src/RenderSceneLight.cpp
        src/SceneGrade.cpp
        src/RenderGroundShadows.cpp
        src/RenderFrameCompare.cpp
    DEPS core rhi assets
    PRIVATE_LIBS zstd::libzstd
    # tests/link_test.cpp: vk-bootstrap is loaded before assets, the link order that once made AddressSanitizer report
    # false container overflows.
    TEST_LIBS dwe::rhi vk-bootstrap::vk-bootstrap dwe::assets)

dwe_add_shaders(dwe_render FILES shaders/quad.slang shaders/map.slang shaders/skinned_model.slang
    shaders/scene_grade.slang shaders/map_layers.slang shaders/map_cover.slang shaders/map_water.slang
    shaders/map_flow.slang shaders/map_fall.slang shaders/map_current.slang)
