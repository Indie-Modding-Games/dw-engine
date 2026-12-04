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
        src/MapCamera.cpp
        src/RenderMapLayers.cpp
        src/RenderMapScene.cpp
        src/MapCutouts.cpp
        src/RenderSceneryUpscale.cpp
        src/UpscaleCache.cpp
        src/TextureUpscaleJob.cpp
        src/MapRenderer.cpp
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
