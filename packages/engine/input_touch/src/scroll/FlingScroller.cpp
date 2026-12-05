#include <FlingScroller.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::input::touch {

void FlingScroller::press(const ScrollTarget& target, DragPoint at, double now) {
  state_ = State::Pressed;
  drag_ = {.start = at,
           .startOffset = target.offset(),
           .lastAlong = at.along,
           .lastScrollAt = now,
           .lastMoveAt = now};
  velocity_ = 0.0F;
}

DragStep FlingScroller::move(ScrollTarget& target, DragPoint at, double now) {
  if (!pressed()) {
    return DragStep::None;
  }
  DragStep step = DragStep::Continued;
  if (state_ == State::Pressed) {
    if (!passedThreshold(at)) {
      drag_.lastMoveAt = now;
      return DragStep::None;
    }
    state_ = State::Dragging;
    step = DragStep::Started;
  }
  const float fingerDelta = at.along - drag_.lastAlong;
  target.scrollTo(dragTarget(target, fingerDelta, at));
  sampleSpeed(fingerDelta, now);
  drag_.lastAlong = at.along;
  drag_.lastScrollAt = now;
  drag_.lastMoveAt = now;
  return step;
}

void FlingScroller::release(double now) {
  if (!pressed()) {
    return;
  }
  const auto resting = static_cast<float>(now - drag_.lastScrollAt);
  if (dragging() && resting < tuning_.maxRestSeconds &&
      std::abs(velocity_) >= tuning_.minFlingSpeed) {
    velocity_ = std::clamp(velocity_, -tuning_.maxFlingSpeed, tuning_.maxFlingSpeed);
    state_ = State::Flinging;
    return;
  }
  stop();
}

void FlingScroller::coast(ScrollTarget& target, float seconds) {
  if (!flinging()) {
    return;
  }
  const float before = target.offset();
  const float limit = std::max(target.maxOffset(), 0.0F);
  const float next = std::clamp(before + (velocity_ * seconds), 0.0F, limit);
  target.scrollTo(next);
  velocity_ *= std::exp(-tuning_.decayPerSecond * seconds);
  const bool atEdge = next <= 0.0F || next >= limit;
  if (next == before || std::abs(velocity_) < tuning_.stopSpeed || (tuning_.stopAtEdge && atEdge)) {
    stop();
  }
}

void FlingScroller::stopFling() {
  if (flinging()) {
    stop();
  }
}

void FlingScroller::stop() {
  state_ = State::Idle;
  velocity_ = 0.0F;
}

bool FlingScroller::passedThreshold(DragPoint at) const {
  const float along = std::abs(at.along - drag_.start.along);
  const float across = std::abs(at.across - drag_.start.across);
  return along >= tuning_.dragThreshold && along >= across;
}

void FlingScroller::sampleSpeed(float fingerDelta, double now) {
  const double since =
      now -
      (tuning_.speedWindow == SpeedWindow::SinceLastScroll ? drag_.lastScrollAt : drag_.lastMoveAt);
  const float seconds = std::max(static_cast<float>(since), tuning_.minSampleSeconds);
  if (seconds <= 0.0F) {
    return;
  }
  const float instant = -fingerDelta / seconds;
  velocity_ = (tuning_.keptSpeed * velocity_) + ((1.0F - tuning_.keptSpeed) * instant);
  velocity_ = std::clamp(velocity_, -tuning_.maxDragSpeed, tuning_.maxDragSpeed);
}

float FlingScroller::dragTarget(const ScrollTarget& target, float fingerDelta, DragPoint at) const {
  const float wanted = tuning_.anchor == DragAnchor::Press
                           ? drag_.startOffset - (at.along - drag_.start.along)
                           : target.offset() - fingerDelta;
  return std::clamp(wanted, 0.0F, std::max(target.maxOffset(), 0.0F));
}

} // namespace dwe::input::touch
