// The hard difficulty's enemies (enemy_difficulty.hpp; apps/docs/modules/game/battle.md, "Hard
// difficulty"), an engine improvement: their stats, the floor of their hits, fixed fights and
// the original ruleset's values changing nothing.

#include <dwe/game/battle/enemy_difficulty.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../fixture.hpp"

using namespace dwe::game::battle;
using namespace battle_test;

namespace {

constexpr std::string_view HardBlock = R"(enemy_difficulty:
  hp_percent: 110
  offense_percent: 150
  defense_percent: 105
  speed_percent: 115
  brain_percent: 150
  finisher_power_percent: 150
  damage_floor_percent: 15
  hp_cap: 30000
  stat_cap: 9999
  fixed_fights: FIXED
  late:
    from_hp: 3500
    full_hp: 6500
    hp_percent: 150
    damage_floor_percent: 20
)";

std::string hardSection(bool fixedFights) {
  std::string text = originalSectionText();
  const auto from = text.find("enemy_difficulty:\n");
  REQUIRE(from != std::string::npos);
  const auto to = text.find("\n\n", from);
  REQUIRE(to != std::string::npos);
  std::string block{HardBlock};
  block.replace(block.find("FIXED"), 5, fixedFights ? "true" : "false");
  text.replace(from, to + 1 - from, block);
  return text;
}

const BattleRules& hardRules() {
  static const BattleRules rules = rulesOf(hardSection(false));
  return rules;
}

std::vector<BattleEvent> hitsOn(Battle& battle, FighterId id, std::int64_t frames) {
  std::vector<BattleEvent> hits;
  for (std::int64_t frame = 0; frame < frames && !battle.finished(); ++frame) {
    for (const BattleEvent& event : battle.step()) {
      if (event.kind == EventKind::AttackHit && event.fighter == id) {
        hits.push_back(event);
      }
    }
  }
  return hits;
}

} // namespace

TEST_CASE("the original ruleset's enemy difficulty changes no stat, floor or finisher") {
  const EnemyDifficultyRules& rules = originalRules().enemyDifficulty;
  const CombatStats stats{
      .maxHp = 9000, .maxMp = 400, .offense = 999, .defense = 700, .speed = 500, .brain = 300};
  CHECK(difficultyStats(rules, stats, false) == stats);
  CHECK(difficultyStats(rules, stats, true) == stats);
  CHECK(damageFloorPercent(rules, stats, false) == 0);
  CHECK(enemyFinisherPower(rules, 250, false) == 250);
}

TEST_CASE("hard scales each enemy stat by its own percent, MP aside, up to the caps") {
  const EnemyDifficultyRules& rules = hardRules().enemyDifficulty;
  const CombatStats stats{
      .maxHp = 1000, .maxMp = 400, .offense = 400, .defense = 200, .speed = 300, .brain = 100};
  const CombatStats hard = difficultyStats(rules, stats, false);
  CHECK(hard.maxHp == 1100);
  CHECK(hard.maxMp == 400);
  CHECK(hard.offense == 600);
  CHECK(hard.defense == 210);
  CHECK(hard.speed == 345);
  CHECK(hard.brain == 150);
  CHECK(enemyFinisherPower(rules, 200, false) == 300);
  const CombatStats strong{
      .maxHp = 29000, .maxMp = 0, .offense = 9000, .defense = 9999, .speed = 1, .brain = 1};
  const CombatStats capped = difficultyStats(rules, strong, false);
  CHECK(capped.maxHp == 30000);
  CHECK(capped.offense == 9999);
  CHECK(capped.defense == 9999);
}

TEST_CASE("hard's late step grows HP in a straight line from 3500 to 6500 and its floor with it") {
  const EnemyDifficultyRules& rules = hardRules().enemyDifficulty;
  const auto hpOf = [&](std::int32_t hp) {
    return difficultyStats(
               rules, {.maxHp = hp, .maxMp = 0, .offense = 1, .defense = 1, .speed = 1, .brain = 1},
               false)
        .maxHp;
  };
  const auto floorOf = [&](std::int32_t hp) {
    return damageFloorPercent(
        rules, {.maxHp = hp, .maxMp = 0, .offense = 1, .defense = 1, .speed = 1, .brain = 1},
        false);
  };
  CHECK(hpOf(3500) == 3850);
  CHECK(hpOf(5000) == 6875);
  CHECK(hpOf(6500) == 10725);
  CHECK(hpOf(9400) == 15510);
  CHECK(floorOf(1000) == 15);
  CHECK(floorOf(3500) == 15);
  CHECK(floorOf(6500) == 20);
  CHECK(floorOf(9400) == 20);
}

TEST_CASE("the floor raises a hit to its share of the same hit against defense 0, rounded up") {
  CHECK(withDamageFloor(1, 100, 15) == 15);
  CHECK(withDamageFloor(1, 101, 15) == 16);
  CHECK(withDamageFloor(40, 100, 15) == 40);
  CHECK(withDamageFloor(1, 100, 0) == 1);
}

TEST_CASE("fixed fights keep their enemies unless the rules take them") {
  const CombatStats stats{
      .maxHp = 1000, .maxMp = 400, .offense = 400, .defense = 200, .speed = 300, .brain = 100};
  CHECK(difficultyStats(hardRules().enemyDifficulty, stats, true) == stats);
  CHECK(damageFloorPercent(hardRules().enemyDifficulty, stats, true) == 0);
  CHECK(enemyFinisherPower(hardRules().enemyDifficulty, 200, true) == 200);
  const BattleRules withFixed = rulesOf(hardSection(true));
  CHECK(difficultyStats(withFixed.enemyDifficulty, stats, true).offense == 600);
}

