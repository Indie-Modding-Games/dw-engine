#pragma once

#include <EvolutionResult.hpp>

#include <optional>
#include <string>

namespace dwe::session {

class EvolutionCatalog;

// Hold to cancel (the hold_to_cancel_evolution option, an engine improvement, off here): an
// evolution of the periodic check waits for its scene, which applies it (EvolutionActions::
// commitHeld) or stops it (cancelHeld), instead of changing the partner at once. Every other
// evolution applies at once.
class EvolutionHold {
public:
  explicit EvolutionHold(const EvolutionCatalog& catalog) : catalog_(&catalog) {}

  void setHoldNaturalEvolutions(bool on) { holdNatural_ = on; }
  // The form the waiting evolution goes into, if one waits.
  [[nodiscard]] std::optional<std::string> heldTarget() const;
  // Drops the waiting evolution: the partner stays as it is and the periodic check waits until the
  // partner has slept.
  void cancelHeld();
  // Whether a stopped evolution keeps the periodic check off until the partner sleeps.
  [[nodiscard]] bool checkPaused() const { return checkPaused_; }

  // Whether the periodic check waits: for a held evolution's scene or for the partner's sleep.
  [[nodiscard]] bool blocksCheck() const { return held_.has_value() || checkPaused_; }
  // Keeps an evolution of the periodic check for its scene when the option is on; whether it did.
  bool keep(const game::evolution::EvolutionResult& result);
  // The waiting evolution, which no longer waits.
  [[nodiscard]] std::optional<game::evolution::EvolutionResult> take();
  // The partner slept: the periodic check runs again.
  void resume() { checkPaused_ = false; }
  // Nothing waits and the periodic check runs.
  void clear() {
    held_.reset();
    checkPaused_ = false;
  }

private:
  const EvolutionCatalog* catalog_;
  bool holdNatural_ = false;
  std::optional<game::evolution::EvolutionResult> held_;
  bool checkPaused_ = false;
};

} // namespace dwe::session
