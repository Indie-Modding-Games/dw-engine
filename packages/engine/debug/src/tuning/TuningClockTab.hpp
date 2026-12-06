#pragma once

#include <GameClock.hpp>

#include <cstdint>

namespace dwe::debug {

// The tuning panel's clock tab: the game time, whether it runs, its speed and a jump to an hour.
class TuningClockTab {
public:
  // Builds the tab's widgets; a missing clock shows a note instead.
  void draw(ruleset::GameClock* clock);

private:
  static void drawSpeed(ruleset::GameClock& clock);
  void drawJump(ruleset::GameClock& clock);

  std::int32_t jumpHour_ = 0;
  std::int32_t jumpMinute_ = 0;
};

} // namespace dwe::debug
