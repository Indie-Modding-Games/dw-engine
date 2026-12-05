#include <Field.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

// Lets go of the stick and walks to the clicked target, with no map change on the way.
void walkToTarget(Field& field, glm::vec3 target, int frames) {
  field.actors().host().setInput({});
  for (int i = 0; i < frames && field.actors().host().hasMoveTarget(); ++i) {
    field.tick(Tick);
    CHECK_FALSE(field.transition().mapChangePending());
  }
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  CHECK(glm::distance(field.actors().host().state().position, target) <=
        field.rules().input.arriveDistance + 1.0F);
}

} // namespace

TEST_CASE("click-to-move walks around walls to the target") {
  auto map = roomMap("room");
  fill(map, {.column = 50, .row = 30}, {.column = 50, .row = 65}, Blocked); // gap at z 1600 to 2000
  fill(map, {.column = 45, .row = 68}, {.column = 46, .row = 69},
       113); // an unrelated warp near the gap
  map.warps[3].targetMapId = "elsewhere";
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(-1000.0F, 0.0F));

  const glm::vec3 target{1000.0F, 0.0F, 0.0F};
  field.actors().host().setInput({.moveTarget = target});
  CHECK(field.actors().host().hasMoveTarget());
  CHECK_FALSE(field.actors().host().path().empty());
  walkToTarget(field, target, 60 * 20);
  run(field, 0.2F);
  CHECK(field.actors().host().state().motion == Motion::Idle);

  // A click on a wall goes to the nearest free cell; the stick cancels a target.
  field.actors().host().setInput({.moveTarget = glm::vec3{50.0F, 0.0F, 0.0F}});
  CHECK(field.actors().host().hasMoveTarget());
  field.actors().host().setInput({.stick = {0.0F, 1.0F}});
  field.tick(Tick);
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  // A click that cannot be reached does nothing.
  fill(map, {.column = 50, .row = 66}, {.column = 50, .row = 69}, Blocked);
  field.enterMapAt(map, at(-1000.0F, 0.0F));
  field.actors().host().setInput({.moveTarget = target});
  CHECK_FALSE(field.actors().host().hasMoveTarget());
}

TEST_CASE("a click-to-move target never outlives a hold of the player") {
  auto map = roomMap("room");
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(-1000.0F, 0.0F));
  const glm::vec3 target{1000.0F, 0.0F, 0.0F};
  run(field, 0.5F); // past the entry's fade

  // A script (a talk) takes the player while he walks to a click: the target goes, and the player
  // stands still once the script lets go.
  field.actors().host().setInput({.moveTarget = target});
  REQUIRE(field.actors().host().hasMoveTarget());
  field.actors().host().setInput({});
  field.tick(Tick);
  CHECK(field.actors().timing().playerFree());
  field.stage().holds().holdForScript(true);
  field.tick(Tick);
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  CHECK_FALSE(field.actors().timing().playerFree());
  // A click while held (the one that closes a textbox) is no walk order either.
  field.actors().host().setInput({.moveTarget = target});
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  field.stage().holds().holdForScript(false);
  field.actors().host().setInput({});
  const glm::vec3 released = field.actors().host().state().position;
  run(field, 1.0F);
  CHECK(glm::distance(field.actors().host().state().position, released) < 1.0F);

  // The same for a care scene (praise, feeding, the toilet) ...
  field.actors().host().setInput({.moveTarget = target});
  REQUIRE(field.actors().host().hasMoveTarget());
  field.stage().holds().holdForCare(true);
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  field.actors().host().setInput({.moveTarget = target});
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  field.stage().holds().holdForCare(false);

  // ... and for whatever runs instead of the field (a menu, a gym course, a battle), which drops
  // it.
  field.actors().host().setInput({.moveTarget = target});
  REQUIRE(field.actors().host().hasMoveTarget());
  field.actors().host().dropMoveTarget();
  CHECK_FALSE(field.actors().host().hasMoveTarget());
  CHECK(field.actors().host().path().empty());
}

TEST_CASE("a click on a warp walks onto it") {
  const MapDocument town = townWithExit();
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(-1000.0F, 1000.0F));
  field.actors().host().setInput(
      {.run = true, .moveTarget = assets::collisionCellCenter({.column = 51, .row = 40})});
  field.actors().host().setInput({.run = true});
  std::optional<MapChange> change = tickToChange(field, 60 * 10);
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
  scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({})}};
  field.enterMapAt(
      house, {.position = assets::collisionCellCenter({.column = 50, .row = 50}), .yaw = 0.0F});
  const glm::vec3 target = assets::collisionCellCenter({.column = 50, .row = 40});
  field.actors().host().setInput({.moveTarget = target});
  REQUIRE(field.actors().host().hasMoveTarget());
  walkToTarget(field, target, 60 * 10);
}

} // namespace dwe::game::field::testing
