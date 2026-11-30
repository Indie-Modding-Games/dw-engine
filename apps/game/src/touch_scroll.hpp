#pragma once

#include <optional>

namespace dwe::app::touch {

// Finger scrolling and finger sliders for the launcher. The numbers (the drag threshold before a
// touch counts as a drag, the coasting after a flick, the value under a finger) are decided here as
// plain functions; touch_scroll_imgui.* applies them to Dear ImGui windows.

struct ScrollTuning {
  // How far (in pixels) the finger has to move before the touch is a drag and not a tap.
  float thresholdPx = 24.0F;
  // The coasting speed falls by this factor each second (exp(-friction * t)).
  float frictionPerSecond = 3.5F;
  // Below this speed (pixels per second) the coasting stops.
  float stopSpeedPx = 30.0F;
  // A flick faster than this (pixels per second) is clamped to it.
  float maxSpeedPx = 7000.0F;
};

// One touch on a scrolling area: press, move (drag after the threshold), release (coast).
class DragScroll {
public:
  explicit DragScroll(ScrollTuning tuning = {}) : tuning_(tuning) {}

  // The finger went down at `pos` (pixels along the scrolling axis) with the area at `scroll`.
  void press(float pos, float scroll);

  // The finger is down and now at `pos`; `dt` seconds since the last call. Gives the scroll the
  // area should take once the touch is a drag, nothing while it is still a possible tap.
  std::optional<float> move(float pos, float dt);

  // The finger went up (the coasting starts when it was a drag).
  void release();

  // Coasting after the release: the scroll after `dt` seconds, clamped to [0, maxScroll]; nothing
  // when it is not coasting.
  std::optional<float> coast(float scroll, float maxScroll, float dt);

  // Forget everything (the area went away or the screen changed).
  void cancel();

  [[nodiscard]] bool pressed() const { return pressed_; }
  [[nodiscard]] bool dragging() const { return dragging_; }
  [[nodiscard]] bool coasting() const { return coasting_; }
  [[nodiscard]] float velocity() const { return velocity_; }

private:
  ScrollTuning tuning_;
  bool pressed_ = false;
  bool dragging_ = false;
  bool coasting_ = false;
  float startPos_ = 0.0F;
  float startScroll_ = 0.0F;
  float lastScroll_ = 0.0F;
  float velocity_ = 0.0F; // scroll units per second
};

// The value of a slider under a finger at `x`: the track runs from `trackLeft` to `trackRight`,
// the value from `lo` to `hi`, rounded to `step` (0 for a continuous one) and clamped.
float sliderValueAt(float x, float trackLeft, float trackRight, float lo, float hi, float step);

// Where `value` sits on the track, 0..1.
float sliderFraction(float value, float lo, float hi);

// A touch target is at least this tall (dp).
constexpr float MinTouchTargetDp = 48.0F;

} // namespace dwe::app::touch
