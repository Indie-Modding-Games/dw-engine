#include "show/VersusScoreShow.hpp"

#include <algorithm>

namespace dwe::game::tournament {

bool ScoreRows::tick() {
  switch (state_) {
  case 0:
    if (++offset_ == SlideFrames) {
      ++state_;
    }
    return false;
  case 1:
    if (++timer_ == FlashFrames) {
      ++state_;
      return true;
    }
    return false;
  case 2:
    if (--offset_ == 0) {
      ++state_;
      timer_ = 0;
    }
    return false;
  case 3:
    if (++timer_ == PauseFrames) {
      ++state_;
    }
    return false;
  case 4:
    if (++round_ == battles_) {
      ++state_;
    } else {
      state_ = 0;
      timer_ = 0;
    }
    return false;
  default:
    return ++timer_ == LastFrames;
  }
}

void VersusScoreShow::start(Moment moment) {
  moment_ = moment;
  rows_.restart();
  done_ = false;
  shown_ = 0;
  fadeOut_ = 0;
}

void VersusScoreShow::tick() {
  ++shown_;
  if (done_) {
    fadeOut_ = std::min(fadeOut_ + 1, fadeOutFrames());
    return;
  }
  if (rows_.tick()) {
    done_ = true;
  }
}

float VersusScoreShow::black() const {
  if (done_ && fadeOutFrames() > 0) {
    return std::min(1.0F, static_cast<float>(fadeOut_) / static_cast<float>(FadeFrames));
  }
  return std::max(0.0F, 1.0F - (static_cast<float>(shown_) / static_cast<float>(FadeFrames)));
}

} // namespace dwe::game::tournament
