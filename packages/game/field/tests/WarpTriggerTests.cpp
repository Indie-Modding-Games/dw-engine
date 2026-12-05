#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldScriptWarps.hpp>
#include <TestSupportScriptWarpFixtures.hpp>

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

namespace {

// Walks east for two seconds and gives the trigger steps taken.
std::vector<TriggerStep> walkEastForSteps(Field& field) {
  field.actors().host().setInput({.stick = {1.0F, 0.0F}});
  return tickSteps(field, 120);
}

} // namespace

TEST_CASE("stepping on a warp trigger asks for a map change once") {
  // Exit 2, at z -1000 to -800.
  const MapDocument town = townWithSpawnExit();
  MapDocument house = roomMap("house");
  house.warps[0] = {.exit = 0,
                    .spawn = {-102, 0, -1282},
                    .rotation = 2300,
                    .targetMap = -1,
                    .targetMapId = std::nullopt,
                    .targetExit = -1};

  scene::World world;
  Field field{world, originalRules()};
  REQUIRE(field.enterMap(town, 2).has_value());
  // Exit 2 spawns at the original's (0, 0, 300): world z -300, facing rotation 0 = world +Z.
  CHECK(glm::distance(field.actors().host().state().position, glm::vec3{0.0F, 0.0F, -300.0F}) <
        1e-3F);
  CHECK(field.actors().host().state().yaw == doctest::Approx(0.0F));
  // The partner appears 200 units behind it (original z + 200 = world z - 200), facing it.
  CHECK(glm::distance(field.actors().partner().state().position, glm::vec3{0.0F, 0.0F, -500.0F}) <
        1e-3F);
  CHECK(std::abs(field.actors().partner().state().yaw) == doctest::Approx(0.0F));

  field.actors().host().setInput({.stick = {0.0F, 1.0F}});
  std::optional<MapChange> change = tickToChange(field, 600);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "house");
  CHECK(change->exit == 0);
  CHECK(change->trigger == 112);
  CHECK(field.actors().host().state().position.z < -800.0F);
  CHECK(field.transition().mapChangePending());
  CHECK_FALSE(field.transition().takeMapChange().has_value());

  // Nothing moves until the app enters the new map.
  const glm::vec3 waiting = field.actors().host().state().position;
  run(field, 0.5F);
  CHECK(field.actors().host().state().position == waiting);
  CHECK(field.actors().host().state().motion == Motion::Idle);

  REQUIRE(field.enterMap(house, change->exit).has_value());
  CHECK(field.terrain().mapId() == "house");
  CHECK_FALSE(field.transition().mapChangePending());
  CHECK(glm::distance(field.actors().host().state().position, glm::vec3{-102.0F, 0.0F, 1282.0F}) <
        1e-3F);
  CHECK(assets::yawToOriginal(field.actors().host().state().yaw) == 2300);
  CHECK(partnerDistance(field) == doctest::Approx(200.0F).epsilon(1e-3));
  CHECK_FALSE(field.enterMap(house, 12).has_value());
}

TEST_CASE(
    "the field keeps the region lists of the map it entered, for how the partner feels about the map") {
  constexpr std::int32_t NoRegion = assets::MapRegions::NoRegion;
  MapDocument town = roomMap("town");
  town.regions = {.a = {1, 2, NoRegion, NoRegion}, .b = {3, NoRegion, NoRegion, NoRegion}};
  MapDocument house = roomMap("house");
  house.regions = {.a = {4, NoRegion, NoRegion, NoRegion}, .b = {5, 6, NoRegion, NoRegion}};
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(0.0F, 0.0F));
  CHECK(field.terrain().regions().a == town.regions.a);
  CHECK(field.terrain().regions().b == town.regions.b);
  field.enterMapAt(house, at(0.0F, 0.0F));
  CHECK(field.terrain().regions().a == house.regions.a);
  CHECK(field.terrain().regions().b == house.regions.b);
}

TEST_CASE("a trigger fires when stepped onto, not while standing on it") {
  MapDocument town = houseBoundTown();
  fill(town, {.column = 50, .row = 50}, {.column = 50, .row = 50}, 112);
  fill(town, {.column = 55, .row = 50}, {.column = 55, .row = 50}, 54); // a script trigger

  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(50.0F, 50.0F)); // spawned on the warp
  run(field, 0.5F);
  CHECK_FALSE(field.transition().mapChangePending());

  // walk east over the script trigger
  const std::vector<TriggerStep> steps = walkEastForSteps(field);
  CHECK_FALSE(steps.empty());
  for (const TriggerStep& step : steps) {
    CHECK(step.trigger == 54);
    CHECK(step.cell == CollisionCell{.column = 55, .row = 50});
  }
  CHECK_FALSE(field.transition().mapChangePending());

  field.actors().host().setInput({.stick = {-1.0F, 0.0F}, .run = true}); // back west onto the warp
  run(field, 1.0F);
  CHECK(field.transition().mapChangePending());
}

