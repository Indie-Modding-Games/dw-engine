#pragma once

#include <WeatherClimate.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace weather_test {

inline dwe::game::weather::ClimateRules packRules() {
  std::ifstream file{std::filesystem::path{DWE_GAME_PACK} / "field" / "weather.yaml"};
  std::stringstream text;
  text << file.rdbuf();
  auto rules = dwe::game::weather::parseClimateRules(text.str());
  REQUIRE(rules.has_value());
  return *rules;
}

inline std::size_t slotOf(dwe::game::weather::WeatherKind kind) {
  return static_cast<std::size_t>(std::ranges::find(dwe::game::weather::RolledKinds, kind) -
                                  dwe::game::weather::RolledKinds.begin());
}

} // namespace weather_test