TEST_CASE("a hard battle fights the scaled enemy and rewards by its own stats") {
  const CombatStats enemy = evenStats(1000, 200);
  Battle battle = startBattle(duel(evenStats(900, 300), enemy), 7, hardRules());
  const Fighter& foe = battle.state().fighters.at(1);
  CHECK(foe.stats.maxHp == 1100);
  CHECK(foe.hp == 1100);
  CHECK(foe.stats.offense == 300);
  CHECK(foe.stats.defense == 210);
  CHECK(foe.stats.speed == 230);
  CHECK(foe.stats.brain == 300);
  CHECK(foe.startStats == enemy);
  CHECK(foe.finisherGoal == hardRules().finisher.goalBase - 230);
}

TEST_CASE("a boss battle on hard plays the same frames as on the original rules") {
  for (const BattleSystemId system : {BattleSystemId::Classic, BattleSystemId::Folder}) {
    CAPTURE(static_cast<int>(system));
    BattleSetup setup = duel(evenStats(900, 300), evenStats(1000, 200), {"punch", "shot"});
    setup.system = system;
    setup.scripted = true;
    Battle original = startBattle(setup, 11);
    Battle hard = startBattle(setup, 11, hardRules());
    for (int frame = 0; frame < 3000 && !original.finished(); ++frame) {
      original.step();
      hard.step();
      REQUIRE(original.checksum() == hard.checksum());
    }
  }
}

TEST_CASE("on hard an enemy's hit on a strong partner does at least 15 % of it against defense 0") {
  for (const BattleSystemId system : {BattleSystemId::Classic, BattleSystemId::Folder}) {
    CAPTURE(static_cast<int>(system));
    BattleSetup setup = duel(evenStats(9000, 999), evenStats(9000, 100));
    setup.system = system;
    Battle original = startBattle(setup, 3);
    Battle hard = startBattle(setup, 3, hardRules());
    const std::vector<BattleEvent> before = hitsOn(original, PartnerId, 4000);
    const std::vector<BattleEvent> after = hitsOn(hard, PartnerId, 4000);
    REQUIRE_FALSE(before.empty());
    REQUIRE_FALSE(after.empty());
    for (const BattleEvent& hit : before) {
      CHECK(hit.amount <= 5);
    }
    for (const BattleEvent& hit : after) {
      CHECK(hit.amount >= 5);
    }
  }
}

// Not a check: win rates and frames by difficulty in both systems
// (apps/docs/modules/game/battle.md, "Hard difficulty"). Run with -tc='*hard balance probe*'
// --no-skip.
TEST_CASE("hard balance probe" * doctest::skip()) {
  struct Matchup {
    const char* name;
    CombatStats partner;
    CombatStats enemy;
  };
  const auto fighter = [](std::int32_t hp, std::int32_t value) {
    CombatStats stats = evenStats(hp, value);
    stats.maxMp = 9999;
    return stats;
  };
  const std::vector<Matchup> matchups = {
      {"even 1000/300", fighter(1000, 300), fighter(1000, 300)},
      {"partner ahead 1500/500 vs 1000/300", fighter(1500, 500), fighter(1000, 300)},
      {"late 8000/800 vs 4500/600", fighter(8000, 800), fighter(4500, 600)},
      {"max 9999/999 vs 6800/780", fighter(9999, 999), fighter(6800, 780)},
  };
  constexpr std::int64_t Seeds = 40;
  for (const Matchup& matchup : matchups) {
    for (const BattleSystemId system : {BattleSystemId::Classic, BattleSystemId::Folder}) {
      for (const bool hard : {false, true}) {
        std::int64_t wins = 0;
        std::int64_t frames = 0;
        std::int64_t hpLeft = 0;
        for (std::int64_t seed = 1; seed <= Seeds; ++seed) {
          BattleSetup setup =
              duel(matchup.partner, matchup.enemy, {"punch", "shot"}, {"punch", "shot"});
          setup.system = system;
          Battle battle = startBattle(std::move(setup), static_cast<std::uint64_t>(seed),
                                      hard ? hardRules() : originalRules());
          if (system == BattleSystemId::Classic) {
            static_cast<void>(battle.command(Command::Attack));
          }
          while (!battle.finished() && battle.state().frame < 20000) {
            if (const FolderFighter* own = battle.folderOf(PartnerId);
                own && !own->active && own->queue.empty()) {
              const bool shot = battle.state().fighters[PartnerId].mp >= 10;
              static_cast<void>(battle.order(shot ? 1 : 0, 1));
            }
            battle.step();
          }
          if (const std::optional<BattleResult>& result = battle.result()) {
            wins += result->outcome == Outcome::Victory ? 1 : 0;
            frames += result->frames;
            hpLeft += result->partnerHp;
          } else {
            frames += battle.state().frame;
          }
        }
        const std::string variant = std::string{matchup.name} +
                                    (system == BattleSystemId::Folder ? " folder " : " classic ") +
                                    (hard ? "hard" : "normal");
        MESSAGE(variant << ": wins " << wins * 100 / Seeds << "%, frames " << frames / Seeds
                        << ", partner hp left " << hpLeft / Seeds);
      }
    }
  }
}