TEST_CASE("the field reads its cells by the trigger bands of its rules") {
  MapDocument town = houseBoundTown();
  fill(town, {.column = 50, .row = 50}, {.column = 50, .row = 50}, 32);  // exit 2 in the new band
  fill(town, {.column = 55, .row = 50}, {.column = 55, .row = 50}, 112); // no exit any more
  auto rules = originalRules();
  rules.triggers.exits = {.first = 30, .last = 39};

  scene::World world;
  Field field{world, rules};
  field.enterMapAt(town, at(53.0F, 50.0F));
  // east over 112: a cell that only runs its section
  const std::vector<TriggerStep> steps = walkEastForSteps(field);
  CHECK_FALSE(steps.empty());
  for (const TriggerStep& step : steps) {
    CHECK(step.trigger == 112);
  }
  CHECK_FALSE(field.transition().mapChangePending());

  field.actors().host().setInput({.stick = {-1.0F, 0.0F}, .run = true}); // back west onto 32
  std::optional<MapChange> change = tickToChange(field);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "house");
  CHECK(change->trigger == 32);
}

TEST_CASE("a warp from a script whose triggers say it is taken works like a map warp") {
  MapDocument house = houseWithDoor();
  scene::World world;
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
  scene::World later;
  Field after{later, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({203})}};
  CHECK_FALSE(walkSouth(after, house).has_value());
}

TEST_CASE("a warp from a script the field cannot decide is not taken") {
  MapDocument house = houseWithDoor();
  ScriptWarp door = houseDoor();
  door.guard.terms.emplace_back(GuardChoice{.arm = 1, .selection = true});
  scene::World world;
  Field field{world, originalRules(), {.warps = {door}, .facts = triggersSet({})}};
  CHECK_FALSE(walkSouth(field, house).has_value());
  // Nor without the triggers.
  scene::World unknown;
  Field blind{unknown, originalRules(), {.warps = {houseDoor()}}};
  CHECK_FALSE(walkSouth(blind, house).has_value());
}

TEST_CASE(
    "a warp behind a recursion the extraction cut is taken under the vanilla policy and logged once") {
  const LogLines logged;
  constexpr std::string_view Site = "script 63, offset 0x0120";

  MapDocument house = houseWithDoor();
  ScriptWarp door = houseDoor();
  door.guard.terms.emplace_back(GuardRecursion{.site = std::string{Site}});
  scene::World world;
  Field field{world, originalRules(), {.warps = {door}, .facts = triggersSet({})}};
  CHECK(walkSouth(field, house).has_value());
  CHECK(walkSouth(field, house).has_value());
  CHECK(logged.count(Site) == 1);

  scene::World strict;
  Field denied{strict,
               originalRules(),
               {.warps = {door},
                .facts = triggersSet({}),
                .writeTrigger = {},
                .unknownPolicy = UnknownPolicy::Deny}};
  CHECK_FALSE(walkSouth(denied, house).has_value());
}

TEST_CASE(
    "a warp the extraction gives behind a recursion is taken under the vanilla policy and logged once") {
  const LogLines logged;

  const auto warps = parseScriptWarps(dwe::test_support::RecursionWarpYaml);
  REQUIRE(warps.has_value());
  MapDocument house = roomMap(std::string{dwe::test_support::RecursionWarpHouse});
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  scene::World world;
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
  ScriptWarp sign = houseDoor();
  sign.via = WarpVia::Confirm;
  sign.section = 80;
  scene::World world;
  Field field{world, originalRules(), {.warps = {sign}, .facts = triggersSet({})}};
  field.enterMapAt(house, at(0.0F, 0.0F));
  field.actors().host().setInput({});
  run(field, 0.5F);
  CHECK_FALSE(field.transition().mapChangePending());
  field.actors().host().setInput({.confirm = true});
  field.tick(Tick);
  CHECK(field.transition().mapChangePending());
}

} // namespace dwe::game::field::testing
