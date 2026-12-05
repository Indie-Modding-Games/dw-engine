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
        src/MapView.cpp
        src/map/MapBackgroundDrawer.cpp
        src/map/MapBillboardQuads.cpp
        src/map/MapContent.cpp
        src/map/MapGroundDrawer.cpp
        src/map/MapHdDrawer.cpp
        src/map/MapHdPass.cpp
        src/map/MapHdTarget.cpp
        src/map/MapHdUpscale.cpp
        src/map/MapLayerDrawer.cpp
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
    shaders/scene_grade.slang)
