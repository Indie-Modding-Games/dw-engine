#include <BattleBoostedMoves.hpp>
#include <BattleJoining.hpp>
#include <BattleSimulation.hpp>
#include <BattleTextKeys.hpp>
#include <HitParticles.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "../bench.hpp"
#include "../fixture.hpp"
#include "classic/classic.hpp"
#include "core/aftermath.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/usability.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/player/player.hpp"
#include "mechanics/status/status.hpp"

using namespace battle_test;

TEST_CASE("after a victory the partner learns a seen technique of its specials, with its pair") {
  BattleSetup setup = duel(evenStats(3000, 400), evenStats(200, 100), {"punch"}, {"dynamite_kick"});
  setup.partner.speciesMoves.at(0) = "dynamite_kick";
  Battle battle = startBattle(setup, 12);
  runToEnd(battle);
  REQUIRE(resultOf(battle).outcome == Outcome::Victory);
  CHECK(resultOf(battle).learnedMoves ==
        std::vector<std::string>{"dynamite_kick", "dynamite_kick_48"});
}

TEST_CASE("the stat gains follow the strongest enemy") {
  BattleSetup setup = duel(evenStats(400, 100), evenStats(40, 400));
  setup.enemies.front().hp = 1;
  Battle battle = startBattle(setup, 13);
  runToEnd(battle);
  REQUIRE(resultOf(battle).outcome == Outcome::Victory);
  // Offense 400 against 100, one enemy (factor 10): (1000 + 4000 - 1) / 1000 = 4.
  CHECK(resultOf(battle).statGains.at(static_cast<std::size_t>(StatIndex::Offense)) == 4);
}

TEST_CASE("a beaten partner on a map with no drops gets none") {
  BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  setup.enemies.front().dropItem = "meat";
  setup.enemies.front().dropChance = 100;
  Battle dropping = startBattle(setup, 6);
  runToEnd(dropping);
  const std::vector<Drop> dropped = resultOf(dropping).drops;
  REQUIRE(dropped.size() == 1);
  CHECK(dropped.front().item == "meat");
  CHECK(dropped.front().species == setup.enemies.front().species);
  CHECK(dropped.front().position == dropping.state().fighters[1].position);
  setup.map = "ogre11";
  Battle none = startBattle(setup, 6);
  runToEnd(none);
  CHECK(resultOf(none).drops.empty());
}

TEST_CASE("the injury roll comes only after a hit on the partner") {
  BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  setup.condition.tiredness = 300;
  Battle battle = startBattle(setup, 6);
  runToEnd(battle);
  REQUIRE(resultOf(battle).outcome == Outcome::Victory);
  CHECK(resultOf(battle).injured == resultOf(battle).counters.partnerHit);
}

TEST_CASE("a battle without flee that nobody can act in ends by the share of HP left") {
  const std::int64_t limit = originalRules().ending.stalemateSeconds * FramesPerSecond;
  const auto stalled = [limit](std::int32_t partnerHp) {
    BattleSetup setup = duel(evenStats(300, 100), evenStats(300, 100), {"punch"}, {""});
    setup.scripted = true;
    setup.partner.mp = 0;
    setup.partner.hp = partnerHp;
    setup.enemies.front().hp = 200;
    Battle battle = startBattle(setup, 3);
    runToEnd(battle, limit + 200);
    REQUIRE(battle.finished());
    CHECK(battle.state().frame >= limit);
    return resultOf(battle).outcome;
  };
  CHECK(stalled(300) == Outcome::Victory);
  CHECK(stalled(200) == Outcome::Victory);
  CHECK(stalled(100) == Outcome::Defeat);

  BattleSetup flee = duel(evenStats(300, 100), evenStats(300, 100), {"punch"}, {""});
  flee.partner.mp = 0;
  Battle open = startBattle(flee, 3);
  runToEnd(open, limit + 200);
  CHECK_FALSE(open.finished());
}

TEST_CASE("enemies on screen join by the type table, the bell and the story") {
  const std::vector<DigimonType> candidates{DigimonType::Virus, DigimonType::Virus,
                                            DigimonType::Virus};
  dwe::ruleset::Random random{1};
  const std::vector<std::string> bell{"enemy_bell"};
  const JoinContext belled{.partnerType = DigimonType::Data, .inventory = bell, .scripted = false};
  const std::vector<bool> joined = rollJoiningEnemies(originalRules(), belled, candidates, random);
  CHECK(std::ranges::count(joined, true) == 2);
  const JoinContext story{.partnerType = DigimonType::Virus, .inventory = {}, .scripted = true};
  CHECK(std::ranges::count(rollJoiningEnemies(originalRules(), story, candidates, random), true) ==
        2);
}

