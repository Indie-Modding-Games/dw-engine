#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <BattleBoostedMoves.hpp>
#include <PartnerMoves.hpp>

#include <doctest/doctest.h>

#include <format>
#include <ostream>
#include <string>
#include <string_view>

#include "BattleAdapterRig.hpp"

using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::battle_rig::Adapters;
using dwe::session::testing::battle_rig::duelWithFoe;
using dwe::session::testing::battle_rig::sessionWithBattle;

namespace {

// A ruleset whose boosted techniques give the made-up partner `move` and the foe its punch.
TestPacks boostedPacks(std::string_view move) {
  return TestPacks{
      {"rules/boosted/ruleset.yaml",
       "id: boosted\nname: boosted\nversion: 0.1.0\ndescription: test\nextends: original\n"
       "sections:\n  - boosted_moves\n"},
      {"rules/boosted/boosted_moves.yaml",
       std::format("power_percent: 125\nmp_cost_percent: 75\nspecies:\n  agum: {}\n  foe: punch\n",
                   move)}};
}

} // namespace

TEST_CASE("the partner fights with its boosted technique once it knows it and the option is on") {
  const TestPacks packs = boostedPacks("punch");
  Adapters adapters;
  auto session = sessionWithBattle(packs, adapters, nullptr, "boosted");
  CHECK(adapters.battle->tables().forms().boostedMoveOf("agum") == "punch");
  CHECK_FALSE(adapters.battle->tables().forms().boostedMoveOf("nobody"));

  // The option starts off: no boost.
  auto off = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(off.has_value(), errorOf(off));
  CHECK_FALSE(off->moveVariants.contains("punch"));

  adapters.battle->fighters().setBoostedMoves(true);
  auto on = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(on.has_value(), errorOf(on));
  const auto variant = on->moveVariants.find("punch");
  REQUIRE(variant != on->moveVariants.end());
  const auto& catalog = adapters.battle->tables().catalog();
  CHECK(catalog.at(variant->second).boosted);
  CHECK(catalog.at(variant->second).power == 37);
  CHECK(catalog.at(variant->second).mpCost == 12);

  // Enemies never fight with it, even a species with a pick.
  auto battle = adapters.battle->start(*session, duelWithFoe());
  REQUIRE_MESSAGE(battle.has_value(), errorOf(battle));
  CHECK(battle->state().partner().moves.at(0) == variant->second);
  CHECK(battle->state().fighters.at(1).moves.at(0) == catalog.find("punch"));

  adapters.battle->fighters().setBoostedMoves(false);
  auto offAgain = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(offAgain.has_value(), errorOf(offAgain));
  CHECK_FALSE(offAgain->moveVariants.contains("punch"));
}

TEST_CASE("a boosted technique the partner has not learned stays the table's") {
  const TestPacks packs = boostedPacks("shot");
  Adapters adapters;
  auto session = sessionWithBattle(packs, adapters, nullptr, "boosted");
  adapters.battle->fighters().setBoostedMoves(true);
  REQUIRE_FALSE(dwe::session::knows(adapters.battle->moveBook().moves(), "shot"));
  auto fighter = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(fighter.has_value(), errorOf(fighter));
  CHECK_FALSE(fighter->moveVariants.contains("shot"));
}

TEST_CASE("a boosted pick the species cannot learn is left out") {
  // The made-up partner's finisher, and a move that is not in the table.
  for (const std::string_view move : {"big_finish", "no_such_move"}) {
    CAPTURE(move);
    const TestPacks packs = boostedPacks(move);
    Adapters adapters;
    auto session = sessionWithBattle(packs, adapters, nullptr, "boosted");
    CHECK_FALSE(adapters.battle->tables().forms().boostedMoveOf("agum"));
    CHECK(adapters.battle->tables().forms().boostedMoveOf("foe") == "punch");
  }
}

TEST_CASE("the game pack's boosted techniques: power +25% and MP cost -25%") {
  const TestPacks packs;
  Adapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  const dwe::ruleset::Section* section =
      session->rules().store().current().section(dwe::game::battle::BoostedMovesSection);
  REQUIRE(section != nullptr);
  const auto rules = dwe::game::battle::readBoostedMoveRules(*section);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  CHECK(rules->powerPercent == 125);
  CHECK(rules->mpCostPercent == 75);
  CHECK(rules->species.size() >= 100);
  CHECK(rules->species.at("agum") == "spit_fire");
}
