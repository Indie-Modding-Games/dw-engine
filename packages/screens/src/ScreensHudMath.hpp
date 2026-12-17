#pragma once

#include <cmath>

// The original's screen and the rounding the battle HUD's numbers share.
namespace dwe::screens {

// The original's screen is 240 lines tall; getEntityScreenPos counts from its middle.
inline constexpr double ScreenLines = 240.0;
inline constexpr double Middle = 0.5;
inline constexpr double Percent = 100.0;
inline constexpr double Tenths = 10.0;

// A value to a tenth.
inline double rounded(double value) {
  return std::round(value * Tenths) / Tenths;
}

} // namespace dwe::screens
