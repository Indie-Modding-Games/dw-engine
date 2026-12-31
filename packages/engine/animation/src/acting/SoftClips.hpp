#pragma once

#include <CoreMath.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "acting/Skeleton.hpp"

namespace dwe::animation::acting {

// A clip at 60 poses a second with its corners rounded. One that repeats holds one round of it.
struct SoftClip {
  double seconds = 0.0;
  bool repeats = false;
  std::vector<Pose> poses;

  // The pose at a second: a clip that repeats goes round, the others hold their ends.
  void sample(double at, Pose& out) const;
};

// The clips of a model, each softened the first time it is asked for.
class SoftClips {
public:
  explicit SoftClips(const assets::ModelData& model) : model_(&model) {}

  // Nothing when the model lacks the clip.
  const SoftClip* find(std::uint32_t id);

private:
  const assets::ModelData* model_;
  std::map<std::uint32_t, SoftClip> made_;
};

// Mixes `to` into `pose`, node by node; a node's weight is `weight` where `only` is empty or set.
// Past 1 it goes beyond.
void mixPose(Pose& pose, const Pose& to, float weight, const std::vector<bool>& only = {});

} // namespace dwe::animation::acting
