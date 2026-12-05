#include "player/PoseFade.hpp"

#include <AnimationClipSampling.hpp>

#include <algorithm>

namespace dwe::animation {

void PoseFade::begin(float seconds, std::span<const assets::NodeTransform> from) {
  seconds_ = std::max(seconds, 0.0F);
  time_ = 0.0F;
  if (seconds_ > 0.0F) {
    from_.assign(from.begin(), from.end());
  }
}

void PoseFade::sample(const assets::ModelData& model, const assets::AnimationClip& clip,
                      double time, std::span<assets::NodeTransform> pose) {
  if (seconds_ > 0.0F && time_ < seconds_) {
    sampled_.resize(model.nodes.size());
    sampleClip(model, clip, time, sampled_);
    blendPoses(from_, sampled_, time_ / seconds_, pose);
  } else {
    sampleClip(model, clip, time, pose);
  }
}

} // namespace dwe::animation
