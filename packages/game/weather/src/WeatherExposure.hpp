#pragma once

#include <WeatherClimate.hpp>

#include <cstdint>
#include <vector>

namespace dwe::game::weather {

// What a long spell outdoors under one weather does to the partner each step: tiredness, and a
// chance in 100 of falling sick.
struct ExposureRow {
  WeatherKind kind = WeatherKind::None;
  std::int32_t tiredness = 0;
  std::int32_t sickness = 0;
};

// Care under long bad weather: once the partner has been outdoors `afterMinutes` game minutes in a
// row under weathers of `rows`, every `everyMinutes` more it takes the row's tiredness and its
// sickness roll. Indoors, or under a weather without a row, the count starts over.
struct WeatherExposureRules {
  std::int32_t afterMinutes = 0;
  std::int32_t everyMinutes = 0;
  std::vector<ExposureRow> rows;

  [[nodiscard]] const ExposureRow* row(WeatherKind kind) const;
};

} // namespace dwe::game::weather
