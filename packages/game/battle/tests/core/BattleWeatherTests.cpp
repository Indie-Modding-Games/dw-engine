// The field's weather in battle (apps/docs/modules/game/weather.md, «Weather effects»).
#include <Traits.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "HitDamage.hpp"

using namespace battle_test;
using dwe::ruleset::withPercent;

namespace {

// The specials 0 to 4 (fire, battle, air, earth, ice) changed by these percents.
Change weather(std::vector<std::int32_t> percents) {
  return [percents = std::move(percents)](Bench& bench) {
    bench.state.weather = {.kind = "storm", .specialtyPercent = percents};
  };
}

} // namespace

TEST_CASE("weather: a technique takes the change of its specialty") {
  const std::int32_t shot = hitDamage("shot");
  const std::int32_t punch = hitDamage("punch");
  CHECK(hitDamage("shot", weather({-20, 0, 0, 0, 10})) == withPercent(shot, -20));
  CHECK(hitDamage("punch", weather({-20, 0, 0, 0, 10})) == punch);
  CHECK(hitDamage("wide_blast", weather({-20, 0, 0, 0, 10})) ==
        withPercent(hitDamage("wide_blast"), 10));
  CHECK(hitDamage("punch", weather({0, 15})) == withPercent(punch, 15));
}

TEST_CASE("weather: no weather, a short table or a finisher change nothing") {
  CHECK(hitDamage("wide_blast", weather({30})) == hitDamage("wide_blast"));
  CHECK(hitDamage("shot", weather({})) == hitDamage("shot"));
  CHECK(hitDamage("big_finish", weather({0, 50})) == hitDamage("big_finish"));
  CHECK(hitDamage("counter", weather({0, 50})) == hitDamage("counter"));
}

TEST_CASE("weather: the weather adds to the traits' rise") {
  const std::int32_t punch = hitDamage("punch");
  const Change both = [](Bench& bench) {
    bench.fighter(PartnerId).combatant.traits = {.meleeDamagePercent = 20};
    bench.state.weather = {.kind = "fog", .specialtyPercent = {0, 10}};
  };
  CHECK(hitDamage("punch", both) == withPercent(punch, 30));
}

TEST_CASE("weather: a battle keeps its setup's weather") {
  BattleSetup setup = duel(evenStats(500, 200), evenStats(500, 200));
  setup.weather = {.kind = "light_rain", .specialtyPercent = {-10}};
  const Bench bench{setup};
  CHECK(bench.state.weather.kind == "light_rain");
  CHECK(bench.state.weather.percentOf(0) == -10);
  CHECK(bench.state.weather.percentOf(3) == 0);
  CHECK(bench.state.weather.percentOf(-1) == 0);
}
