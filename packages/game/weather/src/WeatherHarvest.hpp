#pragma once

#include <WeatherClimate.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::weather {

// A spell of the last hours: wet from `rainyHours` rainy hours on, dry up to `rainyHours`.
struct HarvestSpell {
  std::int32_t rainyHours = 0;
  std::int32_t percent = 0;
};

// The farm's harvest: what the scripts in `scripts` give of the items in `items` grows after a wet
// spell and shrinks after a dry one, counted over the last `lookBackHours` hours of the map's
// weather (the hours under a kind of `rain`).
struct WeatherHarvestRules {
  std::vector<std::int32_t> scripts;
  std::vector<std::string> items;
  std::int32_t lookBackHours = 0;
  std::vector<WeatherKind> rain;
  HarvestSpell wet;
  HarvestSpell dry;

  [[nodiscard]] bool covers(std::int32_t script, std::string_view item) const;
  [[nodiscard]] bool rainy(WeatherKind kind) const;
  // The percent after `rainyHours` rainy hours in the look-back: wet's, dry's or 0 between them.
  [[nodiscard]] std::int32_t percentAfter(std::int32_t rainyHours) const;
};

// `amount` changed by `percent`, rounded, never under 1 when it was at least 1.
[[nodiscard]] std::int64_t harvestAmount(std::int64_t amount, std::int32_t percent);

} // namespace dwe::game::weather
