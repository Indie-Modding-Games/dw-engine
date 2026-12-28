#include <Field.hpp>
#include <FieldGrid.hpp>
#include <FieldScriptWarps.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("a reload of the field's data brings new script map changes and rules") {
  MapDocument house = roomMap("house");
  constexpr std::uint8_t ScriptStep = 51;
  fill(house, {.column = 40, .row = 50}, {.column = 59, .row = 51}, ScriptStep);
  scene::World world;
  Field field{world, originalRules(), {.warps = {}, .facts = triggersSet({})}};
  field.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK_FALSE(field.triggers().warpsOn(ScriptStep));

  FieldRules rules = originalRules();
  rules.transition.fadeInFrames += 3;
  field.reloadData(rules, {houseDoor()});
  CHECK(field.triggers().warpsOn(ScriptStep));
  CHECK(field.rules().transition.fadeInFrames == originalRules().transition.fadeInFrames + 3);

  field.reloadData(originalRules(), {});
  CHECK_FALSE(field.triggers().warpsOn(ScriptStep));
}

TEST_CASE("a way out leads somewhere only while the story and the filter leave it open") {
  constexpr std::uint8_t Door = 112;
  constexpr std::uint8_t ScriptStep = 51;
  constexpr std::uint8_t ExitWithoutMap = 113;
  MapDocument house = roomMap("house");
  house.warps[2].targetMapId = "town";
  scene::World world;
  Field open{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({})}};
  open.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK(triggerTargetOf(open, Door) == "town");
  CHECK(triggerTargetOf(open, ScriptStep) == "town");
  CHECK_FALSE(triggerTargetOf(open, ExitWithoutMap).has_value());
  CHECK_FALSE(triggerTargetOf(open, 0).has_value());

  scene::World shutWorld;
  Field shut{shutWorld, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({203})}};
  shut.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK(triggerTargetOf(shut, Door) == "town");
  CHECK_FALSE(triggerTargetOf(shut, ScriptStep).has_value());

  shut.triggers().exits().setFilter(
      [](std::string_view, std::string_view to) { return to != "town"; });
  CHECK_FALSE(triggerTargetOf(shut, Door).has_value());
}

TEST_CASE("a walk to a door keeps off the cells whose script changes the map") {
  MapDocument house = roomMap("house");
  constexpr std::uint8_t Door = 112;
  constexpr std::uint8_t ScriptStep = 51;
  constexpr std::uint8_t ExitWithoutMap = 113;
  // A band of script step cells across the room between the player and the door, open at both ends.
  fill(house, {.column = 40, .row = 50}, {.column = 59, .row = 51}, ScriptStep);
  fill(house, {.column = 49, .row = 35}, {.column = 51, .row = 36}, Door);
  fill(house, {.column = 35, .row = 60}, {.column = 36, .row = 61}, ExitWithoutMap);
  house.warps[2].targetMapId = "town";
  house.warps[2].targetExit = 0;
  scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({})}};
  field.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK(field.triggers().warpsOn(Door));
  CHECK(field.triggers().warpsOn(ScriptStep));
  CHECK_FALSE(field.triggers().warpsOn(ExitWithoutMap));
  CHECK_FALSE(field.triggers().warpsOn(0));

  // The autotest's walk_to plans like this: every cell that changes the map now is out, but the
  // goal's.
  std::vector<CollisionCell> goals;
  for (std::int32_t column = 49; column <= 51; ++column) {
    for (std::int32_t row = 35; row <= 36; ++row) {
      goals.push_back({.column = column, .row = row});
    }
  }
  const MapCollision& collision = field.terrain().collision();
  const std::vector<glm::vec3> path =
      findPath(collision, field.actors().host().state().position, goals,
               field.rules().player.radius, [&](CollisionCell cell) {
                 const std::int32_t value = collision.trigger(cell).value_or(0);
                 return !field.triggers().warpsOn(value) || value == std::int32_t{Door};
               });
  REQUIRE_FALSE(path.empty());
  CHECK(collision.trigger(assets::collisionCellAt(path.back())) == Door);
  constexpr float SampleStep = 10.0F;
  glm::vec3 from = field.actors().host().state().position;
  for (const glm::vec3& to : path) {
    const auto samples = static_cast<int>(std::ceil(glm::distance(from, to) / SampleStep));
    for (int i = 0; i <= samples; ++i) {
      const float along = samples == 0 ? 0.0F : static_cast<float>(i) / static_cast<float>(samples);
      CHECK(collision.trigger(assets::collisionCellAt(glm::mix(from, to, along))) != ScriptStep);
    }
    from = to;
  }

  // Once its triggers say the script does something else, the band is floor like any other.
  scene::World later;
  Field after{later, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({203})}};
  after.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK_FALSE(after.triggers().warpsOn(ScriptStep));
  CHECK(after.triggers().warpsOn(Door));
}

