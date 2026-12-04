#include <dwe/game/field/field.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("click-to-move walks around walls to the target") {
  auto map = roomMap("room");
  fill(map, {.column = 50, .row = 30}, {.column = 50, .row = 65}, Blocked); // gap at z 1600 to 2000
  fill(map, {.column = 45, .row = 68}, {.column = 46, .row = 69},
       113); // an unrelated warp near the gap
  map.warps[3].targetMapId = "elsewhere";
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(-1000.0F, 0.0F));

  const glm::vec3 target{1000.0F, 0.0F, 0.0F};
  field.setInput({.moveTarget = target});
  CHECK(field.hasMoveTarget());
  CHECK_FALSE(field.path().empty());
  field.setInput({});
  for (int i = 0; i < 60 * 20 && field.hasMoveTarget(); ++i) {
    field.tick(Tick);
    CHECK_FALSE(field.mapChangePending());
  }
  CHECK_FALSE(field.hasMoveTarget());
  CHECK(glm::distance(field.player().position, target) <=
        field.rules().input.arriveDistance + 1.0F);
  run(field, 0.2F);
  CHECK(field.player().motion == Motion::Idle);

  // A click on a wall goes to the nearest free cell; the stick cancels a target.
  field.setInput({.moveTarget = glm::vec3{50.0F, 0.0F, 0.0F}});
  CHECK(field.hasMoveTarget());
  field.setInput({.stick = {0.0F, 1.0F}});
  field.tick(Tick);
  CHECK_FALSE(field.hasMoveTarget());
  // A click that cannot be reached does nothing.
  fill(map, {.column = 50, .row = 66}, {.column = 50, .row = 69}, Blocked);
  field.enterMapAt(map, at(-1000.0F, 0.0F));
  field.setInput({.moveTarget = target});
  CHECK_FALSE(field.hasMoveTarget());
}

TEST_CASE("a click-to-move target never outlives a hold of the player") {
  auto map = roomMap("room");
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(-1000.0F, 0.0F));
  const glm::vec3 target{1000.0F, 0.0F, 0.0F};
  run(field, 0.5F); // past the entry's fade

  // A script (a talk) takes the player while he walks to a click: the target goes, and the player
  // stands still once the script lets go.
  field.setInput({.moveTarget = target});
  REQUIRE(field.hasMoveTarget());
  field.setInput({});
  field.tick(Tick);
  CHECK(field.playerFree());
  field.holdForScript(true);
  field.tick(Tick);
  CHECK_FALSE(field.hasMoveTarget());
  CHECK_FALSE(field.playerFree());
  // A click while held (the one that closes a textbox) is no walk order either.
  field.setInput({.moveTarget = target});
  CHECK_FALSE(field.hasMoveTarget());
  field.holdForScript(false);
  field.setInput({});
  const glm::vec3 released = field.player().position;
  run(field, 1.0F);
  CHECK(glm::distance(field.player().position, released) < 1.0F);

  // The same for a care scene (praise, feeding, the toilet) ...
  field.setInput({.moveTarget = target});
  REQUIRE(field.hasMoveTarget());
  field.holdForCare(true);
  CHECK_FALSE(field.hasMoveTarget());
  field.setInput({.moveTarget = target});
  CHECK_FALSE(field.hasMoveTarget());
  field.holdForCare(false);

  // ... and for whatever runs instead of the field (a menu, a gym course, a battle), which drops
  // it.
  field.setInput({.moveTarget = target});
  REQUIRE(field.hasMoveTarget());
  field.dropMoveTarget();
  CHECK_FALSE(field.hasMoveTarget());
  CHECK(field.path().empty());
}

TEST_CASE("a click on a warp walks onto it") {
  MapDocument town = roomMap("town");
  fill(town, {.column = 50, .row = 40}, {.column = 52, .row = 41}, 112);
  town.warps[2].targetMapId = "house";
  town.warps[2].targetExit = 0;
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(-1000.0F, 1000.0F));
  field.setInput(
      {.run = true, .moveTarget = dwe::assets::collisionCellCenter({.column = 51, .row = 40})});
  field.setInput({.run = true});
  std::optional<MapChange> change;
  for (int i = 0; i < 60 * 10 && !change; ++i) {
    field.tick(Tick);
    change = field.takeMapChange();
  }
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "house");
}

TEST_CASE(
    "click-to-move from a spawn on a script warp's cells walks off them without changing the map") {
  MapDocument house = roomMap("house");
  constexpr std::uint8_t ScriptStep = 51;
  // The player arrives inside a block of step cells whose warp is on: every cell around is the same
  // warp.
  fill(house, {.column = 47, .row = 47}, {.column = 53, .row = 53}, ScriptStep);
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({})}};
  field.enterMapAt(house, {.position = dwe::assets::collisionCellCenter({.column = 50, .row = 50}),
                           .yaw = 0.0F});
  const glm::vec3 target = dwe::assets::collisionCellCenter({.column = 50, .row = 40});
  field.setInput({.moveTarget = target});
  REQUIRE(field.hasMoveTarget());
  field.setInput({});
  for (int i = 0; i < 60 * 10 && field.hasMoveTarget(); ++i) {
    field.tick(Tick);
    CHECK_FALSE(field.mapChangePending());
  }
  CHECK_FALSE(field.hasMoveTarget());
  CHECK(glm::distance(field.player().position, target) <=
        field.rules().input.arriveDistance + 1.0F);
}

} // namespace dwe::game::field::testing
