#include "sleep/sleep/SleepScreen.hpp"

namespace dwe::app {

bool SleepScreen::fieldRuns() const {
  const SleepPhase phase = run_.phase();
  return phase == SleepPhase::WalkingUp || phase == SleepPhase::Settling ||
         phase == SleepPhase::FadingOut || phase == SleepPhase::FadingIn;
}

} // namespace dwe::app
