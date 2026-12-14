#pragma once

#include <SessionSystem.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "SessionRig.hpp"
#include "adapter_fixture.hpp"

// The weather systems of the weather tests: the playthrough's seed and the world's weather.
namespace dwe::session::testing::weather_rig {

// Adds the seed and the world's weather to `systems`; the weather, for the test to steer.
inline WorldWeather* addWeather(const TestPacks& packs,
                                std::vector<std::unique_ptr<SessionSystem>>& systems) {
  auto seed = std::make_unique<WeatherSeed>();
  auto weather =
      std::make_unique<WorldWeather>(WorldWeatherDesc{.files = &packs.files(), .seed = seed.get()});
  WorldWeather* world = weather.get();
  systems.push_back(std::move(seed));
  systems.push_back(std::move(weather));
  return world;
}

// A new game with `systems` whose player stands on `map`, or nowhere for an empty one.
inline std::unique_ptr<GameSession> gameOn(const TestPacks& packs,
                                           std::vector<std::unique_ptr<SessionSystem>> systems,
                                           std::string_view map) {
  auto session = newGameWith(packs, std::move(systems));
  if (!map.empty()) {
    const auto placed = session_rig::placedOn(session->saves().saveFile().value(), map);
    REQUIRE(session->saves().loadFile(session_rig::throughText(placed)));
  }
  return session;
}

} // namespace dwe::session::testing::weather_rig
