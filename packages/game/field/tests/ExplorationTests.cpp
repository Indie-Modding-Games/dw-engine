#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldScriptWarps.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

// Free exploration over the warps, the story's triggers read and written live.
ScriptWarpSetup exploring(TestStory& story, std::vector<ScriptWarp> warps) {
  return {.warps = std::move(warps),
          .facts = story.reader(),
          .writeTrigger = story.writer(),
          .explore = true};
}

// Walks south onto the map's door, which must ask where to go instead of warping, and gives the
// question.
DestinationChoice askedWalkingSouth(Field& field, const MapDocument& map) {
  CHECK_FALSE(walkSouth(field, map).has_value());
  const auto& found = field.triggers().exploration().choice();
  if (!found) {
    FAIL("no destination choice");
  }
  return found.value();
}

} // namespace

TEST_CASE("free exploration opens a cell the story keeps closed, and logs it") {
  const LogLines logged;
  MapDocument house = houseWithDoor();
  scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {houseDoor()}, .facts = triggersSet({203}), .explore = true}};
  // A step cell: the player is asked first, and the place chosen is taken.
  CHECK_FALSE(walkSouth(field, house).has_value());
  REQUIRE(field.triggers().exploration().choice().has_value());
  field.triggers().exploration().choose(0);
  const auto change = tickToChange(field);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "town");
  CHECK(logged.contains("free exploration opens"));

  // A place without data is not offered.
  scene::World filtered;
  Field noTown{filtered,
               originalRules(),
               {.warps = {houseDoor()},
                .facts = triggersSet({203}),
                .explore = true,
                .hasMap = [](std::string_view map) { return map != "town"; }}};
  CHECK_FALSE(walkSouth(noTown, house).has_value());
}

TEST_CASE("free exploration asks on a closed step band once a map: staying walks on past it, back "
          "and forth") {
  // As the snowfield maps' blizzard bands (script 90 section 0x33): a row of step cells across the
  // whole map whose one place, the house, the story keeps closed.
  constexpr std::int32_t BandRow = 64;
  MapDocument snowfield = roomMap("house");
  fill(snowfield, {.column = 30, .row = BandRow}, {.column = 69, .row = BandRow}, 51);
  scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {houseDoor()}, .facts = triggersSet({203}), .explore = true}};
  const DestinationChoice found = askedWalkingSouth(field, snowfield);
  REQUIRE(found.places.size() == 1);
  CHECK(found.places.front().map == "town");
  CHECK_FALSE(found.vanilla.has_value());

  // Staying: the walk goes on south past the band, with no warp and no second question.
  field.triggers().exploration().choose(std::nullopt);
  field.actors().host().setInput({.stick = {0.0F, -1.0F}});
  std::optional<MapChange> change;
  for (int i = 0; i < 120 && !change && !field.triggers().exploration().choice(); ++i) {
    field.tick(Tick);
    change = field.transition().takeMapChange();
  }
  CHECK_FALSE(change.has_value());
  CHECK_FALSE(field.triggers().exploration().choice().has_value());
  CHECK(assets::originalCellAt(field.actors().host().state().position).row > BandRow);

  // Back north over the band and south over it again: no second question, no warp.
  const auto rowNow = [&field] {
    return assets::originalCellAt(field.actors().host().state().position).row;
  };
  const auto walkUntil = [&](float stick, const auto& there) {
    field.actors().host().setInput({.stick = {0.0F, stick}});
    for (int i = 0; i < 300 && !there() && !change && !field.triggers().exploration().choice();
         ++i) {
      field.tick(Tick);
      change = field.transition().takeMapChange();
    }
  };
  walkUntil(1.0F, [&] { return rowNow() < BandRow - 1; });
  CHECK(rowNow() < BandRow);
  walkUntil(-1.0F, [&] { return rowNow() > BandRow + 1; });
  CHECK(rowNow() > BandRow);
  CHECK_FALSE(change.has_value());
  CHECK_FALSE(field.triggers().exploration().choice().has_value());

  // On the map again (a map change in between), the band asks again.
  CHECK_FALSE(walkSouth(field, snowfield).has_value());
  CHECK(field.triggers().exploration().choice().has_value());
}

TEST_CASE(
    "free exploration lets the player choose among a cell's places, starting on the story's, or stay") {
  MapDocument house = houseWithDoor();
  TestStory story;
  scene::World world;
  Field field{world, originalRules(), exploring(story, {castleDoor(), houseDoor()})};
  const DestinationChoice choice = askedWalkingSouth(field, house);
  CHECK(choice.map == "house");
  CHECK(choice.cell == 51);
  REQUIRE(choice.places.size() == 2);
  CHECK(choice.places[0].map == "castle");
  CHECK(choice.places[1].map == "town");
  CHECK(choice.vanilla == std::optional<std::size_t>{1});

  // Staying: the player is on the cell, which does not fire again until stepped onto.
  field.triggers().exploration().choose(std::nullopt);
  CHECK_FALSE(field.triggers().exploration().choice().has_value());
  field.actors().host().setInput({});
  CHECK_FALSE(tickToChange(field).has_value());
  CHECK_FALSE(field.triggers().exploration().choice().has_value());

  // Choosing the castle takes it and writes its triggers.
  CHECK_FALSE(walkSouth(field, house).has_value());
  REQUIRE(field.triggers().exploration().choice().has_value());
  field.triggers().exploration().choose(7);
  REQUIRE(field.triggers().exploration().choice().has_value());
  field.triggers().exploration().choose(0);
  CHECK_FALSE(field.triggers().exploration().choice().has_value());
  const auto change = tickToChange(field);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "castle");
  CHECK(change->exit == 1);
  CHECK(story.writes == std::vector<std::pair<std::int32_t, bool>>{{9, true}});
}

TEST_CASE(
    "free exploration turns on and off while playing, and the story's conditions decide again") {
  MapDocument house = houseWithDoor();
  scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({203})}};
  field.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK_FALSE(field.triggers().exploration().explores());
  CHECK_FALSE(field.triggers().warpsOn(51));
  field.triggers().exploration().setExplore(true);
  CHECK(field.triggers().warpsOn(51));
  field.triggers().exploration().setExplore(false);
  CHECK_FALSE(field.triggers().warpsOn(51));
  CHECK_FALSE(walkSouth(field, house).has_value());
}

TEST_CASE("free exploration takes the story's place by the original's warp, with its triggers") {
  MapDocument house = houseWithDoor();
  // Two paths to the town: the first, which the chooser shows, behind trigger 7, which is clear;
  // the second the original takes.
  ScriptWarp blocked = houseDoor();
  blocked.guard.terms = {
      GuardBranch{.tests = {GuardTest{.test = "trigger", .trigger = 7}}, .holds = true}};
  blocked.setsFlags = {{.trigger = 11, .set = true}};
  ScriptWarp original = houseDoor();
  original.setsFlags = {{.trigger = 12, .set = true}};
  TestStory story;
  scene::World world;
  Field field{world, originalRules(), exploring(story, {castleDoor(), blocked, original})};
  const DestinationChoice found = askedWalkingSouth(field, house);
  REQUIRE(found.places.size() == 2);
  CHECK(found.vanilla == std::optional<std::size_t>{1});
  field.triggers().exploration().choose(1);
  const auto change = tickToChange(field);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "town");
  CHECK(story.writes == std::vector<std::pair<std::int32_t, bool>>{{12, true}});
}

} // namespace dwe::game::field::testing
