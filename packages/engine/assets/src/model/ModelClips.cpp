#include <AssetsSpeciesSounds.hpp>
#include <CoreMath.hpp>
#include <CoreNumberText.hpp>
#include <CoreYaml.hpp>

#include <cgltf.h>

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include "model/GltfFields.hpp"
#include "model/ModelReader.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;

// extras.loops[].count as dwx writes it: the original's byte, where 0xFF means forever.
constexpr std::uint32_t ExtrasLoopForever = 0xFF;
constexpr auto MaxCount = std::numeric_limits<std::uint32_t>::max();

core::Result<AnimationLoop> readClipLoop(const YamlNode& loop, const std::string& owner) {
  if (!loop.isMapping()) {
    return core::fail(std::format("{}: every extras.loops entry must be an object", owner));
  }
  const auto first = extrasNumber(loop, "firstTick", MaxCount, owner);
  const auto last = extrasNumber(loop, "lastTick", MaxCount, owner);
  const auto count = extrasNumber(loop, "count", ExtrasLoopForever, owner);
  for (const auto* result : {&first, &last, &count}) {
    if (!*result) {
      return std::unexpected{result->error()};
    }
  }
  const std::optional<std::uint32_t> firstTick = *first;
  const std::optional<std::uint32_t> lastTick = *last;
  const std::optional<std::uint32_t> loopCount = *count;
  if (!firstTick || !lastTick || !loopCount) {
    return core::fail(std::format("{}: a loop needs firstTick, lastTick and count", owner));
  }
  return AnimationLoop{.firstTick = *firstTick,
                       .lastTick = *lastTick,
                       .count = *loopCount == ExtrasLoopForever ? std::nullopt : loopCount};
}

core::Result<void> readClipLoops(const YamlNode& node, AnimationClip& clip,
                                 const std::string& owner) {
  const YamlNode* loops = node.find("loops");
  if (loops == nullptr) {
    return {};
  }
  if (!loops->isSequence()) {
    return core::fail(std::format("{}: extras.loops must be a list", owner));
  }
  for (const YamlNode& loop : loops->items()) {
    auto read = readClipLoop(loop, owner);
    if (!read) {
      return std::unexpected{read.error()};
    }
    clip.loops.push_back(*read);
  }
  return {};
}

// extras.sounds[].sound given as a species sound's key (AssetsSpeciesSounds.hpp) instead of a bank
// and a value: nothing for a number.
core::Result<std::optional<ClipSound>> namedClipSound(const YamlNode& sound,
                                                      const std::string& owner) {
  const YamlNode* key = sound.find("sound");
  if (key == nullptr || !key->isScalar() || core::wholeNumber<std::uint32_t>(key->text())) {
    return std::nullopt;
  }
  const SpeciesSoundEvent* event = findSpeciesSoundEvent(key->text());
  if (event == nullptr) {
    return core::fail(std::format("{}: no species sound is named {}", owner, key->text()));
  }
  if (sound.find("bank") != nullptr) {
    return core::fail(std::format("{}: the sound {} takes no bank", owner, key->text()));
  }
  return ClipSound{.tick = 0, .bank = event->slot, .sound = event->value};
}

core::Result<ClipSound> readClipSound(const YamlNode& sound, const AnimationClip& clip,
                                      const std::string& owner) {
  constexpr std::uint32_t MaxByte = 0xFF;
  if (!sound.isMapping()) {
    return core::fail(std::format("{}: every extras.sounds entry must be an object", owner));
  }
  const auto tick = extrasNumber(sound, "tick", MaxCount, owner);
  if (!tick) {
    return std::unexpected{tick.error()};
  }
  auto named = namedClipSound(sound, owner);
  if (!named) {
    return std::unexpected{named.error()};
  }
  std::optional<ClipSound> read = *named;
  if (!read) {
    const auto bank = extrasNumber(sound, "bank", MaxByte, owner);
    const auto value = extrasNumber(sound, "sound", MaxByte, owner);
    for (const auto* result : {&bank, &value}) {
      if (!*result) {
        return std::unexpected{result->error()};
      }
    }
    if (*bank && *value) {
      read = ClipSound{.tick = 0,
                       .bank = static_cast<std::uint8_t>(**bank),
                       .sound = static_cast<std::uint8_t>(**value)};
    }
  }
  if (!*tick || !read) {
    return core::fail(
        std::format("{}: a sound needs tick and either a sound key or bank and sound", owner));
  }
  if (clip.tickCount != 0 && **tick >= clip.tickCount) {
    return core::fail(std::format("{}: the sound at tick {} is outside its {} ticks", owner, **tick,
                                  clip.tickCount));
  }
  read->tick = **tick;
  return *read;
}

