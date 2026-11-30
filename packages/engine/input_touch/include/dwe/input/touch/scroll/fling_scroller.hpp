#pragma once

#include <dwe/input/touch/scroll/drag_point.hpp>
#include <dwe/input/touch/scroll/drag_step.hpp>
#include <dwe/input/touch/scroll/fling_tuning.hpp>
#include <dwe/input/touch/scroll/scroll_target.hpp>

#include <cstdint>

namespace dwe::input::touch {

// `now` is in seconds on the caller's clock; velocity() is the offset's, in pixels per second.
class FlingScroller {
public:
  explicit FlingScroller(FlingTuning tuning) : tuning_(tuning) {}

  void press(const ScrollTarget& target, DragPoint at, double now);
  DragStep move(ScrollTarget& target, DragPoint at, double now);
  void release(double now);
  void coast(ScrollTarget& target, float seconds);
  void stopFling();
  void stop();

  [[nodiscard]] bool pressed() const { return state_ == State::Pressed || dragging(); }
  [[nodiscard]] bool dragging() const { return state_ == State::Dragging; }
  [[nodiscard]] bool flinging() const { return state_ == State::Flinging; }
  [[nodiscard]] float velocity() const { return velocity_; }

private:
  enum class State : std::uint8_t { Idle, Pressed, Dragging, Flinging };

  [[nodiscard]] bool passedThreshold(DragPoint at) const;
  void sampleSpeed(float fingerDelta, double now);
  [[nodiscard]] float dragTarget(const ScrollTarget& target, float fingerDelta, DragPoint at) const;

  FlingTuning tuning_;
  State state_ = State::Idle;
  DragPoint start_;
  float startOffset_ = 0.0F;
  float lastAlong_ = 0.0F;
  double lastScrollAt_ = 0.0;
  double lastMoveAt_ = 0.0;
  float velocity_ = 0.0F;
};

} // namespace dwe::input::touch
