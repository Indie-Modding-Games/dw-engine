#include <dwe/input/touch/report_chord/report_chord.hpp>

namespace dwe::input::touch {
namespace {

// Counts a waiting press down; true on the tick it runs out.
bool runsOut(double& wait, double seconds) {
  if (wait < 0.0) {
    return false;
  }
  wait -= seconds;
  return wait < 0.0;
}

} // namespace

ReportChordStep ReportChord::tick(bool enabled, bool selectPressed, bool startPressed,
                                  bool selectDown, bool startDown, double seconds) {
  ReportChordStep step;
  if (!enabled) {
    reset();
    step.select = selectPressed;
    step.start = startPressed;
    return step;
  }

  if (selectDown && startDown) {
    selectWait_ = NoWait;
    startWait_ = NoWait;
    gesture_ = true;
    held_ += seconds;
    step.holding = true;
    if (!asked_ && held_ >= HoldSeconds) {
      asked_ = true;
      step.report = true;
    }
    return step;
  }

  if (selectPressed) {
    selectWait_ = GraceSeconds;
  }
  if (startPressed) {
    startWait_ = GraceSeconds;
  }
  held_ = 0.0;
  asked_ = false;
  if (!selectDown && !startDown) {
    gesture_ = false;
  }
  if (gesture_) {
    selectWait_ = NoWait;
    startWait_ = NoWait;
    return step;
  }
  step.select = runsOut(selectWait_, seconds);
  step.start = runsOut(startWait_, seconds);
  return step;
}

void ReportChord::reset() {
  held_ = 0.0;
  asked_ = false;
  gesture_ = false;
  selectWait_ = NoWait;
  startWait_ = NoWait;
}

} // namespace dwe::input::touch