core::Result<void> readClipSounds(const YamlNode& node, AnimationClip& clip,
                                  const std::string& owner) {
  const YamlNode* sounds = node.find("sounds");
  if (sounds == nullptr) {
    return {};
  }
  if (!sounds->isSequence()) {
    return core::fail(std::format("{}: extras.sounds must be a list", owner));
  }
  for (const YamlNode& sound : sounds->items()) {
    auto read = readClipSound(sound, clip, owner);
    if (!read) {
      return std::unexpected{read.error()};
    }
    clip.sounds.push_back(*read);
  }
  std::ranges::stable_sort(clip.sounds, {}, &ClipSound::tick);
  return {};
}

core::Result<void> readClipTicks(const YamlNode& node, AnimationClip& clip,
                                 const std::string& owner) {
  constexpr std::uint32_t MaxTicksPerSecond = 1000;
  const auto id = extrasNumber(node, "id", MaxCount, owner);
  const auto ticksPerSecond = extrasNumber(node, "ticksPerSecond", MaxTicksPerSecond, owner);
  const auto tickCount = extrasNumber(node, "tickCount", MaxCount, owner);
  const auto frameCount = extrasNumber(node, "frameCount", MaxCount, owner);
  const auto rootMotionNode = extrasNumber(node, "rootMotionNode", MaxCount, owner);
  const auto endsInLoop = extrasFlag(node, "endsInLoop", owner);
  for (const auto* result : {&id, &ticksPerSecond, &tickCount, &frameCount, &rootMotionNode}) {
    if (!*result) {
      return std::unexpected{result->error()};
    }
  }
  if (!endsInLoop) {
    return std::unexpected{endsInLoop.error()};
  }
  clip.id = *id;
  clip.ticksPerSecond = ticksPerSecond->value_or(0);
  clip.tickCount = tickCount->value_or(0);
  clip.frameCount = frameCount->value_or(0);
  clip.rootMotionNode = *rootMotionNode;
  clip.endsInLoop = *endsInLoop;
  return {};
}

core::Result<void> readClipExtras(const cgltf_animation& animation, AnimationClip& clip,
                                  const std::string& owner) {
  auto extras = parseExtras(animation.extras, owner);
  if (!extras) {
    return std::unexpected{extras.error()};
  }
  if (!*extras) {
    return {};
  }
  const YamlNode& node = **extras;
  if (auto result = readClipTicks(node, clip, owner); !result) {
    return result;
  }
  if (auto result = readClipLoops(node, clip, owner); !result) {
    return result;
  }
  return readClipSounds(node, clip, owner);
}

core::Result<void> checkLoops(const AnimationClip& clip, const std::string& owner) {
  for (const AnimationLoop& loop : clip.loops) {
    if (loop.firstTick > loop.lastTick || loop.lastTick >= clip.tickCount) {
      return core::fail(std::format("{}: the loop {}..{} is outside its {} ticks", owner,
                                    loop.firstTick, loop.lastTick, clip.tickCount));
    }
  }
  return {};
}

core::Result<void> setRepeat(AnimationClip& clip, std::size_t nodeCount, const std::string& owner) {
  if (clip.rootMotionNode && *clip.rootMotionNode >= nodeCount) {
    return core::fail(std::format("{}: extras.rootMotionNode is not a node", owner));
  }
  if (clip.ticksPerSecond == 0) {
    if (clip.endsInLoop || !clip.loops.empty()) {
      return core::fail(std::format("{}: loops in ticks need extras.ticksPerSecond", owner));
    }
    return {};
  }
  if (clip.tickCount == 0) {
    return core::fail(std::format("{}: extras.tickCount must not be 0", owner));
  }
  // A clip may hold the rest pose without any channel: its ticks still give its length.
  const auto tps = static_cast<float>(clip.ticksPerSecond);
  clip.duration = std::max(clip.duration, static_cast<float>(clip.tickCount - 1) / tps);
  if (auto checked = checkLoops(clip, owner); !checked || !clip.endsInLoop) {
    return checked;
  }
  if (clip.loops.empty() || clip.loops.back().lastTick != clip.tickCount - 1) {
    return core::fail(std::format(
        "{}: it ends in a loop, but its last loop does not end at its last tick", owner));
  }
  const AnimationLoop& loop = clip.loops.back();
  clip.repeat = ClipRepeat{.start = static_cast<float>(loop.firstTick) / tps,
                           .end = static_cast<float>(loop.lastTick) / tps,
                           .gap = 1.0F / tps};
  return {};
}

// The path a channel animates and how many components its values have; nullopt for morph target
// weights, which the models do not have.
core::Result<std::optional<std::size_t>> readChannelPath(const cgltf_animation_channel& channel,
                                                         AnimationChannel& out,
                                                         const std::string& owner) {
  switch (channel.target_path) {
  case cgltf_animation_path_type_translation:
    out.path = ChannelPath::Translation;
    return 3;
  case cgltf_animation_path_type_rotation:
    out.path = ChannelPath::Rotation;
    return 4;
  case cgltf_animation_path_type_scale:
    out.path = ChannelPath::Scale;
    return 3;
  case cgltf_animation_path_type_weights:
    return std::nullopt;
  default:
    return core::fail(std::format("{}: unknown target path", owner));
  }
}

