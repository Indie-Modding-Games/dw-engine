#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/script_warps.hpp>
#include <dwe/test_support/script_warp_fixtures.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("stepping on a warp trigger asks for a map change once") {
  MapDocument town = roomMap("town");
  fill(town, {.column = 50, .row = 40}, {.column = 52, .row = 41},
       112); // exit 2, at z -1000 to -800
  town.warps[2] = {.exit = 2,
                   .spawn = {0, 0, 300},
                   .rotation = 0,
                   .targetMap = 218,
                   .targetMapId = "house",
                   .targetExit = 0};
  MapDocument house = roomMap("house");
  house.warps[0] = {.exit = 0,
                    .spawn = {-102, 0, -1282},
                    .rotation = 2300,
                    .targetMap = -1,
                    .targetMapId = std::nullopt,
                    .targetExit = -1};

  dwe::scene::World world;
  Field field{world, originalRules()};
  REQUIRE(field.enterMap(town, 2).has_value());
  // Exit 2 spawns at the original's (0, 0, 300): world z -300, facing rotation 0 = world +Z.
  CHECK(glm::distance(field.player().position, glm::vec3{0.0F, 0.0F, -300.0F}) < 1e-3F);
  CHECK(field.player().yaw == doctest::Approx(0.0F));
  // The partner appears 200 units behind it (original z + 200 = world z - 200), facing it.
  CHECK(glm::distance(field.partner().position, glm::vec3{0.0F, 0.0F, -500.0F}) < 1e-3F);
  CHECK(std::abs(field.partner().yaw) == doctest::Approx(0.0F));

  field.setInput({.stick = {0.0F, 1.0F}});
  std::optional<MapChange> change;
  for (int i = 0; i < 600 && !change; ++i) {
    field.tick(Tick);
    change = field.takeMapChange();
  }
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "house");
  CHECK(change->exit == 0);
  CHECK(change->trigger == 112);
  CHECK(field.player().position.z < -800.0F);
  CHECK(field.mapChangePending());
  CHECK_FALSE(field.takeMapChange().has_value());

  // Nothing moves until the app enters the new map.
  const glm::vec3 waiting = field.player().position;
  run(field, 0.5F);
  CHECK(field.player().position == waiting);
  CHECK(field.player().motion == Motion::Idle);

  REQUIRE(field.enterMap(house, change->exit).has_value());
  CHECK(field.mapId() == "house");
  CHECK_FALSE(field.mapChangePending());
  CHECK(glm::distance(field.player().position, glm::vec3{-102.0F, 0.0F, 1282.0F}) < 1e-3F);
  CHECK(dwe::assets::yawToOriginal(field.player().yaw) == 2300);
  CHECK(partnerDistance(field) == doctest::Approx(200.0F).epsilon(1e-3));
  CHECK_FALSE(field.enterMap(house, 12).has_value());
}

TEST_CASE(
    "the field keeps the region lists of the map it entered, for how the partner feels about the map") {
  constexpr std::int32_t NoRegion = dwe::assets::MapRegions::NoRegion;
  MapDocument town = roomMap("town");
  town.regions = {.a = {1, 2, NoRegion, NoRegion}, .b = {3, NoRegion, NoRegion, NoRegion}};
  MapDocument house = roomMap("house");
  house.regions = {.a = {4, NoRegion, NoRegion, NoRegion}, .b = {5, 6, NoRegion, NoRegion}};
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(0.0F, 0.0F));
  CHECK(field.regions().a == town.regions.a);
  CHECK(field.regions().b == town.regions.b);
  field.enterMapAt(house, at(0.0F, 0.0F));
  CHECK(field.regions().a == house.regions.a);
  CHECK(field.regions().b == house.regions.b);
}

TEST_CASE("a trigger fires when stepped onto, not while standing on it") {
  MapDocument town = roomMap("town");
  fill(town, {.column = 50, .row = 50}, {.column = 50, .row = 50}, 112);
  town.warps[2].targetMapId = "house";
  town.warps[2].targetExit = 0;
  fill(town, {.column = 55, .row = 50}, {.column = 55, .row = 50}, 54); // a script trigger

  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(50.0F, 50.0F)); // spawned on the warp
  run(field, 0.5F);
  CHECK_FALSE(field.mapChangePending());

  field.setInput({.stick = {1.0F, 0.0F}}); // walk east over the script trigger
  bool stepped = false;
  for (int i = 0; i < 120; ++i) {
    field.tick(Tick);
    for (const auto& step : field.triggerSteps()) {
      CHECK(step.trigger == 54);
      CHECK(step.cell == CollisionCell{.column = 55, .row = 50});
      stepped = true;
    }
  }
  CHECK(stepped);
  CHECK_FALSE(field.mapChangePending());

  field.setInput({.stick = {-1.0F, 0.0F}, .run = true}); // back west onto the warp
  run(field, 1.0F);
  CHECK(field.mapChangePending());
}

