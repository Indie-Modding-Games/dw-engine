#include <GameSession.hpp>
#include <WeatherClimate.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::game::weather::WeatherKind;
using dwe::session::WeatherSeed;
using dwe::session::WorldWeather;
using dwe::session::testing::TestPacks;

namespace {

struct WorldRig {
  std::unique_ptr<dwe::session::GameSession> session;
  WorldWeather* weather = nullptr;
};

WorldRig startedWorld(const TestPacks& packs) {
  auto seed = std::make_unique<WeatherSeed>();
  auto weather = std::make_unique<WorldWeather>(
      dwe::session::WorldWeatherDesc{.files = &packs.files(), .seed = seed.get()});
  WorldRig rig{.session = nullptr, .weather = weather.get()};
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  systems.push_back(std::move(seed));
  systems.push_back(std::move(weather));
  rig.session = dwe::session::testing::newGameWith(packs, std::move(systems));
  return rig;
}

dwe::assets::DigimonRow rowOf(std::string id, std::int32_t level) {
  dwe::assets::DigimonRow row;
  row.id = std::move(id);
  row.level = level;
  row.boneCount = 10;
  row.moves[0] = "first_move";
  return row;
}

struct WildMap {
  dwe::assets::DigimonTable species;
  std::vector<dwe::assets::MapNpc> npcs;
  std::vector<std::size_t> slots;
};

WildMap rookieMap(std::size_t count) {
  WildMap map;
  for (const char* id : {"agum", "ykag", "sngb", "icem"}) {
    map.species.digimon.push_back(rowOf(id, 3));
  }
  map.species.digimon.push_back(rowOf("yuki", 4));
  map.npcs.resize(count);
  for (dwe::assets::MapNpc& npc : map.npcs) {
    npc.digimon = "agum";
    npc.moves = {0x2E, 0xFF, 0xFF, 0xFF};
  }
  map.slots.resize(count);
  std::iota(map.slots.begin(), map.slots.end(), std::size_t{0});
  return map;
}

} // namespace

TEST_CASE("world weather: a weather brings its species onto the wild enemies of their stage") {
  const TestPacks packs;
  WorldRig rig = startedWorld(packs);
  rig.weather->forceKind(WeatherKind::HeavySnow);
  WildMap map = rookieMap(200);
  const std::size_t swapped =
      rig.weather->swapWildEnemies(*rig.session, "twna01", map.npcs, map.slots, map.species);
  CHECK(swapped > 0);
  CHECK(swapped < 60);
  const std::array<std::string, 3> snowRookies{"ykag", "sngb", "icem"};
  for (const dwe::assets::MapNpc& npc : map.npcs) {
    REQUIRE(npc.digimon.has_value());
    CHECK(npc.standIn == (*npc.digimon != "agum"));
    if (*npc.digimon != "agum") {
      CHECK(std::ranges::contains(snowRookies, *npc.digimon));
      CHECK(npc.moves[0] == 0x2E);
    }
  }
  WildMap again = rookieMap(200);
  rig.weather->swapWildEnemies(*rig.session, "twna01", again.npcs, again.slots, again.species);
  CHECK(std::ranges::equal(map.npcs, again.npcs, {}, &dwe::assets::MapNpc::digimon,
                           &dwe::assets::MapNpc::digimon));
}

TEST_CASE("world weather: no spawns with the option off, without a row or off the slots") {
  const TestPacks packs;
  WorldRig rig = startedWorld(packs);
  rig.weather->forceKind(WeatherKind::HeavySnow);
  WildMap map = rookieMap(200);
  rig.weather->setEffects(false);
  CHECK(rig.weather->swapWildEnemies(*rig.session, "twna01", map.npcs, map.slots, map.species) ==
        0);
  rig.weather->setEffects(true);
  rig.weather->forceKind(WeatherKind::Cloudy);
  CHECK(rig.weather->swapWildEnemies(*rig.session, "twna01", map.npcs, map.slots, map.species) ==
        0);
  rig.weather->forceKind(WeatherKind::HeavySnow);
  CHECK(rig.weather->swapWildEnemies(*rig.session, "twna01", map.npcs, {}, map.species) == 0);
}

TEST_CASE("world weather: a map of an area has the field's roll, others none") {
  const TestPacks packs;
  WorldRig rig = startedWorld(packs);
  const auto* area = rig.weather->areaOf("twna01");
  REQUIRE(area != nullptr);
  CHECK(area->id == "file_city");
  const WeatherKind now = rig.weather->kindOn(*rig.session, "twna01");
  CHECK(now != WeatherKind::None);
  CHECK(now == rig.weather->kindAt(*area, dwe::session::weatherHourOf(*rig.session)));
  CHECK(rig.weather->areaOf("nowhere00") == nullptr);
  CHECK(rig.weather->kindOn(*rig.session, "nowhere00") == WeatherKind::None);
  CHECK(rig.weather->kindOn(*rig.session, "") == WeatherKind::None);
}

TEST_CASE("world weather: with the option off every question answers no weather") {
  const TestPacks packs;
  WorldRig rig = startedWorld(packs);
  rig.weather->setEffects(false);
  CHECK_FALSE(rig.weather->effects());
  CHECK(rig.weather->kindOn(*rig.session, "twna01") == WeatherKind::None);
  rig.weather->setEffects(true);
  CHECK(rig.weather->kindOn(*rig.session, "twna01") != WeatherKind::None);
}

TEST_CASE("world weather: the base ruleset's weather_effects section is read") {
  const TestPacks packs;
  const WorldRig rig = startedWorld(packs);
  REQUIRE(rig.weather->rules().battleRow(WeatherKind::Storm) != nullptr);
  CHECK_FALSE(rig.weather->rules().battleRow(WeatherKind::Storm)->changes.empty());
}

TEST_CASE("world weather: the hour follows the game clock") {
  const TestPacks packs;
  WorldRig rig = startedWorld(packs);
  const std::int64_t before = dwe::session::weatherHourOf(*rig.session);
  rig.session->clock().setSpeed(dwe::session::testing::SixtyGameHoursPerSecond);
  dwe::session::testing::careFor(*rig.session, 1.0);
  CHECK(dwe::session::weatherHourOf(*rig.session) > before);
}
