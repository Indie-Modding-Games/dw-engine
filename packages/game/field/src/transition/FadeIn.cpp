#include <FadeIn.hpp>

#include <algorithm>
#include <utility>

#include "transition/FadeFrames.hpp"

namespace dwe::game::field {

void FadeIn::start(std::int32_t frames, bool holds) {
  held_ = false;
  seconds_ = 0.0F;
  frames_ = frames;
  holds_ = holds;
}

std::optional<std::int32_t> FadeIn::shadeNow() const {
  // fade.c: FADE_PROGRESS holds the running fade in's shade, or the one the last fade ended on.
  const TransitionRules& rules = bodies_->rules.transition;
  if (seconds_) {
    return fadeInShade(rules, std::min(fadeFrame(rules, *seconds_), frames_), frames_);
  }
  return progress_;
}

void FadeIn::hold(std::int32_t shade) {
  seconds_.reset();
  progress_ = shade;
  held_ = true;
}

bool FadeIn::takeHeld() {
  return std::exchange(held_, false);
}

void FadeIn::tick(float seconds) {
  if (!seconds_) {
    return;
  }
  *seconds_ += seconds;
  if (fadeFrame(bodies_->rules.transition, *seconds_) > frames_) {
    end();
  }
}

bool FadeIn::holdsPlayer(float seconds) {
  if (!seconds_) {
    return false;
  }
  // tamer.c: tamerTickChangeMap gives the player back control on the fade in's last frame
  // (FADE_IN_CURRENT reaching 20); fade.c: renderFadeIn still draws that frame and ends on the
  // next.
  *seconds_ += seconds;
  if (fadeFrame(bodies_->rules.transition, *seconds_) > frames_) {
    end();
    return false;
  }
  return coming() && holds_;
}

bool FadeIn::coming() const {
  return seconds_ && fadeFrame(bodies_->rules.transition, *seconds_) < frames_;
}

float FadeIn::darkness() const {
  const TransitionRules& rules = bodies_->rules.transition;
  if (seconds_) {
    return shadeDarkness(rules, fadeInShade(rules, fadeFrame(rules, *seconds_), frames_));
  }
  if (held_ && progress_) {
    return shadeDarkness(rules, *progress_);
  }
  return 0.0F;
}

void FadeIn::end() {
  progress_ = fadeInShade(bodies_->rules.transition, frames_, frames_);
  seconds_.reset();
}

} // namespace dwe::game::field