TEST_CASE("the field reads its cells by the trigger bands of its rules") {
  MapDocument town = roomMap("town");
  fill(town, {.column = 50, .row = 50}, {.column = 50, .row = 50}, 32); // exit 2 in the new band
  town.warps[2].targetMapId = "house";
  town.warps[2].targetExit = 0;
  fill(town, {.column = 55, .row = 50}, {.column = 55, .row = 50}, 112); // no exit any more
  auto rules = originalRules();
  rules.triggers.exits = {.first = 30, .last = 39};

  dwe::scene::World world;
  Field field{world, rules};
  field.enterMapAt(town, at(53.0F, 50.0F));
  field.setInput({.stick = {1.0F, 0.0F}}); // east over 112: a cell that only runs its section
  bool stepped = false;
  for (int i = 0; i < 120; ++i) {
    field.tick(Tick);
    for (const auto& step : field.triggerSteps()) {
      CHECK(step.trigger == 112);
      stepped = true;
    }
  }
  CHECK(stepped);
  CHECK_FALSE(field.mapChangePending());

  field.setInput({.stick = {-1.0F, 0.0F}, .run = true}); // back west onto 32
  std::optional<MapChange> change;
  for (int i = 0; i < 300 && !change; ++i) {
    field.tick(Tick);
    change = field.takeMapChange();
  }
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "house");
  CHECK(change->trigger == 32);
}

TEST_CASE("a warp from a script whose triggers say it is taken works like a map warp") {
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({})}};
  const auto change = walkSouth(field, house);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "town");
  CHECK(change->exit == 2);
  CHECK(change->trigger == 51);

  // With trigger 203 set the script does something else: the cell is a trigger step like any other.
  dwe::scene::World later;
  Field after{later, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({203})}};
  CHECK_FALSE(walkSouth(after, house).has_value());
}

TEST_CASE("a warp from a script the field cannot decide is not taken") {
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  dwe::game::field::ScriptWarp door = houseDoor();
  door.guard.terms.emplace_back(dwe::game::field::GuardChoice{.arm = 1, .selection = true});
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = {door}, .facts = triggersSet({})}};
  CHECK_FALSE(walkSouth(field, house).has_value());
  // Nor without the triggers.
  dwe::scene::World unknown;
  Field blind{unknown, originalRules(), {.warps = {houseDoor()}}};
  CHECK_FALSE(walkSouth(blind, house).has_value());
}

TEST_CASE(
    "a warp behind a recursion the extraction cut is taken under the vanilla policy and logged once") {
  const LogLines logged;
  constexpr std::string_view Site = "script 63, offset 0x0120";

  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  dwe::game::field::ScriptWarp door = houseDoor();
  door.guard.terms.emplace_back(dwe::game::field::GuardRecursion{.site = std::string{Site}});
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = {door}, .facts = triggersSet({})}};
  CHECK(walkSouth(field, house).has_value());
  CHECK(walkSouth(field, house).has_value());
  CHECK(logged.count(Site) == 1);

  dwe::scene::World strict;
  Field denied{strict,
               originalRules(),
               {.warps = {door},
                .facts = triggersSet({}),
                .writeTrigger = {},
                .unknownPolicy = dwe::game::field::UnknownPolicy::Deny}};
  CHECK_FALSE(walkSouth(denied, house).has_value());
}

TEST_CASE(
    "a warp the extraction gives behind a recursion is taken under the vanilla policy and logged once") {
  const LogLines logged;

  const auto warps = dwe::game::field::parseScriptWarps(dwe::test_support::RecursionWarpYaml);
  REQUIRE(warps.has_value());
  MapDocument house = roomMap(std::string{dwe::test_support::RecursionWarpHouse});
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = *warps, .facts = triggersSet({})}};
  const auto change = walkSouth(field, house);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == dwe::test_support::RecursionWarpTown);
  CHECK(change->exit == 2);
  CHECK(walkSouth(field, house).has_value());
  const std::string_view site = dwe::test_support::RecursionWarpSite;
  CHECK(logged.count(site) == 1);
}

TEST_CASE("a warp from a script on a confirm cell needs the button there") {
  MapDocument house = roomMap("house");
  fill(house, {.column = 49, .row = 49}, {.column = 51, .row = 51}, 80);
  dwe::game::field::ScriptWarp sign = houseDoor();
  sign.via = dwe::game::field::WarpVia::Confirm;
  sign.section = 80;
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = {sign}, .facts = triggersSet({})}};
  field.enterMapAt(house, at(0.0F, 0.0F));
  field.setInput({});
  run(field, 0.5F);
  CHECK_FALSE(field.mapChangePending());
  field.setInput({.confirm = true});
  field.tick(Tick);
  CHECK(field.mapChangePending());
}

} // namespace dwe::game::field::testing