TEST_CASE("runBattles counts the outcomes of many battles") {
  const BattleSetup setup = duel(evenStats(300, 150), evenStats(200, 120));
  const auto rates =
      runBattles(setup, originalRules(), testCatalog(), [] { return originalStrategies(); },
                 {.count = 20, .firstSeed = 100, .frameLimit = DefaultFrameLimit});
  REQUIRE_MESSAGE(rates, errorOf(rates));
  CHECK(rates->battles == 20);
  CHECK(rates->victories + rates->defeats + rates->flights + rates->unfinished == 20);
  CHECK(rates->victoryRate() > 0.5);
}

TEST_CASE("player-facing text is only keys") {
  CHECK(commandTextKey(Command::YourCall) == "battle.command.your_call");
  CHECK(outcomeTextKey(Outcome::Fled) == "battle.outcome.fled");
  CHECK(statusTextKey(StatusEffect::Flatten) == "battle.status.flatten");
}

TEST_CASE("a brain raise past a menu or an MP discount teaches its commands or its bonus") {
  struct Case {
    std::int32_t brain;
    std::vector<MenuEntry> commands;
    std::int32_t discount;
  };
  // One enemy as clever as the partner raises the brain by 1 (battle_ui.c:
  // battleStatsGainsAndDrops).
  const std::array<Case, 5> cases{{
      {.brain = 99, .commands = {MenuEntry::Attack}, .discount = 0},
      {.brain = 150, .commands = {}, .discount = 0},
      {.brain = 299, .commands = {MenuEntry::Change, MenuEntry::Distance}, .discount = 0},
      {.brain = 499, .commands = {MenuEntry::Techniques}, .discount = 0},
      {.brain = 699, .commands = {}, .discount = 5},
  }};
  for (const Case& each : cases) {
    CAPTURE(each.brain);
    const BattleSetup setup = duel(evenStats(1000, each.brain), evenStats(1000, each.brain));
    Bench bench{setup};
    dwe::ruleset::Random random{7};
    const BattleResult result =
        settleBattle(Outcome::Victory, setup, bench.state, originalRules(), testCatalog(), random);
    REQUIRE(result.statGains.at(static_cast<std::size_t>(StatIndex::Brain)) == 1);
    CHECK(result.commandsLearned == each.commands);
    CHECK(result.mpDiscountLearned == each.discount);
    CHECK(result.partnerSpecies == "hero");
  }
}

// battle_main.c: BTL_tickFighterStates runs BTL_tickHitState before any command is read, and

TEST_CASE("a fixed learning chance of 100 always teaches a seen technique, 0 never, with the same "
          "rolls") {
  BattleSetup setup = duel(evenStats(3000, 400), evenStats(200, 100), {"punch"}, {"dynamite_kick"});
  setup.partner.speciesMoves.at(0) = "dynamite_kick";
  constexpr std::uint64_t Seeds = 24;
  std::uint64_t seenIn = 0;
  for (std::uint64_t seed = 1; seed <= Seeds; ++seed) {
    CAPTURE(seed);
    BattleSetup always = setup;
    always.learnChance = 100;
    Battle taught = startBattle(always, seed);
    runToEnd(taught);
    REQUIRE(resultOf(taught).outcome == Outcome::Victory);
    if (taught.state().seenMoves.empty()) {
      CHECK(resultOf(taught).learnedMoves.empty());
    } else {
      ++seenIn;
      CHECK(resultOf(taught).learnedMoves ==
            std::vector<std::string>{"dynamite_kick", "dynamite_kick_48"});
    }

    BattleSetup never = setup;
    never.learnChance = 0;
    Battle untaught = startBattle(never, seed);
    runToEnd(untaught);
    CHECK(resultOf(untaught).learnedMoves.empty());

    Battle table = startBattle(setup, seed);
    runToEnd(table);
    CHECK(resultOf(untaught).frames == resultOf(table).frames);
    CHECK(resultOf(untaught).statGains == resultOf(table).statGains);
    CHECK(resultOf(untaught).drops == resultOf(table).drops);
    CHECK(resultOf(untaught).injured == resultOf(table).injured);
  }
  CHECK(seenIn > Seeds / 2);
}
