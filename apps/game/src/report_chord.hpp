#pragma once

// The bug report's gesture on a gamepad and on the touch controls (a phone has no F12): Select and
// Start held together for a second. Each of them opens a menu by itself (Select the options, Start
// the pause), so a press of either waits a moment before it is passed on: if the other joins in
// that moment the two are a gesture, not two menus, and neither is passed on. Pure logic, one
// `tick` per game tick (docs/architecture/controls.md, "Bug report").

namespace dwe::app {

class ReportChord {
public:
  // How long both are held before the report is asked, and how long a lone press waits for the
  // other.
  static constexpr double HoldSeconds = 1.0;
  static constexpr double GraceSeconds = 0.15;

  struct Step {
    // The presses that stand alone: pass them to the menus as the game's own Select / Start
    // presses.
    bool select = false;
    bool start = false;
    // Both have been held for HoldSeconds (once per hold: the buttons must be let go to ask again).
    bool report = false;
    // Both are down now, and a report is coming or was just asked.
    bool holding = false;
  };

  // `selectPressed`/`startPressed`: the button went down this tick; `selectDown`/`startDown`: it is
  // down now. With `enabled` false (a keyboard, the title, a movie) every press passes straight
  // through.
  [[nodiscard]] Step tick(bool enabled, bool selectPressed, bool startPressed, bool selectDown,
                          bool startDown, double seconds) {
    Step step;
    if (!enabled) {
      reset();
      step.select = selectPressed;
      step.start = startPressed;
      return step;
    }

    const bool both = selectDown && startDown;
    if (both) {
      // A gesture: a press that waited is not a menu's any more.
      selectWait_ = -1.0;
      startWait_ = -1.0;
      gesture_ = true;
    } else {
      if (selectPressed) {
        selectWait_ = GraceSeconds;
      }
      if (startPressed) {
        startWait_ = GraceSeconds;
      }
    }

    if (both) {
      held_ += seconds;
      step.holding = true;
      if (!asked_ && held_ >= HoldSeconds) {
        asked_ = true;
        step.report = true;
      }
      return step;
    }

    // One of them (or none) is down: what is left of a gesture ends when both are up, and its
    // releases pass no menu.
    held_ = 0.0;
    asked_ = false;
    if (!selectDown && !startDown) {
      gesture_ = false;
    }
    if (gesture_) {
      // Let go of one while the other still is held: nothing opens.
      selectWait_ = -1.0;
      startWait_ = -1.0;
      return step;
    }

    if (selectWait_ >= 0.0) {
      selectWait_ -= seconds;
      if (selectWait_ < 0.0) {
        step.select = true;
      }
    }
    if (startWait_ >= 0.0) {
      startWait_ -= seconds;
      if (startWait_ < 0.0) {
        step.start = true;
      }
    }
    return step;
  }

  // Forgets a press that waits and a gesture in progress.
  void reset() {
    held_ = 0.0;
    asked_ = false;
    gesture_ = false;
    selectWait_ = -1.0;
    startWait_ = -1.0;
  }

private:
  double held_ = 0.0;
  bool asked_ = false;
  bool gesture_ = false;
  // Seconds a press still waits, negative when none does (0 is a press that is passed on this
  // tick).
  double selectWait_ = -1.0;
  double startWait_ = -1.0;
};

} // namespace dwe::app
