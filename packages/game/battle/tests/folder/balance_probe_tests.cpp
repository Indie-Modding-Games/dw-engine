#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "../BalanceProbe.hpp"
#include "folder/BattleFormulas.hpp"
#include "folder_kit.hpp"

using namespace folder_test;

// Not a check: the numbers the provisional Folder rules are tuned with (folder-battle.md, "Pending
// balance"). Run with -tc='*balance probe*' --no-skip.
TEST_CASE("folder balance probe" * doctest::skip()) {
  struct Matchup {
    const char* name;
    CombatStats partner;
    CombatStats enemy;
  };
  const std::vector<Matchup> matchups = {
      {"even 300/100", evenStats(300, 100), evenStats(300, 100)},
      {"slightly weaker", evenStats(300, 100), evenStats(330, 115)},
      {"weaker", evenStats(300, 100), evenStats(400, 150)},
      {"stronger", evenStats(400, 150), evenStats(300, 100)},
      {"even 600/200", evenStats(600, 200), evenStats(600, 200)},
  };
  struct Variant {
    std::string name;
    BattleSystemId system;
    BattleRules rules;
  };
  std::vector<Variant> variants{{"classic", BattleSystemId::Classic, originalRules()}};
  for (const int percent : {100, 140, 160, 180, 200, 220, 300}) {
    variants.push_back({"folder atk " + std::to_string(percent), BattleSystemId::Folder,
                        rulesOf(originalWith("attack_percent: 160",
                                             "attack_percent: " + std::to_string(percent)))});
  }
  for (const int percent : {50, 65, 100}) {
    variants.push_back({"folder damage " + std::to_string(percent), BattleSystemId::Folder,
                        rulesOf(originalWith("damage_percent: 65",
                                             "damage_percent: " + std::to_string(percent)))});
  }
  for (const Matchup& matchup : matchups) {
    for (const Variant& variant : variants) {
      BattleSetup setup =
          duel(matchup.partner, matchup.enemy, {"punch", "shot"}, {"punch", "shot"});
      setup.system = variant.system;
      const ProbeTally tally = probeMatchup(setup, variant.rules, false);
      MESSAGE(std::string{matchup.name}
              << " " << variant.name << ": wins " << tally.wins * 100 / ProbeSeeds << "%, frames "
              << tally.frames / ProbeSeeds << ", partner hp left " << tally.hpLeft / ProbeSeeds);
    }
  }
}
