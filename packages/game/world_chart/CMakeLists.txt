dwe_add_module(world_chart
    LAYER game
    SOURCES
        src/WorldChart.cpp
        src/WorldChartBrowser.cpp
        src/WorldChartCamera.cpp
        src/WorldChartFile.cpp
        src/WorldChartFill.cpp
        src/WorldChartFilters.cpp
        src/WorldChartFog.cpp
        src/WorldChartLabels.cpp
        src/WorldChartLayers.cpp
        src/WorldChartPlan.cpp
        src/WorldChartPoints.cpp
        src/WorldChartRoads.cpp
        src/WorldChartSearch.cpp
        src/WorldChartTiles.cpp
        src/WorldChartView.cpp
        src/labels/LabelGround.cpp
    DEPS core assets)

if(BUILD_TESTING)
    target_compile_definitions(dwe_world_chart_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
