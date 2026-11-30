#include <dwe/game/battle/folder/formulas.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "folder_kit.hpp"

using namespace folder_test;

TEST_CASE("a folder hit does the ruleset's share of its formula's damage") {
  const BattleRules full = rulesOf(originalWith("damage_percent: 65", "damage_percent: 100"));
  std::vector<std::int32_t> amounts;
  for (const BattleRules* rules : {&full, &originalRules()}) {
    Battle battle = startBattle(folderDuel(evenStats(3000, 100), evenStats(3000, 100)), 5, *rules);
    REQUIRE(battle.setStance(Stance::Hold));
    REQUIRE(battle.order(1, 1));
    const BattleEvents events = runFrames(battle, 400);
    const std::vector<BattleEvent> hits = eventsOf(events, EventKind::AttackHit, FighterId{1});
    REQUIRE_FALSE(hits.empty());
    amounts.push_back(hits.front().amount);
  }
  CHECK(amounts[1] == amounts[0] * 65 / 100);
}

TEST_CASE("the guard stance covers every hit, and the bar breaks the defense") {
  Battle battle = startBattle(folderDuel(evenStats(2000, 40), evenStats(2000, 300)), 7);
  REQUIRE(battle.setStance(Stance::Guard));
  const BattleEvents events = runFrames(battle, 2000);
  CHECK(eventsOf(events, EventKind::AttackHit, PartnerId).size() <=
        eventsOf(events, EventKind::DefenseBroken, PartnerId).size() * 8);
  CHECK_FALSE(eventsOf(events, EventKind::AttackBlocked, PartnerId).empty());
  CHECK_FALSE(eventsOf(events, EventKind::DefenseBroken, PartnerId).empty());
}

TEST_CASE("a folder partner under attack keeps the foe it was told to face") {
  BattleSetup setup = folderDuel(evenStats(2000, 100), evenStats(2000, 400));
  setup.enemies.push_back(fighterWith("foe2", evenStats(2000, 100), {""}, {.x = 2000, .z = 0}));
  Battle battle = startBattle(std::move(setup), 3);
  REQUIRE(battle.command(Command::Change));
  REQUIRE(battle.state().fighters[PartnerId].target == FighterId{2});
  bool hit = false;
  for (int frame = 0; frame < 600 && !battle.finished(); ++frame) {
    for (const BattleEvent& event : battle.step()) {
      hit = hit || (event.kind == EventKind::AttackHit && event.fighter == PartnerId);
    }
    CHECK(battle.state().fighters[PartnerId].target == FighterId{2});
  }
  CHECK(hit);
}