TEST_CASE(
    "a warp the field takes writes the triggers it sets, and the map's cells are decided again at once") {
  MapDocument house = roomMap("house");
  constexpr std::uint8_t OtherStep = 52;
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  fill(house, {.column = 20, .row = 20}, {.column = 21, .row = 21}, OtherStep);
  ScriptWarp door = houseDoor();
  door.setsFlags = {{.trigger = 203, .set = true}, {.trigger = 7, .set = false}};
  // Another cell of the house leads out only while 203 is clear, as the door does.
  ScriptWarp window = houseDoor();
  window.section = OtherStep;
  TestStory story{.set = {7}, .writes = {}};
  scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {door, window}, .facts = story.reader(), .writeTrigger = story.writer()}};
  field.enterMapAt(house, at(0.0F, 1200.0F));
  CHECK(field.triggers().warpsOn(OtherStep));
  const auto change = walkSouth(field, house);
  REQUIRE(change.has_value());
  CHECK(story.writes == std::vector<std::pair<std::int32_t, bool>>{{203, true}, {7, false}});
  // The walk out still sees the house: its cells follow the triggers the warp wrote.
  CHECK_FALSE(field.triggers().warpsOn(OtherStep));
}

TEST_CASE(
    "after a trigger written outside the field, refreshing decides the map's step cells again") {
  MapDocument house = houseWithDoor();
  TestStory story;
  scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = story.reader()}};
  field.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK(field.triggers().warpsOn(51));
  CHECK(std::ranges::equal(field.triggers().warps().stepExits(), std::array{51}));
  story.set.insert(203);
  field.triggers().warps().refresh();
  CHECK_FALSE(field.triggers().warpsOn(51));
  CHECK(field.triggers().warps().stepExits().empty());
  story.set.erase(203);
  field.triggers().warps().refresh();
  CHECK(field.triggers().warpsOn(51));
  CHECK(std::ranges::equal(field.triggers().warps().stepExits(), std::array{51}));
}

TEST_CASE("a script's warp the field takes keeps the arrival section its warp_to runs") {
  // As the snowfield bands' warp into the house (script 203: warp_to screen 137, exit 1, section
  // 51): the house's scene is that arrival section, and it is what cures the partner and sets the
  // trigger that ends the event.
  constexpr std::int32_t Arrival = 51;
  ScriptWarp door = houseDoor();
  door.arrivalSection = Arrival;
  MapDocument house = houseWithDoor();

  scene::World world;
  Field field{world, originalRules(), {.warps = {door}, .facts = triggersSet({})}};
  const auto vanilla = walkSouth(field, house);
  REQUIRE(vanilla.has_value());
  CHECK(vanilla->map == "town");
  CHECK(vanilla->arrivalSection == Arrival);

  // Free exploration, the place the story keeps closed chosen: the same arrival.
  scene::World explored;
  Field explorer{
      explored, originalRules(), {.warps = {door}, .facts = triggersSet({203}), .explore = true}};
  CHECK_FALSE(walkSouth(explorer, house).has_value());
  REQUIRE(explorer.triggers().exploration().choice().has_value());
  explorer.triggers().exploration().choose(0);
  const auto chosen = tickToChange(explorer);
  REQUIRE(chosen.has_value());
  CHECK(chosen->arrivalSection == Arrival);

  // A warp_to with no arrival section (0xFF) has none.
  scene::World plain;
  Field exits{plain, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({})}};
  const auto none = walkSouth(exits, house);
  REQUIRE(none.has_value());
  CHECK_FALSE(none->arrivalSection.has_value());
}

} // namespace dwe::game::field::testing
