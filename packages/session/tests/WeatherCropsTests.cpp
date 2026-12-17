#include <GameSession.hpp>
#include <WeatherCrops.hpp>
#include <WorldWeather.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "WeatherRig.hpp"

using dwe::game::weather::WeatherKind;
using dwe::session::harvestUnderWeather;
using dwe::session::WorldWeather;
using dwe::session::testing::TestPacks;

namespace {

constexpr std::int32_t CropsFarmScript = 207;
constexpr std::string_view Meat = "meat";

struct CropsRig {
  std::unique_ptr<dwe::session::GameSession> session;
  WorldWeather* weather = nullptr;
};

// A game on `map` at game hour `hour`.
CropsRig standingOn(const TestPacks& packs, std::string_view map, std::int64_t hour) {
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  WorldWeather* weather = dwe::session::testing::weather_rig::addWeather(packs, systems);
  CropsRig rig{.session =
                   dwe::session::testing::weather_rig::gameOn(packs, std::move(systems), map),
               .weather = weather};
  auto& clock = rig.session->clock();
  clock.restore(hour * clock.rules().framesPerMinute * 60, 0.0);
  return rig;
}

std::int64_t given(const CropsRig& rig, std::int32_t script, std::string_view item,
                   std::int64_t amount) {
  return harvestUnderWeather(*rig.weather, *rig.session, script, item, amount);
}

} // namespace

TEST_CASE("weather crops: a wet spell grows the farm's meat, a dry one shrinks it") {
  const TestPacks packs;
  CropsRig rig = standingOn(packs, "twna01", 500);
  const dwe::game::weather::WeatherHarvestRules& rules = rig.weather->rules().harvest;
  REQUIRE(rules.wet.percent > 0);
  REQUIRE(rules.dry.percent < 0);
  rig.weather->forceKind(WeatherKind::HeavyRain);
  CHECK(given(rig, CropsFarmScript, Meat, 5) ==
        dwe::game::weather::harvestAmount(5, rules.wet.percent));
  CHECK(given(rig, CropsFarmScript, Meat, 5) > 5);
  rig.weather->forceKind(WeatherKind::Clear);
  CHECK(given(rig, CropsFarmScript, Meat, 5) < 5);
  CHECK(given(rig, CropsFarmScript, Meat, 1) == 1);
  rig.weather->forceKind(WeatherKind::Cloudy);
  CHECK(given(rig, 164, "sirloin", 3) < 3);
}

TEST_CASE("weather crops: other scripts and items, the option off, no weather or a young game") {
  const TestPacks packs;
  CropsRig rig = standingOn(packs, "twna01", 500);
  rig.weather->forceKind(WeatherKind::HeavyRain);
  CHECK(given(rig, 1, Meat, 5) == 5);
  CHECK(given(rig, CropsFarmScript, "medicine", 5) == 5);
  rig.weather->setEffects(false);
  CHECK(given(rig, CropsFarmScript, Meat, 5) == 5);

  CropsRig indoors = standingOn(packs, "nowhere00", 500);
  indoors.weather->forceKind(WeatherKind::HeavyRain);
  CHECK(given(indoors, CropsFarmScript, Meat, 5) == 5);

  CropsRig young = standingOn(packs, "twna01", 2);
  young.weather->forceKind(WeatherKind::HeavyRain);
  CHECK(given(young, CropsFarmScript, Meat, 5) == 5);
}
