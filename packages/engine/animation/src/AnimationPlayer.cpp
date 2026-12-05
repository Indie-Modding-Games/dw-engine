#include <AnimationClipSampling.hpp>
#include <AnimationPlayer.hpp>

#include <cmath>
#include <functional>
#include <span>

namespace dwe::animation {

AnimationPlayer::AnimationPlayer(const assets::ModelData& model) : model_(&model), skin_(model) {}

bool AnimationPlayer::play(const assets::AnimationClip& clip, float fadeSeconds, float speed) {
  // Pointers into one array compare by their position in it; std::less orders any two pointers.
  const std::span<const assets::AnimationClip> own = model_->clips;
  if (own.empty() || std::less<>{}(&clip, own.data()) ||
      !std::less<>{}(&clip, own.data() + own.size())) {
    return false;
  }
  clock_.start(clip, speed);
  sounds_.clear();
  fade_.begin(fadeSeconds, skin_.nodes());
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
  const assets::AnimationClip* clip = clock_.clip();
  if (clip == nullptr) {
    return glm::vec3{0.0F};
  }
  seconds = clock_.checkedStep(seconds);
  const double before = clock_.time();
  const glm::vec3 rootBefore = rootMotion(*model_, *clip, before);
  clock_.advance(seconds);
  sounds_.clear();
  clipSounds(*clip, before, clock_.time(), sounds_);
  fade_.advance(seconds);
  update();
  return rootMotion(*model_, *clip, clock_.time()) - rootBefore;
}

bool AnimationPlayer::finished() const {
  return clock_.finished();
}

std::uint64_t AnimationPlayer::passes() const {
  return clock_.passes();
}

bool AnimationPlayer::playedThrough() const {
  return clock_.playedThrough();
}

void AnimationPlayer::update() {
  if (clock_.clip() == nullptr) {
    return;
  }
  fade_.sample(*model_, *clock_.clip(), clock_.time(), skin_.nodes());
  skin_.updateJoints(*model_);
}

} // namespace dwe::animation
