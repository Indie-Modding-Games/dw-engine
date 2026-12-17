#pragma once

#include <CoreYaml.hpp>
#include <WeatherBites.hpp>
#include <WeatherClimate.hpp>
#include <WeatherExposure.hpp>
#include <WeatherHarvest.hpp>
#include <WeatherMood.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

// The readers the weather_effects section's blocks share (WeatherEffects.cpp and the block files).
namespace dwe::game::weather {

inline constexpr std::string_view EveryMinutesKey = "every_minutes";
inline constexpr std::string_view SpeciesKey = "species";
// The bounds of a bite or harvest percent change.
inline constexpr std::int32_t LowestPercent = -100;
inline constexpr std::int32_t HighestPercent = 200;

// A weather by its exact name (no aliases), or a failure on `node`.
std::optional<WeatherKind> effectKindNamed(assets::YamlReader& reader, const core::YamlNode& node,
                                           std::string_view name);

WeatherMoodRules readWeatherMood(assets::YamlReader& reader, const core::YamlNode& node);
WeatherExposureRules readWeatherExposure(assets::YamlReader& reader, const core::YamlNode& node);
WeatherBiteRules readWeatherBites(assets::YamlReader& reader, const core::YamlNode& node);
WeatherHarvestRules readWeatherHarvest(assets::YamlReader& reader, const core::YamlNode& node);

} // namespace dwe::game::weather
