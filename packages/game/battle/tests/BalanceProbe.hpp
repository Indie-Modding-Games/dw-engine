#pragma once

// The tally of a balance probe: one matchup played over many seeds, the partner ordering a shot
// while it has the MP and a punch otherwise.

#include <cstdint>
#include <optional>
#include <utility>

#include "fixture.hpp"

namespace battle_test {

struct ProbeTally {
  std::int64_t wins = 0;
  std::int64_t frames = 0;
  std::int64_t hpLeft = 0;
};

inline constexpr std::int64_t ProbeSeeds = 40;
inline constexpr std::int64_t ProbeFrameLimit = 20000;
inline constexpr std::int32_t ProbeShotMp = 10;

// A Folder partner with nothing to do orders the shot, or the punch without the MP for it.
inline void orderNextTechnique(Battle& battle) {
  const FolderFighter* own = battle.folderOf(PartnerId);
  if (own && !own->active && own->queue.empty()) {
    const bool shot = battle.state().fighters[PartnerId].mp >= ProbeShotMp;
    static_cast<void>(battle.order(shot ? 1 : 0, 1));
  }
}

inline void addToTally(ProbeTally& tally, const Battle& battle) {
  if (const std::optional<BattleResult>& result = battle.result()) {
    tally.wins += result->outcome == Outcome::Victory ? 1 : 0;
    tally.frames += result->frames;
    tally.hpLeft += result->partnerHp;
  } else {
    tally.frames += battle.state().frame;
  }
}

// `attackFirst`: a Classic partner gets the attack command as the battle opens.
inline ProbeTally probeMatchup(const BattleSetup& setup, const BattleRules& rules,
                               bool attackFirst) {
  ProbeTally tally;
  for (std::int64_t seed = 1; seed <= ProbeSeeds; ++seed) {
    Battle battle = startBattle(setup, static_cast<std::uint64_t>(seed), rules);
    if (attackFirst && setup.system == BattleSystemId::Classic) {
      static_cast<void>(battle.command(Command::Attack));
    }
    while (!battle.finished() && battle.state().frame < ProbeFrameLimit) {
      orderNextTechnique(battle);
      battle.step();
    }
    addToTally(tally, battle);
  }
  return tally;
}

} // namespace battle_test
