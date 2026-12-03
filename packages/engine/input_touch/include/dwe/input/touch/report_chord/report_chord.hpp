#pragma once

#include <dwe/input/touch/report_chord/report_chord_step.hpp>

namespace dwe::input::touch {

// Select and Start held together ask for a bug report (apps/docs/modules/engine/input_touch.md, «The
// bug report gesture»). `*Pressed`: the button went down this tick; `*Down`: it is down now.
// Disabled, every press passes straight through.
class ReportChord {
public:
  static constexpr double HoldSeconds = 1.0;
  static constexpr double GraceSeconds = 0.15;

  [[nodiscard]] ReportChordStep tick(bool enabled, bool selectPressed, bool startPressed,
                                     bool selectDown, bool startDown, double seconds);
  void reset();

private:
  static constexpr double NoWait = -1.0;

  double held_ = 0.0;
  bool asked_ = false;
  bool gesture_ = false;
  // Seconds a press still waits, NoWait when none does.
  double selectWait_ = NoWait;
  double startWait_ = NoWait;
};

} // namespace dwe::input::touch
