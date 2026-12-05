#include <FadeOut.hpp>
#include <SceneComponents.hpp>

#include <utility>

#include "transition/FadeFrames.hpp"

namespace dwe::game::field {

void FadeOut::start(MapChange change, std::optional<std::int32_t> from) {
  from_ = from;
  leaving_ = std::move(change);
  seconds_ = 0.0F;
  walks_ = true;
  showsName_ = true;
  target_ = leaving_->map;
}

void FadeOut::scripted(bool showName) {
  walks_ = false;
  showsName_ = showName;
}

void FadeOut::reset() {
  leaving_.reset();
  seconds_ = 0.0F;
  target_.clear();
}

std::optional<MapChange> FadeOut::walk(float seconds) {
  // tamer.c: tamerTickChangeMap plays the walk animation while the screen fades out and tests no
  // collision: the root motion carries the player on the way it faces.
  entt::registry& registry = bodies_->world->registry();
  auto& transform = registry.get<scene::Transform>(bodies_->player);
  if (walks_) {
    transform.position +=
        assets::forwardOfYaw(transform.yaw) * (bodies_->rules.player.walkSpeed * seconds);
    registry.get<scene::AnimationIntent>(bodies_->player) = {.motion = scene::Motion::Walk,
                                                             .speedScale = 1.0F};
  } else {
    registry.get<scene::AnimationIntent>(bodies_->player) = {};
  }
  seconds_ += seconds;
  // The new map loads when FADE_OUT_CURRENT reaches 20.
  if (fadeFrame(bodies_->rules.transition, seconds_) >= bodies_->rules.transition.fadeOutFrames) {
    return std::exchange(leaving_, std::nullopt);
  }
  return std::nullopt;
}

bool FadeOut::takeWalked() {
  return std::exchange(walks_, true);
}

float FadeOut::darkness() const {
  const TransitionRules& rules = bodies_->rules.transition;
  return shadeDarkness(rules, fadeOutShade(rules, fadeFrame(rules, seconds_), from_));
}

bool FadeOut::nameShown(bool loading) const {
  // tamer.c: tamerTickChangeMap adds the name on frame 10 of the fade out and changeMap's frame
  // removes it.
  return showsName_ && ((leaving_ && fadeFrame(bodies_->rules.transition, seconds_) >=
                                         bodies_->rules.transition.nameFrame) ||
                        loading);
}

} // namespace dwe::game::field
