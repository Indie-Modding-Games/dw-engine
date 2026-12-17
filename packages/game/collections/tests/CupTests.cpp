#include <CollectionsCup.hpp>
#include <CollectionsCupList.hpp>

#include <doctest/doctest.h>

#include <set>
#include <string>
#include <vector>

namespace {

using dwe::game::collections::admits;
using dwe::game::collections::CupDefinition;
using dwe::game::collections::CupFilter;
using dwe::game::collections::CupGame;
using dwe::game::collections::CupListFacts;
using dwe::game::collections::CurlingMode;
using dwe::game::collections::listCups;
using dwe::game::collections::parseCupDefinitions;

constexpr std::string_view CupTable = R"(
tournaments:
  - { id: grade_d, index: 0, name: Grade D, grade: D }
  - id: test_pack:fire_cup
    index: 24
    name: test_pack.fire_cup
    grade: F
    entry: { stages: [rookie, champion], attributes: [vaccine], specialties: [fire] }
    days: [1, 2]
    banner: ui/test_pack/banners/fire
  - id: test_pack:rink_cup
    index: 25
    name: test_pack.rink_cup
    grade: C
    days: every
    game: curling
    curling: { mode: free_for_all, teams: 4, rivals: [penguin] }
schedule: []
)";

std::vector<CupDefinition> cupTable() {
  auto node = dwe::core::parseYaml(CupTable);
  REQUIRE(node);
  auto parsed = parseCupDefinitions(*node, {"test_pack:fire_cup", "test_pack:rink_cup"}, 30);
  REQUIRE_MESSAGE(parsed, (parsed ? std::string{} : parsed.error().message));
  return *parsed;
}

} // namespace

TEST_CASE("a pack's cup reads its entry rules, days, banner and curling match") {
  const auto table = cupTable();
  REQUIRE(table.size() == 3);
  CHECK_FALSE(table[0].added);
  CHECK_FALSE(table[0].entry);
  const CupDefinition& fire = table[1];
  CHECK(fire.added);
  REQUIRE(fire.entry);
  CHECK(fire.entry->stages == std::vector<std::int32_t>{3, 4});
  CHECK(fire.entry->attributes == std::vector<std::int32_t>{2});
  CHECK(fire.days == std::vector<std::int32_t>{1, 2});
  CHECK(fire.banner == "ui/test_pack/banners/fire");
  const CupDefinition& rink = table[2];
  CHECK(rink.game == CupGame::Curling);
  CHECK(rink.days.size() == 30);
  REQUIRE(rink.curling);
  CHECK(rink.curling->mode == CurlingMode::FreeForAll);
  CHECK(rink.curling->teams == 4);
}

TEST_CASE("entry rules admit only the partners every list names") {
  const auto table = cupTable();
  const auto& rules = *table[1].entry;
  CHECK(admits(rules, {.species = "agumon", .stage = 3, .attribute = 2, .specialty = 0}));
  CHECK_FALSE(admits(rules, {.species = "agumon", .stage = 5, .attribute = 2, .specialty = 0}));
  CHECK_FALSE(admits(rules, {.species = "agumon", .stage = 3, .attribute = 3, .specialty = 0}));
  CHECK_FALSE(admits(rules, {.species = "agumon", .stage = 3, .attribute = 2, .specialty = {}}));
}

TEST_CASE("bad cup data is an error") {
  for (
      const std::string_view yaml :
      {"tournaments: [{ id: a, index: 0, name: A, grade: A, entry: { stages: [giant] } }]",
       "tournaments: [{ id: a, index: 0, name: A, grade: A, days: [30] }]",
       "tournaments: [{ id: a, index: 0, name: A, grade: A, curling: { mode: solo } }]",
       "tournaments: [{ id: a, index: 0, name: A, grade: A, curling: { mode: singles, teams: 5 } }]"}) {
    auto node = dwe::core::parseYaml(yaml);
    REQUIRE(node);
    CHECK_FALSE(parseCupDefinitions(*node, {}, 30));
  }
}

TEST_CASE("the cup list marks today, tomorrow and won, and filters") {
  const auto table = cupTable();
  const std::vector<std::vector<std::int32_t>> schedule{{0}, {}, {}};
  CupListFacts facts{.cycleDay = 0,
                     .cycleDays = 30,
                     .schedule = schedule,
                     .won = [](const CupDefinition& cup) { return cup.id == "grade_d"; },
                     .admits = [](const CupDefinition& cup) { return !cup.added; }};
  const auto all = listCups(table, facts, CupFilter::All);
  REQUIRE(all.size() == 3);
  CHECK(all[0].today);
  CHECK(all[0].won);
  CHECK(all[0].admitsPartner);
  CHECK_FALSE(all[1].today);
  CHECK(all[1].tomorrow);
  CHECK(all[2].today);
  CHECK(listCups(table, facts, CupFilter::Today).size() == 2);
  CHECK(listCups(table, facts, CupFilter::NotWon).size() == 2);
  CHECK(listCups(table, facts, CupFilter::Added).size() == 2);
  CHECK(listCups(table, facts, CupFilter::Curling).size() == 1);
  facts.cycleDay = 29;
  CHECK(listCups(table, facts, CupFilter::All)[0].tomorrow);
}
