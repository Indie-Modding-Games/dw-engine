#pragma once

#include <ModelData.hpp>

#include <span>
#include <vector>

namespace dwe::animation {

// The blend from the pose a clip was started over to the clip's own.
class PoseFade {
public:
  // Starts a fade over `seconds` (none for zero or less) from this pose.
  void begin(float seconds, std::span<const assets::NodeTransform> from);
  void advance(float seconds) { time_ += seconds; }
  [[nodiscard]] bool running() const { return seconds_ > 0.0F && time_ < seconds_; }

  // Samples the clip at `time` into `pose`: blended with the pose the fade started from while it
  // lasts.
  void sample(const assets::ModelData& model, const assets::AnimationClip& clip, double time,
              std::span<assets::NodeTransform> pose);

private:
  float seconds_ = 0.0F;
  float time_ = 0.0F;
  std::vector<assets::NodeTransform> from_;
  std::vector<assets::NodeTransform> sampled_;
};

} // namespace dwe::animation
