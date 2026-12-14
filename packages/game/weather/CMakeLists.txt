dwe_add_module(weather
    LAYER game
    SOURCES
        src/WeatherClimate.cpp
        src/ClimateRulesYaml.cpp
        src/WeatherLook.cpp
        src/WeatherEffects.cpp
        src/WeatherSpawns.cpp
        src/WeatherBites.cpp
        src/WeatherHarvest.cpp
        src/WeatherExposure.cpp
        src/WeatherMood.cpp
        src/WeatherShelters.cpp
        src/WeatherKinds.cpp
    DEPS core assets ruleset)

# The tests read the game pack and its schemas from the source tree.
if(TARGET dwe_weather_tests)
    target_compile_definitions(dwe_weather_tests PRIVATE
        DWE_GAME_PACK="${PROJECT_SOURCE_DIR}/packages/content/packs/game"
        DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
