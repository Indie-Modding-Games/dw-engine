#pragma once

#include <WeatherClimate.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::weather {

// A species a weather may bring onto a map, and how often against the others of its row.
struct SpawnCandidate {
  std::string species;
  std::int32_t weight = 1;

  friend bool operator==(const SpawnCandidate&, const SpawnCandidate&) = default;
};

// Who a weather brings: each plain wild enemy has `chance` in 100 of being one of `species`
// instead (one of its own stage); a species listed only under some weathers is met only in them.
struct SpawnWeatherRow {
  WeatherKind kind = WeatherKind::None;
  std::int32_t chance = 0;
  std::vector<SpawnCandidate> species;
};

// The species a wild enemy meets instead in this weather, from one roll: none when the roll misses
// the chance or no candidate passes `eligible` (the same stage as the enemy, a species with a
// model).
[[nodiscard]] std::optional<std::string>
weatherSpawn(const SpawnWeatherRow& row, std::uint64_t roll,
             const std::function<bool(std::string_view)>& eligible);

} // namespace dwe::game::weather
