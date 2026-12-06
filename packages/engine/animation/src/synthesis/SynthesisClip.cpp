#include "synthesis/SynthesisClip.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

#include "synthesis/SynthesisMath.hpp"

namespace dwe::animation::synthesis {

using assets::AnimationChannel;
using assets::AnimationClip;
using assets::ChannelPath;
using assets::NodeTransform;

namespace {

// anim.c: tickAnimation, instruction 0x4000: bank 4 is the entity's own species bank.
constexpr std::uint8_t SpeciesSoundBank = 4;
constexpr float RotationEpsilon = 1.0e-5F;
constexpr float TranslationEpsilon = 1.0e-3F;

const AnimationChannel* findChannel(const AnimationClip& clip, std::uint32_t node,
                                    ChannelPath path) {
  const auto found = std::ranges::find_if(clip.channels, [&](const AnimationChannel& channel) {
    return channel.node == node && channel.path == path;
  });
  return found != clip.channels.end() ? &*found : nullptr;
}

// Whether a node's rotation, translation or scale leaves the rest pose in any frame.
struct Changes {
  bool turns = false;
  bool moves = false;
  bool grows = false;
};

Changes changesOf(const Skeleton& target, const Frames& frames, std::uint32_t node) {
  Changes changes;
  for (const std::vector<NodeTransform>& pose : frames.poses) {
    const float dot = std::abs(glm::dot(pose[node].rotation, target.rest[node].rotation));
    changes.turns = changes.turns || 1.0F - dot > RotationEpsilon;
    changes.moves =
        changes.moves ||
        glm::length(pose[node].translation - target.rest[node].translation) > TranslationEpsilon;
    changes.grows =
        changes.grows || glm::length(pose[node].scale - target.rest[node].scale) > ScaleEpsilon;
  }
  return changes;
}

glm::vec4 valueOf(ChannelPath path, const NodeTransform& pose) {
  switch (path) {
  case ChannelPath::Rotation:
    return {pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w};
  case ChannelPath::Translation:
    return {pose.translation, 0.0F};
  case ChannelPath::Scale:
    return {pose.scale, 0.0F};
  }
  return {};
}

AnimationChannel channelOf(const Frames& frames, std::uint32_t node, ChannelPath path) {
  AnimationChannel out;
  out.node = node;
  out.path = path;
  out.times = frames.times;
  for (const std::vector<NodeTransform>& pose : frames.poses) {
    out.values.push_back(valueOf(path, pose[node]));
  }
  return out;
}

} // namespace

std::vector<float> timesOf(const AnimationClip& clip) {
  std::vector<float> times;
  for (const AnimationChannel& channel : clip.channels) {
    times.insert(times.end(), channel.times.begin(), channel.times.end());
  }
  std::ranges::sort(times);
  const auto [first, last] = std::ranges::unique(times);
  times.erase(first, last);
  if (times.empty()) {
    times.push_back(0.0F);
  }
  return times;
}

AnimationClip shellOf(const Skeleton& target, const AnimationClip& donorClip,
                      std::string_view donor, std::string_view how) {
  AnimationClip clip;
  clip.name = std::format("{} {} of {}", donorClip.name, how, donor);
  clip.id = donorClip.id;
  clip.duration = donorClip.duration;
  clip.ticksPerSecond = donorClip.ticksPerSecond;
  clip.tickCount = donorClip.tickCount;
  clip.frameCount = donorClip.frameCount;
  clip.loops = donorClip.loops;
  clip.endsInLoop = donorClip.endsInLoop;
  clip.repeat = donorClip.repeat;
  for (const assets::ClipSound& sound : donorClip.sounds) {
    if (sound.bank != SpeciesSoundBank) {
      clip.sounds.push_back(sound);
    }
  }
  const std::optional<std::uint32_t> donorRoot = donorClip.rootMotionNode;
  if (donorRoot && target.root) {
    clip.rootMotionNode = target.root;
    if (const AnimationChannel* root =
            findChannel(donorClip, *donorRoot, ChannelPath::Translation)) {
      AnimationChannel copy = *root;
      copy.node = *target.root;
      clip.channels.push_back(std::move(copy));
    }
  }
  return clip;
}

void writeChannels(const Skeleton& target, const Frames& frames, AnimationClip& clip) {
  for (std::uint32_t node = 0; node < target.rest.size(); ++node) {
    if (target.root && node == *target.root) {
      continue;
    }
    const Changes changes = changesOf(target, frames, node);
    if (changes.turns) {
      clip.channels.push_back(channelOf(frames, node, ChannelPath::Rotation));
    }
    if (changes.moves) {
      clip.channels.push_back(channelOf(frames, node, ChannelPath::Translation));
    }
    if (changes.grows) {
      clip.channels.push_back(channelOf(frames, node, ChannelPath::Scale));
    }
  }
}

} // namespace dwe::animation::synthesis
