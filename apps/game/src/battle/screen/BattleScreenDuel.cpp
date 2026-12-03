// A friendly duel between two players' partners on the host's game (#458;
// apps/docs/architecture/coop-combat.md, "Friendly duels"): an engine addition, the original has no
// online play. The battle is a versus match whose rival is the other player's partner; it ends
// with no end box and nothing of it reaches the session.
#include <dwe/core/log.hpp>
#include <dwe/game/battle/text_keys.hpp>

#include <optional>

#include "battle/screen/BattleScreen.hpp"

namespace dwe::app {

void BattleScreen::finishDuel(const game::battle::BattleResult& result) {
  coopOutcome_ = result.outcome;
  duelResult_ = result;
  won_ = false;
  numbers_.clear();
  publishNumbers();
  core::logInfo("coop: the friendly duel ended: {}{}", game::battle::outcomeTextKey(result.outcome),
                result.draw ? " (a draw)" : "");
  ending_ = true;
  close();
}

bool BattleScreen::concedeDuel(game::coop::PlayerId owner) {
  if (!battle_ || !duelRival_) {
    return false;
  }
  const std::optional<game::battle::FighterId> side = fighterOf(owner);
  if (!side) {
    return false;
  }
  battle_->concede(*side);
  core::logInfo("coop: player {} gave the duel up", owner);
  return true;
}

} // namespace dwe::app
