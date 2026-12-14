#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>
#include <WeatherBites.hpp>
#include <WeatherClimate.hpp>
#include <WeatherExposure.hpp>
#include <WeatherHarvest.hpp>
#include <WeatherMood.hpp>
#include <WeatherSpawns.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What the weather changes in play (an engine improvement, the weather_effects option, on by
// default): a ruleset's weather_effects section (apps/docs/modules/game/weather.md, «Weather
// effects»). Off, or without the section, the weather is only a look, as before.
namespace dwe::game::weather {

inline constexpr std::string_view WeatherEffectsSection = "weather_effects";

// The base specialties by name, in the battle's order (BattleMove::special 0 to 6); a ruleset's
// added specialties follow by their ids.
inline constexpr std::array<std::string_view, 7> BaseSpecialtyNames{
    "fire", "battle", "air", "earth", "ice", "mech", "filth"};

// A change in percent to the damage of one specialty's techniques.
struct SpecialtyChange {
  std::string specialty;
  std::int32_t percent = 0;

  friend bool operator==(const SpecialtyChange&, const SpecialtyChange&) = default;
};

// The changes one weather brings to field battles, both sides alike.
struct BattleWeatherRow {
  WeatherKind kind = WeatherKind::None;
  std::vector<SpecialtyChange> changes;
};

struct WeatherEffectRules {
  std::vector<BattleWeatherRow> battle;
  std::vector<SpawnWeatherRow> spawns;
  WeatherMoodRules mood;
  WeatherExposureRules exposure;
  WeatherBiteRules fishing;
  WeatherHarvestRules harvest;

  [[nodiscard]] const BattleWeatherRow* battleRow(WeatherKind kind) const;
  [[nodiscard]] const SpawnWeatherRow* spawnRow(WeatherKind kind) const;
};

core::Result<WeatherEffectRules> readWeatherEffectRules(const ruleset::Section& section);
// The ruleset's section, or no effect when it has none.
core::Result<WeatherEffectRules> readWeatherEffectRules(const ruleset::Ruleset& ruleset);
core::Result<void> checkWeatherEffectsSection(const ruleset::Section& section);

// The damage change of each specialty in a weather, by special number: `specialties` names them in
// that order (the base ones, then the added ones). Empty when the weather changes nothing.
[[nodiscard]] std::vector<std::int32_t> specialtyPercents(const WeatherEffectRules& rules,
                                                          WeatherKind kind,
                                                          std::span<const std::string> specialties);

} // namespace dwe::game::weather
