#include <dwe/animation/animation_player.hpp>
#include <dwe/animation/clip_sampling.hpp>
#include <dwe/core/log.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::animation {

namespace {

// Logs a bad timing once for the whole run: a clip played every frame would flood the log.
void warnOnce(std::atomic_flag& warned, const assets::AnimationClip* clip, std::string_view what,
              double value) {
  if (!warned.test_and_set()) {
    core::logWarning("animation: clip '{}' {} ({}): clamped; further ones are not logged",
                     clip != nullptr ? clip->name : std::string{}, what, value);
  }
}

std::atomic_flag badSpeedWarned;
std::atomic_flag badStepWarned;

} // namespace

float clampClipSpeed(float speed, const assets::AnimationClip* clip) {
  if (std::isfinite(speed) && speed >= 0.0F && speed <= MaxClipSpeed) {
    return speed;
  }
  warnOnce(badSpeedWarned, clip, "got a play speed outside 0..8", speed);
  return std::isfinite(speed) && speed > 0.0F ? MaxClipSpeed : (std::isnan(speed) ? 1.0F : 0.0F);
}

AnimationPlayer::AnimationPlayer(const assets::ModelData& model)
    : model_(&model), sampled_(model.nodes.size()), pose_(model.nodes.size()),
      nodeWorld_(model.nodes.size()), joints_(jointCount(model)) {
  restPose(model, pose_);
  computeJointMatrices(model, pose_, nodeWorld_, joints_);
}

bool AnimationPlayer::play(const assets::AnimationClip& clip, float fadeSeconds, float speed) {
  // Pointers into one array compare by their position in it; std::less orders any two pointers.
  const std::span<const assets::AnimationClip> own = model_->clips;
  if (own.empty() || std::less<>{}(&clip, own.data()) ||
      !std::less<>{}(&clip, own.data() + own.size())) {
    return false;
  }
  clip_ = &clip;
  time_ = 0.0;
  sounds_.clear();
  speed_ = clampClipSpeed(speed, clip_);
  fadeSeconds_ = std::max(fadeSeconds, 0.0F);
  fadeTime_ = 0.0F;
  if (fadeSeconds_ > 0.0F) {
    fadeFrom_ = pose_;
  }
  update();
  return true;
}

bool AnimationPlayer::play(std::uint32_t clipId, float fadeSeconds, float speed) {
  const assets::AnimationClip* clip = model_->findClip(clipId);
  if (clip == nullptr) {
    return false;
  }
  return play(*clip, fadeSeconds, speed);
}

glm::vec3 AnimationPlayer::advance(float seconds) {
  if (clip_ == nullptr) {
    return glm::vec3{0.0F};
  }
  if (!std::isfinite(seconds) || seconds < 0.0F) {
    warnOnce(badStepWarned, clip_, "got a step that is not a time", seconds);
    seconds = 0.0F;
  }
  const double step = static_cast<double>(seconds) * static_cast<double>(speed_);
  const glm::vec3 before = rootMotion(*model_, *clip_, time_);
  sounds_.clear();
  clipSounds(*clip_, time_, time_ + step, sounds_);
  time_ += step;
  fadeTime_ += seconds;
  update();
  return rootMotion(*model_, *clip_, time_) - before;
}

bool AnimationPlayer::finished() const {
  return clip_ != nullptr && !clip_->repeat && time_ >= static_cast<double>(clip_->duration);
}

std::uint64_t AnimationPlayer::passes() const {
  if (clip_ == nullptr) {
    return 0;
  }
  if (!clip_->repeat) {
    return finished() ? 1 : 0;
  }
  return locate(*clip_, time_).repeats;
}

bool AnimationPlayer::playedThrough() const {
  return clip_ != nullptr && time_ >= static_cast<double>(clip_->duration);
}

void AnimationPlayer::update() {
  if (clip_ == nullptr) {
    return;
  }
  if (fadeSeconds_ > 0.0F && fadeTime_ < fadeSeconds_) {
    sampleClip(*model_, *clip_, time_, sampled_);
    blendPoses(fadeFrom_, sampled_, fadeTime_ / fadeSeconds_, pose_);
  } else {
    sampleClip(*model_, *clip_, time_, pose_);
  }
  computeJointMatrices(*model_, pose_, nodeWorld_, joints_);
}

} // namespace dwe::animation
