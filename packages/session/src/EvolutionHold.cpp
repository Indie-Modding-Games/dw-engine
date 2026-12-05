#include <CoreLog.hpp>
#include <EvolutionCatalog.hpp>
#include <EvolutionHold.hpp>

#include <utility>

namespace dwe::session {

std::optional<std::string> EvolutionHold::heldTarget() const {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (!held_ || evolution == nullptr) {
    return std::nullopt;
  }
  return std::string{evolution->tables().idOf(held_->target)};
}

void EvolutionHold::cancelHeld() {
  if (std::exchange(held_, std::nullopt)) {
    core::logInfo("[evolution] hold to cancel: the evolution stopped, the next check waits for "
                  "the partner's sleep");
    checkPaused_ = true;
  }
}

bool EvolutionHold::keep(const game::evolution::EvolutionResult& result) {
  if (!holdNatural_ || result.reason != game::evolution::EvolutionReason::Normal) {
    return false;
  }
  core::logDebug("[evolution] hold to cancel: {} waits for its scene",
                 catalog_->evolution()->tables().idOf(result.target));
  held_ = result;
  return true;
}

std::optional<game::evolution::EvolutionResult> EvolutionHold::take() {
  return std::exchange(held_, std::nullopt);
}

} // namespace dwe::session
