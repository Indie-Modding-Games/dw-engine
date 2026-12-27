// What the friendly duels show and judge on a player's own game (#458; coop-combat.md, "Friendly
// duels"): an engine addition, the original has no online play.
#include "coop/duels/CoopDuelView.hpp"

#include <cmath>

namespace dwe::app {

namespace coop = game::coop;

coop::DuelOutcome duelOutcomeOf(coop::DuelBlock block) {
  switch (block) {
  case coop::DuelBlock::Battling:
    return coop::DuelOutcome::Battling;
  case coop::DuelBlock::Asleep:
    return coop::DuelOutcome::Asleep;
  case coop::DuelBlock::Reborn:
    return coop::DuelOutcome::Reborn;
  case coop::DuelBlock::Species:
    return coop::DuelOutcome::Species;
  case coop::DuelBlock::None:
  case coop::DuelBlock::Busy:
    break;
  }
  return coop::DuelOutcome::Busy;
}

std::string duelNoticeKey(coop::DuelOutcome outcome, bool self, bool watching) {
  const std::string_view suffix = self ? "_self" : "";
  const auto with = [&](std::string_view key) {
    return std::string{"coop_duel.notice."} + std::string{key} + std::string{suffix};
  };
  switch (outcome) {
  case coop::DuelOutcome::Won:
    return with("won");
  case coop::DuelOutcome::Draw:
    return "coop_duel.notice.draw";
  case coop::DuelOutcome::Refused:
    return "coop_duel.notice.refused";
  case coop::DuelOutcome::Expired:
    return with("expired");
  case coop::DuelOutcome::Cancelled:
    return with("cancelled");
  case coop::DuelOutcome::Left:
    return watching ? "coop_duel.notice.left_watching" : with("left");
  case coop::DuelOutcome::Failed:
    return "coop_duel.notice.failed";
  case coop::DuelOutcome::Apart:
    return with("apart");
  case coop::DuelOutcome::Battling:
    return with("battling");
  case coop::DuelOutcome::Busy:
    return with("busy");
  case coop::DuelOutcome::Asleep:
    return with("asleep");
  case coop::DuelOutcome::Reborn:
    return with("reborn");
  case coop::DuelOutcome::Species:
    return with("species");
  }
  return "coop_duel.notice.failed";
}

std::optional<coop::PlayerId> nearestDuelist(glm::vec3 self,
                                             std::span<const DuelCandidate> others) {
  std::optional<coop::PlayerId> best;
  float bestDistance = DuelReach;
  const auto consider = [&](coop::PlayerId player, const std::optional<glm::vec3>& at) {
    if (!at) {
      return;
    }
    const float distance = std::hypot(at->x - self.x, at->z - self.z);
    if (distance <= bestDistance) {
      bestDistance = distance;
      best = player;
    }
  };
  for (const DuelCandidate& other : others) {
    consider(other.player, other.body);
    consider(other.player, other.partner);
  }
  return best;
}

} // namespace dwe::app
