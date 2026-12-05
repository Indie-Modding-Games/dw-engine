#pragma once

#include <ModelData.hpp>

#include <string_view>
#include <vector>

#include "synthesis/SynthesisSkeleton.hpp"

namespace dwe::animation::synthesis {

// The clip being made: one pose per keyframe.
struct Frames {
  std::vector<float> times;
  std::vector<std::vector<assets::NodeTransform>> poses;
};

// The keyframe times of every channel of a clip, in order, once each.
[[nodiscard]] std::vector<float> timesOf(const assets::AnimationClip& clip);

// A new clip with the donor clip's id, timing, loops and root motion, and its sounds but the
// species bank's.
[[nodiscard]] assets::AnimationClip shellOf(const Skeleton& target,
                                            const assets::AnimationClip& donorClip,
                                            std::string_view donor, std::string_view how);

// Writes the frames as channels: a node whose rotation or translation leaves its rest pose gets a
// channel of it. The root motion node is the donor's root channel, copied as it is.
void writeChannels(const Skeleton& target, const Frames& frames, assets::AnimationClip& clip);

} // namespace dwe::animation::synthesis
