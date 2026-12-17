#include <CollectionsCup.hpp>
#include <CollectionsCupEntry.hpp>
#include <CoreYaml.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace {

using dwe::game::collections::CupDefinition;
using dwe::game::collections::CupEntryFacts;
using dwe::game::collections::CupRefusal;
using dwe::game::collections::entryRefusal;
using dwe::game::collections::refusalKey;
using dwe::game::collections::strengthCupOf;

constexpr std::string_view EntryTable = R"(
tournaments:
  - { index: 0, id: grade_d, grade: D, name: Grade D }
  - { index: 1, id: grade_c, grade: C, name: Grade C }
  - id: test_pack:fire_cup
    index: 24
    name: Fire
    grade: C
    entry: { stages: [rookie], specialties: [fire] }
    days: [1, 2]
  - { id: test_pack:open_cup, index: 25, name: Open, grade: S, days: every }
  - { id: test_pack:rink_cup, index: 26, name: Rink, grade: B, days: every, game: curling }
)";

std::vector<CupDefinition> entryCups() {
  auto node = dwe::core::parseYaml(EntryTable);
  REQUIRE(node);
  auto parsed = dwe::game::collections::parseCupDefinitions(
      *node, {"test_pack:fire_cup", "test_pack:open_cup", "test_pack:rink_cup"}, 30);
  REQUIRE_MESSAGE(parsed, (parsed ? std::string{} : parsed.error().message));
  return *parsed;
}

} // namespace

TEST_CASE("the counter takes a pack's cup only on its days and for a partner its rules admit") {
  const auto table = entryCups();
  const CupDefinition& fire = table[2];
  CupEntryFacts facts{.cycleDay = 1,
                      .schedule = {},
                      .partner =
                          dwe::game::collections::CupEntrant{
                              .species = "agumon", .stage = 3, .attribute = 2, .specialty = 0},
                      .rink = false};
  CHECK(entryRefusal(fire, facts) == CupRefusal::None);
  CHECK(entryRefusal(table[0], facts) == CupRefusal::BaseCup);
  facts.cycleDay = 3;
  CHECK(entryRefusal(fire, facts) == CupRefusal::NotToday);
  facts.cycleDay = 2;
  facts.partner->stage = 4;
  CHECK(entryRefusal(fire, facts) == CupRefusal::NotAdmitted);
  CHECK(entryRefusal(table[3], facts) == CupRefusal::None);
  CHECK(entryRefusal(table[4], facts) == CupRefusal::NoRink);
  facts.rink = true;
  CHECK(entryRefusal(table[4], facts) == CupRefusal::None);
  facts.partner.reset();
  CHECK(entryRefusal(fire, facts) == CupRefusal::NoPartner);
  CHECK(refusalKey(CupRefusal::None).empty());
  CHECK(refusalKey(CupRefusal::NotAdmitted) == "collections.refuse.not_admitted");
}

TEST_CASE("a pack's cup is as strong as the first base cup of its grade, else the first base cup") {
  const auto table = entryCups();
  CHECK(strengthCupOf(table, table[2]) == 1);
  CHECK(strengthCupOf(table, table[3]) == 0);
  CHECK(strengthCupOf(table, table[1]) == 1);
}
