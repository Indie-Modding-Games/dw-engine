#pragma once

#include <ModelData.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::animation {

// The fastest a clip plays: eight times its own pace.
inline constexpr float MaxClipSpeed = 8.0F;

// A play speed within 0..MaxClipSpeed: one past it (a ground speed over a cycle that barely moves)
// is clamped, and one that is no number plays at 1.
[[nodiscard]] float clampClipSpeed(float speed);

// Where a player is in its clip and how fast it goes: the time, the speed, and the warning, once,
// for a speed or a step that is no time (once for each clock).
class ClipClock {
public:
  // Starts the clip from its beginning, at this speed.
  void start(const assets::AnimationClip& clip, float speed);
  void setSpeed(float speed);
  // A step in seconds that is a time: one that is not is logged once and counts as none.
  [[nodiscard]] float checkedStep(float seconds);
  // Moves time on by a step of seconds at the clock's speed.
  void advance(float seconds);

  [[nodiscard]] const assets::AnimationClip* clip() const { return clip_; }
  // Seconds of clip time since start().
  [[nodiscard]] double time() const { return time_; }
  [[nodiscard]] bool finished() const;
  [[nodiscard]] std::uint64_t passes() const;
  [[nodiscard]] bool playedThrough() const;

private:
  // Logs a bad timing once for this clock: a clip played every frame would flood the log.
  void warnOnce(bool& warned, std::string_view what, double value) const;

  const assets::AnimationClip* clip_ = nullptr;
  double time_ = 0.0;
  float speed_ = 1.0F;
  bool badSpeedWarned_ = false;
  bool badStepWarned_ = false;
};

} // namespace dwe::animation