core::Result<void> readInterpolation(const cgltf_animation_sampler& sampler, AnimationChannel& out,
                                     const std::string& owner) {
  switch (sampler.interpolation) {
  case cgltf_interpolation_type_linear:
    out.interpolation = Interpolation::Linear;
    return {};
  case cgltf_interpolation_type_step:
    out.interpolation = Interpolation::Step;
    return {};
  default:
    return core::fail(std::format("{}: only LINEAR and STEP interpolation are supported", owner));
  }
}

core::Result<void> readKeyframes(const cgltf_animation_sampler& sampler, AnimationChannel& out,
                                 const std::string& owner) {
  auto times = readFloats(sampler.input, owner + " times");
  if (!times) {
    return std::unexpected{times.error()};
  }
  float previous = -1.0F;
  for (const glm::vec4& time : *times) {
    if (time.x < 0.0F || time.x <= previous) {
      return core::fail(std::format("{}: its keyframe times must increase from 0", owner));
    }
    previous = time.x;
    out.times.push_back(time.x);
  }
  auto values = readFloats(sampler.output, owner + " values");
  if (!values) {
    return std::unexpected{values.error()};
  }
  out.values = std::move(*values);
  if (out.path != ChannelPath::Rotation) {
    return {};
  }
  for (glm::vec4& q : out.values) {
    const float length = glm::length(q);
    if (length < 0.5F) {
      return core::fail(std::format("{}: a rotation is not a unit quaternion", owner));
    }
    q /= length;
  }
  return {};
}

// Reads a model's animations within the model's keyframe budget.
class ClipReader {
public:
  ClipReader(const cgltf_data& data, ModelData& model) : data_(&data), model_(&model) {}

  core::Result<void> readClips();

private:
  // A channel read, or nullopt for one that animates morph target weights: glTF has them, the
  // models do not, so such channels are dropped.
  core::Result<std::optional<AnimationChannel>> readChannel(const cgltf_animation_channel& channel,
                                                            const std::string& owner);
  core::Result<AnimationClip> readClip(const cgltf_animation& animation, const std::string& owner);

  const cgltf_data* data_;
  ModelData* model_;
  std::size_t keyframes_ = 0;
};

core::Result<void> ClipReader::readClips() {
  for (cgltf_size a = 0; a < data_->animations_count; ++a) {
    auto clip = readClip(data_->animations[a], std::format("animation {}", a));
    if (!clip) {
      return std::unexpected{clip.error()};
    }
    model_->clips.push_back(std::move(*clip));
  }
  return {};
}

core::Result<AnimationClip> ClipReader::readClip(const cgltf_animation& animation,
                                                 const std::string& owner) {
  AnimationClip clip;
  clip.name = animation.name != nullptr ? animation.name : "";
  if (auto result = readClipExtras(animation, clip, owner); !result) {
    return std::unexpected{result.error()};
  }
  for (cgltf_size c = 0; c < animation.channels_count; ++c) {
    auto channel = readChannel(animation.channels[c], std::format("{} channel {}", owner, c));
    if (!channel) {
      return std::unexpected{channel.error()};
    }
    if (!*channel) {
      continue;
    }
    clip.duration = std::max(clip.duration, (*channel)->times.back());
    clip.channels.push_back(std::move(**channel));
  }
  if (auto result = setRepeat(clip, model_->nodes.size(), owner); !result) {
    return std::unexpected{result.error()};
  }
  return clip;
}

core::Result<std::optional<AnimationChannel>>
ClipReader::readChannel(const cgltf_animation_channel& channel, const std::string& owner) {
  if (channel.target_node == nullptr) {
    return core::fail(std::format("{}: it has no target node", owner));
  }
  AnimationChannel out;
  out.node = indexIn(channel.target_node, data_->nodes);
  const auto components = readChannelPath(channel, out, owner);
  if (!components) {
    return std::unexpected{components.error()};
  }
  if (!*components) {
    return std::nullopt;
  }
  const cgltf_animation_sampler& sampler = *channel.sampler;
  if (auto result = readInterpolation(sampler, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  if (sampler.input->type != cgltf_type_scalar || sampler.input->count == 0 ||
      sampler.output->count != sampler.input->count ||
      cgltf_num_components(sampler.output->type) != **components) {
    return core::fail(std::format("{}: its keyframe times and values do not match", owner));
  }
  if (sampler.input->count > MaxModelKeyframes - keyframes_) {
    return core::fail(
        std::format("{}: more than {} keyframes in the model", owner, MaxModelKeyframes));
  }
  keyframes_ += sampler.input->count;
  if (auto result = readKeyframes(sampler, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  return out;
}

} // namespace

core::Result<void> readModelClips(const cgltf_data& data, ModelData& model) {
  return ClipReader{data, model}.readClips();
}

} // namespace dwe::assets
