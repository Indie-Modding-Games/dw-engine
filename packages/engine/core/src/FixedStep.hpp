#pragma once

#include <algorithm>
#include <cstdint>

namespace dwe::core {

// Splits real time into fixed logic ticks. The game logic always advances by the same step,
// whatever the frame rate, and rendering interpolates between the last two ticks with alpha().
class FixedStep {
public:
  // tickSeconds is the length of one logic tick; maxFrameSeconds caps a long frame (a breakpoint, a
  // window drag) so the logic does not try to catch up all at once.
  constexpr FixedStep(double tickSeconds, double maxFrameSeconds)
      : tickNanoseconds_{toNanoseconds(tickSeconds)},
        maxFrameNanoseconds_{toNanoseconds(maxFrameSeconds)} {}

  // Adds the real time of a frame and returns how many ticks the logic must run now: every tick
  // that is due, unless the ticks cost more than the time they stand for (see logicTook).
  constexpr int advance(double frameSeconds) {
    const std::int64_t before = accumulated_;
    const std::int64_t frame =
        std::clamp(toNanoseconds(frameSeconds), std::int64_t{0}, maxFrameNanoseconds_);
    accumulated_ += frame;
    const std::int64_t due = accumulated_ / tickNanoseconds_;
    accumulated_ -= due * tickNanoseconds_;
    std::int64_t ticks = due;
    if (spiralling_) {
      const auto fits =
          static_cast<std::int64_t>(SpiralLogicShare * static_cast<double>(frame) / tickCost_);
      ticks = std::min(due, std::max<std::int64_t>(fits, 1));
    }
    droppedTicks_ = due - ticks;
    takenNanoseconds_ = (ticks * tickNanoseconds_) + accumulated_ - before;
    return static_cast<int>(ticks);
  }

  // Tells how long the last ticks took to run. A tick that costs more than its own time makes the
  // catch-up of each frame longer than the frame, and the next frame longer still: from then on a
  // frame runs only the ticks that fit in SpiralLogicShare of its time, and drops the rest, until
  // the cost falls under SpiralLeaveShare of a tick. The cost is smoothed, so one slow tick does
  // not drop any.
  constexpr void logicTook(double seconds, int ticks) {
    if (ticks <= 0 || !(seconds >= 0.0)) {
      return;
    }
    const double cost = seconds * NanosecondsPerSecond / ticks;
    tickCost_ = tickCost_ == 0.0 ? cost : tickCost_ + (CostWeight * (cost - tickCost_));
    const auto tick = static_cast<double>(tickNanoseconds_);
    if (tickCost_ >= SpiralEnterShare * tick) {
      spiralling_ = true;
    } else if (tickCost_ < SpiralLeaveShare * tick) {
      spiralling_ = false;
    }
  }

  // Whether ticks are being dropped because they cost more than their time.
  [[nodiscard]] constexpr bool spiralling() const { return spiralling_; }

  static constexpr double SpiralEnterShare = 1.0;
  static constexpr double SpiralLeaveShare = 0.75;
  static constexpr double SpiralLogicShare = 0.5;
  static constexpr double CostWeight = 0.25;

  // The ticks the last advance owed but dropped because they cost more than their time.
  [[nodiscard]] constexpr std::int64_t droppedTicks() const { return droppedTicks_; }

  // The time the last advance took in, after the cap: how far the logic's timeline moved, the part
  // of a tick still to come included. What is drawn between ticks (animations, fades) moves on by
  // this, not by the frame's real time, so a stall or a slow machine never takes the drawing ahead
  // of the logic, and a fast display moves both by the same.
  [[nodiscard]] constexpr double takenSeconds() const {
    return static_cast<double>(takenNanoseconds_) / NanosecondsPerSecond;
  }

  // Forgets the time not yet run, after a pause the logic must not catch up on (a game that took
  // a while to load).
  constexpr void reset() {
    accumulated_ = 0;
    takenNanoseconds_ = 0;
    droppedTicks_ = 0;
  }

  // How far the current moment is between the last tick and the next one, from 0 to 1.
  [[nodiscard]] constexpr double alpha() const {
    return static_cast<double>(accumulated_) / static_cast<double>(tickNanoseconds_);
  }

  [[nodiscard]] constexpr double tickSeconds() const {
    return static_cast<double>(tickNanoseconds_) / NanosecondsPerSecond;
  }

private:
  static constexpr double NanosecondsPerSecond = 1e9;

  // Time is kept in whole nanoseconds: adding and subtracting doubles drifts, and a frame of
  // exactly N ticks would sometimes run N - 1.
  static constexpr std::int64_t toNanoseconds(double seconds) {
    const double nanoseconds = seconds * NanosecondsPerSecond;
    return static_cast<std::int64_t>(nanoseconds < 0.0 ? nanoseconds - 0.5 : nanoseconds + 0.5);
  }

  std::int64_t tickNanoseconds_;
  std::int64_t maxFrameNanoseconds_;
  std::int64_t accumulated_ = 0;
  std::int64_t droppedTicks_ = 0;
  std::int64_t takenNanoseconds_ = 0;
  double tickCost_ = 0.0;
  bool spiralling_ = false;
};

} // namespace dwe::core
