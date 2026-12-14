#pragma once

#include <WeatherClimate.hpp>

#include <cstdint>
#include <vector>

namespace dwe::game::weather {

// The percent a weather adds to (or takes from) the fish's bite chances.
struct BiteWeatherRow {
  WeatherKind kind = WeatherKind::None;
  std::int32_t percent = 0;
};

struct WeatherBiteRules {
  std::vector<BiteWeatherRow> rows;

  // 0 under a weather without a row, and with no weather.
  [[nodiscard]] std::int32_t percentUnder(WeatherKind kind) const;
};

} // namespace dwe::game::weather
