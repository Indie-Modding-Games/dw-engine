#pragma once

#include <optional>

namespace dwe::app {

struct FieldFrame {

  // While update draws: how far past the last tick it draws (alpha times the tick), for the held
  // fighters' glides; nothing outside it, where the battle's logic reads their frame's places.
  std::optional<double> drawAhead;
  double tickSeconds = 0.0;
  // The same as a fraction of the tick (the loop's alpha).
  float drawAlpha = 0.0F;
  bool mapLayerHidden = false;
  // The battle time given to the held fighters since the last update, and in this update.
  double fighterSecondsDue = 0.0;
  double fighterSeconds = 0.0;
};

} // namespace dwe::app
