#include <GameSession.hpp>
#include <WeatherFishing.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <utility>
#include <vector>

#include "WeatherRig.hpp"

using dwe::game::weather::WeatherKind;
using dwe::session::WeatherFishing;
using dwe::session::WorldWeather;
using dwe::session::testing::TestPacks;

namespace {

struct FishingRig {
  std::unique_ptr<dwe::session::GameSession> session;
  WorldWeather* weather = nullptr;
  WeatherFishing* fishing = nullptr;
};

// A game whose player stands on `map`, or nowhere for an empty one.
FishingRig standingOn(const TestPacks& packs, std::string_view map) {
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  WorldWeather* weather = dwe::session::testing::weather_rig::addWeather(packs, systems);
  auto fishing = std::make_unique<WeatherFishing>(
      dwe::session::WeatherFishingDesc{.weather = weather, .fishing = nullptr});
  FishingRig rig{.session = nullptr, .weather = weather, .fishing = fishing.get()};
  systems.push_back(std::move(fishing));
  rig.session = dwe::session::testing::weather_rig::gameOn(packs, std::move(systems), map);
  return rig;
}

} // namespace

TEST_CASE("weather fishing: the bites follow the weather where the player stands") {
  const TestPacks packs;
  FishingRig rig = standingOn(packs, "twna01");
  rig.weather->forceKind(WeatherKind::HeavyRain);
  const std::int32_t rain = rig.weather->rules().fishing.percentUnder(WeatherKind::HeavyRain);
  CHECK(rain > 0);
  CHECK(rig.fishing->biteBonus(*rig.session) == rain);
  rig.weather->forceKind(WeatherKind::Storm);
  CHECK(rig.fishing->biteBonus(*rig.session) < 0);
  rig.weather->forceKind(WeatherKind::Clear);
  CHECK(rig.fishing->biteBonus(*rig.session) == 0);
}

TEST_CASE("weather fishing: no change indoors, nowhere or with the option off") {
  const TestPacks packs;
  FishingRig rig = standingOn(packs, "twna01");
  rig.weather->forceKind(WeatherKind::HeavyRain);
  rig.weather->setEffects(false);
  CHECK(rig.fishing->biteBonus(*rig.session) == 0);
  FishingRig nowhere = standingOn(packs, "");
  nowhere.weather->forceKind(WeatherKind::HeavyRain);
  CHECK(nowhere.fishing->biteBonus(*nowhere.session) == 0);
  FishingRig indoors = standingOn(packs, "nowhere00");
  indoors.weather->forceKind(WeatherKind::HeavyRain);
  CHECK(indoors.fishing->biteBonus(*indoors.session) == 0);
}
