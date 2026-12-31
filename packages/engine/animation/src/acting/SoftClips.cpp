#include "acting/SoftClips.hpp"

#include <AnimationClipSampling.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::animation::acting {

namespace {

constexpr double PosesPerSecond = 60.0;
// Of the bell curve the poses are averaged with.
constexpr double SoftSeconds = 0.045;

// The clip's poses as the game reads them, its travel left in them.
SoftClip readClip(const assets::ModelData& model, assets::AnimationClip clip) {
  clip.rootMotionNode.reset();
  SoftClip made;
  double from = 0.0;
  made.seconds = clip.duration;
  if (clip.repeat) {
    from = clip.repeat->start;
    made.seconds = static_cast<double>(clip.repeat->end) - from + clip.repeat->gap;
    made.repeats = true;
  }
  const auto count = std::max<std::size_t>(
      2, static_cast<std::size_t>(std::lround(made.seconds * PosesPerSecond)));
  const double steps = static_cast<double>(made.repeats ? count : count - 1);
  made.poses.assign(count, Pose(model.nodes.size()));
  for (std::size_t i = 0; i < count; ++i) {
    sampleClip(model, clip, from + (made.seconds * static_cast<double>(i) / steps), made.poses[i]);
  }
  return made;
}

std::vector<float> bellCurve() {
  const int reach = static_cast<int>(SoftSeconds * PosesPerSecond * 3.0);
  std::vector<float> weights;
  float sum = 0.0F;
  for (int i = -reach; i <= reach; ++i) {
    const double x = i / (SoftSeconds * PosesPerSecond);
    weights.push_back(static_cast<float>(std::exp(-0.5 * x * x)));
    sum += weights.back();
  }
  for (float& weight : weights) {
    weight /= sum;
  }
  return weights;
}

// The weighted mean of a node's transforms around a pose of the clip.
assets::NodeTransform softNode(const SoftClip& clip, std::size_t pose, std::size_t node,
                               const std::vector<float>& weights) {
  const auto count = static_cast<std::ptrdiff_t>(clip.poses.size());
  const auto reach = static_cast<std::ptrdiff_t>(weights.size() / 2);
  const glm::quat middle = clip.poses[pose][node].rotation;
  assets::NodeTransform sum{
      .translation = glm::vec3{0.0F}, .rotation = {0, 0, 0, 0}, .scale = glm::vec3{0.0F}};
  for (std::ptrdiff_t i = -reach; i <= reach; ++i) {
    std::ptrdiff_t from = static_cast<std::ptrdiff_t>(pose) + i;
    from = clip.repeats ? ((from % count) + count) % count
                        : std::clamp<std::ptrdiff_t>(from, 0, count - 1);
    const assets::NodeTransform& each = clip.poses[static_cast<std::size_t>(from)][node];
    const float weight = weights[static_cast<std::size_t>(i + reach)];
    sum.translation += each.translation * weight;
    sum.scale += each.scale * weight;
    sum.rotation += each.rotation * (glm::dot(each.rotation, middle) < 0.0F ? -weight : weight);
  }
  sum.rotation = glm::normalize(sum.rotation);
  return sum;
}

} // namespace

void SoftClip::sample(double at, Pose& out) const {
  const auto count = static_cast<double>(poses.size());
  const double turn = repeats ? at / std::max(seconds, 1e-6) : 0.0;
  const double place =
      repeats ? (turn - std::floor(turn)) * count : std::clamp(at * PosesPerSecond, 0.0, count - 1);
  const std::size_t from = static_cast<std::size_t>(place) % poses.size();
  const std::size_t to = repeats ? (from + 1) % poses.size() : std::min(from + 1, poses.size() - 1);
  blendPoses(poses[from], poses[to], static_cast<float>(place - std::floor(place)), out);
}

const SoftClip* SoftClips::find(std::uint32_t id) {
  if (const auto made = made_.find(id); made != made_.end()) {
    return &made->second;
  }
  const assets::AnimationClip* clip = model_->findClip(id);
  if (clip == nullptr) {
    return nullptr;
  }
  const SoftClip read = readClip(*model_, *clip);
  SoftClip soft = read;
  const std::vector<float> weights = bellCurve();
  for (std::size_t pose = 0; pose < read.poses.size(); ++pose) {
    for (std::size_t node = 0; node < model_->nodes.size(); ++node) {
      soft.poses[pose][node] = softNode(read, pose, node, weights);
    }
  }
  return &made_.emplace(id, std::move(soft)).first->second;
}

void mixPose(Pose& pose, const Pose& to, float weight, const std::vector<bool>& only) {
  for (std::size_t node = 0; node < pose.size(); ++node) {
    if (!only.empty() && !only[node]) {
      continue;
    }
    assets::NodeTransform& own = pose[node];
    own.translation = glm::mix(own.translation, to[node].translation, weight);
    own.rotation = glm::normalize(glm::slerp(own.rotation, to[node].rotation, weight));
    own.scale = glm::mix(own.scale, to[node].scale, weight);
  }
}

} // namespace dwe::animation::acting
