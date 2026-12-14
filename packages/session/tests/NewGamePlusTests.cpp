#include <CardTable.hpp>
#include <CoreYaml.hpp>
#include <InventoryCards.hpp>
#include <NewGamePlus.hpp>
#include <Ruleset.hpp>
#include <SaveFile.hpp>
#include <SessionRules.hpp>
#include <SessionSaveSections.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using dwe::session::keptCarry;
using dwe::session::mergedLearned;
using dwe::session::savedCleared;

namespace {

dwe::game::save::SaveFile saveWithField(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node.has_value());
  dwe::game::save::SaveFile file;
  file.sections[std::string{dwe::session::sections::FieldName}].state = std::move(*node);
  return file;
}

dwe::core::Result<dwe::session::NewGameRules> newGameRules(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node.has_value());
  return dwe::session::readNewGameRules(dwe::ruleset::Section{.name = "new_game",
                                                              .owner = "test",
                                                              .file = "new_game.yaml",
                                                              .node = std::move(*node),
                                                              .patched = false});
}

} // namespace

TEST_CASE("only a save written after the ending can start a New Game+") {
  CHECK(savedCleared(saveWithField("map: start\ncleared: true\n")));
  CHECK(savedCleared(saveWithField("cleared: true\n")));
  CHECK_FALSE(savedCleared(saveWithField("map: start\n")));
  CHECK_FALSE(savedCleared(dwe::game::save::SaveFile{}));
}

TEST_CASE("the carried techniques join the new partner's, sorted, without repeats") {
  const std::vector<std::string> kept{"fire", "claw"};
  const std::vector<std::string> carried{"ice", "fire", "beam"};
  CHECK(mergedLearned(kept, carried) == std::vector<std::string>{"beam", "claw", "fire", "ice"});
  CHECK(mergedLearned({}, {}).empty());
}

TEST_CASE("a ruleset's plus_keeps picks what a New Game+ carries; the rest starts new") {
  constexpr std::string_view Base =
      "partner: a\nstats: {hp: 1, mp: 0, offense: 0, defense: 0, speed: 0, brain: 0}\n"
      "tamer_level: 0\n";
  const auto all = newGameRules(Base);
  REQUIRE(all.has_value());
  CHECK(all->plusKeeps.chart);
  CHECK(all->plusKeeps.tamerLevel);

  const auto some = newGameRules(std::string{Base} + "plus_keeps: [chart, cards]\n");
  REQUIRE(some.has_value());
  CHECK_FALSE(newGameRules(std::string{Base} + "plus_keeps: [bits]\n").has_value());

  dwe::session::NewGamePlusCarry carry;
  carry.raised = {3, 7};
  carry.medals = {1};
  carry.cards.emplace(
      dwe::game::inventory::CardRules{
          .maxCopies = 1, .firstListed = 1, .lastListed = 1, .pack = {}, .lines = {}},
      dwe::assets::CardTable{.prices = {}, .cards = {}});
  carry.learned = {"fire"};
  carry.tamerLevel = 5;
  carry.look = {{"shirt", "test_red_shirt"}};
  const auto kept = keptCarry(carry, some->plusKeeps);
  CHECK(kept.raised == carry.raised);
  CHECK(kept.cards.has_value());
  CHECK(kept.medals.empty());
  CHECK(kept.learned.empty());
  CHECK(kept.tamerLevel == 0);
  CHECK(kept.look.empty());
  CHECK(keptCarry(carry, all->plusKeeps).look == carry.look);
  CHECK(keptCarry(carry, all->plusKeeps).learned == carry.learned);
}
