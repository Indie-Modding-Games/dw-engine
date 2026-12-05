#include "GltfAnimation.hpp"

#include <ModelGltf.hpp>

#include <cstdint>
#include <format>
#include <string>
#include <vector>

namespace dwe::formats::model::gltf {

namespace {

std::string animationExtras(const Animation& animation) {
  std::string loops;
  for (const AnimationLoop& loop : animation.loops) {
    loops += std::format(R"({}{{"firstTick":{},"lastTick":{},"count":{}}})",
                         loops.empty() ? "" : ",", loop.firstTick, loop.lastTick, loop.count);
  }
  std::string moves;
  for (const TextureMove& move : animation.textureMoves) {
    moves += std::format(R"({}{{"tick":{},"src":[{},{}],"size":[{},{}],"dst":[{},{}]}})",
                         moves.empty() ? "" : ",", move.tick, move.srcX, move.srcY, move.width,
                         move.height, move.dstX, move.dstY);
  }
  std::string sounds;
  for (const SoundEvent& sound : animation.sounds) {
    sounds += std::format(R"({}{{"tick":{},"bank":{},"sound":{}}})", sounds.empty() ? "" : ",",
                          sound.tick, sound.bank, sound.sound);
  }
  return std::format(
      R"({{"id":{},"frameCount":{},"hasScale":{},"ticksPerSecond":{},"tickCount":{},)"
      R"("endsInLoop":{},"rootMotionNode":0,"loops":[{}],"textureMoves":[{}],"sounds":[{}]}})",
      animation.id, animation.frameCount, animation.hasScale, AnimationTicksPerSecond,
      animation.tickCount(), animation.endsInLoop, loops, moves, sounds);
}

// What a bone changes from its default during the animation.
struct BoneChanges {
  bool moves = false;
  bool turns = false;
  bool scales = false;
};

BoneChanges changesOf(const Animation& animation, std::size_t bone, const BonePose& rest) {
  BoneChanges changes;
  for (std::uint32_t t = 0; t < animation.tickCount(); ++t) {
    const BonePose& pose = animation.pose(t, bone);
    changes.moves = changes.moves || (bone == 0 ? animation.rootMotion[t] != Vec3{}
                                                : pose.location != rest.location);
    changes.turns = changes.turns || pose.rotation != rest.rotation;
    changes.scales = changes.scales || pose.scale != rest.scale;
  }
  return changes;
}

template <typename T>
void appendFloats(std::vector<float>& values, const T& from) {
  for (const double value : from) {
    values.push_back(static_cast<float>(value));
  }
}

std::vector<float> translations(const Animation& animation, std::size_t bone) {
  std::vector<float> values;
  for (std::uint32_t t = 0; t < animation.tickCount(); ++t) {
    appendFloats(values, bone == 0 ? toGltf(animation.rootMotion[t])
                                   : toGltf(animation.pose(t, bone).location));
  }
  return values;
}

std::vector<float> rotations(const Animation& animation, std::size_t bone) {
  std::vector<float> values;
  Quat previous = IdentityRotation;
  for (std::uint32_t t = 0; t < animation.tickCount(); ++t) {
    Quat q = toGltfRotation(animation.pose(t, bone).rotation);
    // Keep neighbours in the same hemisphere so that interpolation takes the short way.
    const double dot =
        (q[0] * previous[0]) + (q[1] * previous[1]) + (q[2] * previous[2]) + (q[3] * previous[3]);
    if (t > 0 && dot < 0.0) {
      q = {-q[0], -q[1], -q[2], -q[3]};
    }
    previous = q;
    appendFloats(values, q);
  }
  return values;
}

std::vector<float> scales(const Animation& animation, std::size_t bone) {
  std::vector<float> values;
  for (std::uint32_t t = 0; t < animation.tickCount(); ++t) {
    appendFloats(values, toGltfScale(animation.pose(t, bone).scale));
  }
  return values;
}

// The channels of one animation, all sampled at the same times.
struct ChannelSink {
  Document& document;
  AnimationInfo& info;
  std::size_t input = 0;

  void add(std::size_t bone, cgltf_animation_path_type path, const std::vector<float>& values,
           cgltf_type type) const {
    info.channels.push_back(
        {.input = input,
         .output = document.addAccessor(values, cgltf_component_type_r_32f, type, false),
         .node = bone,
         .path = path});
  }
};

} // namespace

void addAnimation(Document& document, const Animation& animation,
                  std::span<const BonePose> defaults) {
  AnimationInfo info{
      .name = animationName(animation.id), .channels = {}, .extras = animationExtras(animation)};
  const std::uint32_t ticks = animation.tickCount();
  std::vector<float> times(ticks);
  for (std::uint32_t t = 0; t < ticks; ++t) {
    times[t] = static_cast<float>(t) / static_cast<float>(AnimationTicksPerSecond);
  }
  const ChannelSink sink{
      .document = document,
      .info = info,
      .input = document.addAccessor(times, cgltf_component_type_r_32f, cgltf_type_scalar, true)};

  for (std::size_t bone = 0; bone < animation.boneCount; ++bone) {
    const BoneChanges changes = changesOf(animation, bone, defaults[bone]);
    if (changes.moves) {
      sink.add(bone, cgltf_animation_path_type_translation, translations(animation, bone),
               cgltf_type_vec3);
    }
    if (changes.turns) {
      sink.add(bone, cgltf_animation_path_type_rotation, rotations(animation, bone),
               cgltf_type_vec4);
    }
    if (changes.scales) {
      sink.add(bone, cgltf_animation_path_type_scale, scales(animation, bone), cgltf_type_vec3);
    }
  }
  document.animations.push_back(std::move(info));
}

} // namespace dwe::formats::model::gltf
