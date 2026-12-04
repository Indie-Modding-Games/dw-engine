#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/script_warps.hpp>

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

TEST_CASE("free exploration opens a cell the story keeps closed, and logs it") {
  const LogLines logged;
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  dwe::scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {houseDoor()}, .facts = triggersSet({203}), .explore = true}};
  // A step cell: the player is asked first, and the place chosen is taken.
  CHECK_FALSE(walkSouth(field, house).has_value());
  REQUIRE(field.destinationChoice().has_value());
  field.chooseDestination(0);
  const auto change = tickToChange(field);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "town");
  CHECK(logged.contains("free exploration opens"));

  // A place without data is not offered.
  dwe::scene::World filtered;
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
  dwe::scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {houseDoor()}, .facts = triggersSet({203}), .explore = true}};
  CHECK_FALSE(walkSouth(field, snowfield).has_value());
  const auto& found = field.destinationChoice();
  if (!found) {
    FAIL("no destination choice");
    return;
  }
  REQUIRE(found->places.size() == 1);
  CHECK(found->places.front().map == "town");
  CHECK_FALSE(found->vanilla.has_value());

  // Staying: the walk goes on south past the band, with no warp and no second question.
  field.chooseDestination(std::nullopt);
  field.setInput({.stick = {0.0F, -1.0F}});
  std::optional<MapChange> change;
  for (int i = 0; i < 120 && !change && !field.destinationChoice(); ++i) {
    field.tick(Tick);
    change = field.takeMapChange();
  }
  CHECK_FALSE(change.has_value());
  CHECK_FALSE(field.destinationChoice().has_value());
  CHECK(dwe::assets::originalCellAt(field.player().position).row > BandRow);

  // Back north over the band and south over it again: no second question, no warp.
  const auto rowNow = [&field] { return dwe::assets::originalCellAt(field.player().position).row; };
  const auto walkUntil = [&](float stick, const auto& there) {
    field.setInput({.stick = {0.0F, stick}});
    for (int i = 0; i < 300 && !there() && !change && !field.destinationChoice(); ++i) {
      field.tick(Tick);
      change = field.takeMapChange();
    }
  };
  walkUntil(1.0F, [&] { return rowNow() < BandRow - 1; });
  CHECK(rowNow() < BandRow);
  walkUntil(-1.0F, [&] { return rowNow() > BandRow + 1; });
  CHECK(rowNow() > BandRow);
  CHECK_FALSE(change.has_value());
  CHECK_FALSE(field.destinationChoice().has_value());

  // On the map again (a map change in between), the band asks again.
  CHECK_FALSE(walkSouth(field, snowfield).has_value());
  CHECK(field.destinationChoice().has_value());
}

TEST_CASE(
    "free exploration lets the player choose among a cell's places, starting on the story's, or stay") {
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  TestStory story;
  dwe::scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {castleDoor(), houseDoor()},
               .facts = story.reader(),
               .writeTrigger = story.writer(),
               .explore = true}};
  CHECK_FALSE(walkSouth(field, house).has_value());
  const auto& found = field.destinationChoice();
  if (!found) {
    FAIL("no destination choice");
    return;
  }
  const auto& choice = *found;
  CHECK(choice.map == "house");
  CHECK(choice.cell == 51);
  REQUIRE(choice.places.size() == 2);
  CHECK(choice.places[0].map == "castle");
  CHECK(choice.places[1].map == "town");
  CHECK(choice.vanilla == std::optional<std::size_t>{1});

  // Staying: the player is on the cell, which does not fire again until stepped onto.
  field.chooseDestination(std::nullopt);
  CHECK_FALSE(field.destinationChoice().has_value());
  field.setInput({});
  CHECK_FALSE(tickToChange(field).has_value());
  CHECK_FALSE(field.destinationChoice().has_value());

  // Choosing the castle takes it and writes its triggers.
  CHECK_FALSE(walkSouth(field, house).has_value());
  REQUIRE(field.destinationChoice().has_value());
  field.chooseDestination(7);
  REQUIRE(field.destinationChoice().has_value());
  field.chooseDestination(0);
  CHECK_FALSE(field.destinationChoice().has_value());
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
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  dwe::scene::World world;
  Field field{world, originalRules(), {.warps = {houseDoor()}, .facts = triggersSet({203})}};
  field.enterMapAt(house, at(0.0F, 1000.0F));
  CHECK_FALSE(field.explores());
  CHECK_FALSE(field.warpsOn(51));
  field.setExplore(true);
  CHECK(field.warpsOn(51));
  field.setExplore(false);
  CHECK_FALSE(field.warpsOn(51));
  CHECK_FALSE(walkSouth(field, house).has_value());
}

TEST_CASE("free exploration takes the story's place by the original's warp, with its triggers") {
  using dwe::game::field::GuardBranch;
  using dwe::game::field::GuardTest;
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  // Two paths to the town: the first, which the chooser shows, behind trigger 7, which is clear;
  // the second the original takes.
  dwe::game::field::ScriptWarp blocked = houseDoor();
  blocked.guard.terms = {
      GuardBranch{.tests = {GuardTest{.test = "trigger", .trigger = 7}}, .holds = true}};
  blocked.setsFlags = {{.trigger = 11, .set = true}};
  dwe::game::field::ScriptWarp original = houseDoor();
  original.setsFlags = {{.trigger = 12, .set = true}};
  TestStory story;
  dwe::scene::World world;
  Field field{world,
              originalRules(),
              {.warps = {castleDoor(), blocked, original},
               .facts = story.reader(),
               .writeTrigger = story.writer(),
               .explore = true}};
  CHECK_FALSE(walkSouth(field, house).has_value());
  const auto& found = field.destinationChoice();
  if (!found) {
    FAIL("no destination choice");
    return;
  }
  REQUIRE(found->places.size() == 2);
  CHECK(found->vanilla == std::optional<std::size_t>{1});
  field.chooseDestination(1);
  const auto change = tickToChange(field);
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(change->map == "town");
  CHECK(story.writes == std::vector<std::pair<std::int32_t, bool>>{{12, true}});
}

} // namespace dwe::game::field::testing
