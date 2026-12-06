find_package(imgui CONFIG REQUIRED)

dwe_add_module(debug
    LAYER services
    SOURCES
        src/assets/AssetIdList.cpp
        src/assets/AssetPreview.cpp
        src/assets/AssetViewer.cpp
        src/assets/MountedAssets.cpp
        src/DebugImGuiVulkan.cpp
        src/DebugUi.cpp
        src/tuning/TuningClockTab.cpp
        src/tuning/TuningDock.cpp
        src/tuning/TuningEditBuffers.cpp
        src/tuning/TuningModel.cpp
        src/tuning/TuningOutcome.cpp
        src/tuning/TuningPanel.cpp
    DEPS core platform rhi input input_gamepad script assets ruleset
    PRIVATE_LIBS imgui::imgui)

# Saving a tuned section writes to a pack on disk, in a temporary folder (packages/testing/support).
if(TARGET dwe_debug_tests)
    target_compile_definitions(dwe_debug_tests PRIVATE DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
