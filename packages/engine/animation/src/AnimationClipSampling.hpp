#pragma once

#include <CoreMath.hpp>
#include <ModelData.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace dwe::animation {

// Where a moment of a clip falls in its keyframes. Past the end of a clip that repeats forever,
// time goes round its repeat; in the step from the repeat's end back to its start the pose blends
// the two.
struct ClipPosition {
  double seconds = 0.0; // the keyframe time to sample
  // When blend > 0, the keyframe time to blend towards (the repeat's start) and how far.
  double towards = 0.0;
  float blend = 0.0F;
  // How many times the repeat has gone round.
  std::uint64_t repeats = 0;
};

// The longest a clip may last; a longer one is cut to it.
inline constexpr float MaxClipSeconds = 600.0F;

// Puts right the timing of the clips a model carries, whoever made them (the loader checks a
// file's, but stand-ins and made clips skip it): a length that is no number, negative or longer
// than MaxClipSeconds; a repeat that is no number, runs backwards, ends past the clip or goes round
// in no time (it is dropped: the clip holds its last pose); a channel whose keyframes are no
// numbers or do not move forward in time (it is dropped). Returns one line per fix, for the log.
std::vector<std::string> repairClipTiming(assets::ModelData& model);

// Places a time since the clip started (seconds, from 0) in the clip. A clip that does not repeat
// holds its last pose.
ClipPosition locate(const assets::AnimationClip& clip, double seconds);

// The clip's sounds whose ticks its time runs through from `from` up to, not including, `to`
// (seconds since it started), appended to `out` in order: anim.c: tickAnimation plays a frame's
// sounds on the tick that leaves it. Past the end of a clip that repeats forever, its repeat's
// sounds play on every round; a clip without ticksPerSecond has none.
void clipSounds(const assets::AnimationClip& clip, double from, double to,
                std::vector<assets::ClipSound>& out);

// The pose of every node of the model at a time of the clip: the rest pose, with the clip's
// channels applied. The root motion node keeps its rest translation; its movement is rootMotion's.
// `pose` has one entry per node.
void sampleClip(const assets::ModelData& model, const assets::AnimationClip& clip, double seconds,
                std::span<assets::NodeTransform> pose);

// How far the clip's root motion has moved the entity after this time, counting every repeat, in
// the model's space as if the entity faced its rest direction. Zero for a clip without root motion.
glm::vec3 rootMotion(const assets::ModelData& model, const assets::AnimationClip& clip,
                     double seconds);

// The distance a repeat covers divided by its length: the ground speed, in units per second, at
// which a walk or run cycle's feet do not slide. Zero for a clip that does not repeat or has no
// root motion.
float repeatGroundSpeed(const assets::ModelData& model, const assets::AnimationClip& clip);

// The rest pose of every node.
void restPose(const assets::ModelData& model, std::span<assets::NodeTransform> pose);

// Mixes two poses node by node: `t` = 0 gives `from`, 1 gives `to`. Rotations take the short way.
void blendPoses(std::span<const assets::NodeTransform> from,
                std::span<const assets::NodeTransform> to, float t,
                std::span<assets::NodeTransform> out);

// The skinning matrices of a pose: each joint's model-space transform times its inverse bind
// matrix, one per joint of the skin (one identity matrix for a model without a skin). `out` has
// jointCount(model) entries; `nodeWorld`, one per node, is scratch for the nodes' model-space
// transforms, so that a player computing every frame allocates nothing.
void computeJointMatrices(const assets::ModelData& model,
                          std::span<const assets::NodeTransform> pose,
                          std::span<glm::mat4> nodeWorld, std::span<glm::mat4> out);

// How many joint matrices a model needs.
std::size_t jointCount(const assets::ModelData& model);

// The box in model space around the model at the start of the clip, or in its rest pose without
// one; an empty box at the origin for a model with no vertices.
struct PoseBox {
  glm::vec3 low{0.0F};
  glm::vec3 high{0.0F};
};
[[nodiscard]] PoseBox poseBox(const assets::ModelData& model, const assets::AnimationClip* clip);

} // namespace dwe::animation
