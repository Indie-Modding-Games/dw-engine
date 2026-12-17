#include <GameSession.hpp>
#include <WeatherCare.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "BattleAdapterRig.hpp"
#include "WeatherRig.hpp"

using dwe::game::weather::WeatherKind;
using dwe::session::WeatherCare;
using dwe::session::WorldWeather;
using dwe::session::testing::TestPacks;

namespace {

struct CareRig {
  std::unique_ptr<dwe::session::GameSession> session;
  WorldWeather* weather = nullptr;
  WeatherCare* care = nullptr;
};

// A new game whose partner's first specialty is battle; without `species` nothing tells its
// specialty.
CareRig startedCare(const TestPacks& packs, bool species) {
  dwe::session::testing::battle_rig::BattleRigAdapters adapters;
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  if (species) {
    systems = dwe::session::testing::battle_rig::battleSystems(packs, adapters, nullptr);
  }
  WorldWeather* weather = dwe::session::testing::weather_rig::addWeather(packs, systems);
  auto care = std::make_unique<WeatherCare>(
      dwe::session::WeatherCareDesc{.weather = weather, .battle = adapters.battle});
  CareRig rig{.session = nullptr, .weather = weather, .care = care.get()};
  systems.push_back(std::move(care));
  rig.session = dwe::session::testing::newGameWith(packs, std::move(systems));
  return rig;
}

std::int32_t happinessOf(const CareRig& rig) {
  return rig.session->partner().state().mood.happiness;
}

} // namespace

TEST_CASE("weather care: the partner likes its specialty's weather") {
  const TestPacks packs;
  const CareRig rig = startedCare(packs, true);
  const auto likes = rig.care->partnerLikes(*rig.session);
  REQUIRE(likes.has_value());
  CHECK(likes->likes == WeatherKind::Clear);
  CHECK(likes->dislikes == WeatherKind::Fog);
}

TEST_CASE("weather care: happiness moves one step per period under a liked or disliked weather") {
  const TestPacks packs;
  CareRig rig = startedCare(packs, true);
  const std::int32_t every = rig.weather->rules().mood.everyMinutes;
  REQUIRE(every > 0);
  const std::int32_t start = happinessOf(rig);
  rig.care->feelFor(*rig.session, every - 1, WeatherKind::Clear);
  CHECK(happinessOf(rig) == start);
  rig.care->feelFor(*rig.session, 1, WeatherKind::Clear);
  CHECK(happinessOf(rig) == start + rig.weather->rules().mood.liked);
  rig.care->feelFor(*rig.session, every * 2, WeatherKind::Fog);
  CHECK(happinessOf(rig) ==
        start + rig.weather->rules().mood.liked + (2 * rig.weather->rules().mood.disliked));
  const std::int32_t before = happinessOf(rig);
  rig.care->feelFor(*rig.session, every, WeatherKind::Cloudy);
  rig.care->feelFor(*rig.session, every, WeatherKind::None);
  CHECK(happinessOf(rig) == before);
}

TEST_CASE("weather care: nothing changes with the option off or without likes") {
  const TestPacks packs;
  CareRig rig = startedCare(packs, true);
  rig.weather->setEffects(false);
  CHECK_FALSE(rig.care->partnerLikes(*rig.session).has_value());
  const std::int32_t start = happinessOf(rig);
  rig.care->feelFor(*rig.session, 24 * 60, WeatherKind::Clear);
  CHECK(happinessOf(rig) == start);

  CareRig unknown = startedCare(packs, false);
  CHECK_FALSE(unknown.care->partnerLikes(*unknown.session).has_value());
}

namespace {

std::int32_t tirednessOf(const CareRig& rig) {
  return rig.session->partner().state().mood.tiredness;
}

} // namespace

TEST_CASE("weather care: long bad weather outdoors tires the partner, a roof starts it over") {
  const TestPacks packs;
  CareRig rig = startedCare(packs, true);
  const dwe::game::weather::WeatherExposureRules& rules = rig.weather->rules().exposure;
  REQUIRE(rules.everyMinutes > 0);
  const auto* storm = rules.row(WeatherKind::Storm);
  REQUIRE(storm != nullptr);
  const std::int32_t start = tirednessOf(rig);
  rig.care->exposeFor(*rig.session, rules.afterMinutes + rules.everyMinutes - 1,
                      WeatherKind::Storm);
  CHECK(tirednessOf(rig) == start);
  rig.care->exposeFor(*rig.session, 1, WeatherKind::Storm);
  CHECK(tirednessOf(rig) == start + storm->tiredness);
  rig.care->exposeFor(*rig.session, rules.everyMinutes, WeatherKind::None);
  CHECK(rig.care->exposedMinutes() == 0);
  rig.care->exposeFor(*rig.session, rules.everyMinutes, WeatherKind::Storm);
  CHECK(tirednessOf(rig) == start + storm->tiredness);
}

TEST_CASE(
    "weather care: its favourite weather, a weather without a row or the option off spare it") {
  const TestPacks packs;
  CareRig rig = startedCare(packs, true);
  const dwe::game::weather::WeatherExposureRules& rules = rig.weather->rules().exposure;
  const std::int64_t longSpell = rules.afterMinutes + (rules.everyMinutes * 4);
  const std::int32_t start = tirednessOf(rig);
  rig.care->exposeFor(*rig.session, longSpell, WeatherKind::Clear);
  rig.care->exposeFor(*rig.session, longSpell, WeatherKind::Cloudy);
  rig.weather->setEffects(false);
  rig.care->exposeFor(*rig.session, longSpell, WeatherKind::Storm);
  CHECK(tirednessOf(rig) == start);
  CHECK(rig.care->exposedMinutes() == 0);
}

TEST_CASE("weather care: a very long storm makes the partner sick, the same way every time") {
  const TestPacks packs;
  const auto sickAfter = [&packs] {
    CareRig rig = startedCare(packs, true);
    const dwe::game::weather::WeatherExposureRules& rules = rig.weather->rules().exposure;
    for (std::int32_t hour = 0; hour < 2000; ++hour) {
      rig.care->exposeFor(*rig.session, rules.everyMinutes, WeatherKind::Storm);
      if (rig.session->partner().state().conditions.has(dwe::game::partner::Condition::Sick)) {
        return hour;
      }
    }
    return -1;
  };
  const std::int32_t first = sickAfter();
  CHECK(first > 0);
  CHECK(sickAfter() == first);
}
