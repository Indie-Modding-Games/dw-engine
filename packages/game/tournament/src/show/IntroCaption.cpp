#include "show/IntroCaption.hpp"

#include <algorithm>
#include <cstddef>

namespace dwe::game::tournament {

void IntroCaption::start() {
  frames_ = 4;
  shown_ = 0;
  y_ = 68;
  stats_.reset();
}

void IntroCaption::close() {
  stats_.reset();
  counting_ = false;
}

IntroCaption::Name IntroCaption::tickName(std::int32_t length) {
  ++frames_;
  Name name = Name::Coming;
  if (length == shown_ && step_ == 3) {
    name = y_ >= -71 ? Name::Rising : Name::Up;
    if (name == Name::Rising) {
      y_ -= 28;
    }
  }
  // STD_renderIntroName: a letter every 4 frames, each growing in over 3.
  if (frames_ % 4 == 0) {
    if (shown_ < length) {
      ++shown_;
      step_ = 0;
    }
  } else if (step_ != 3) {
    ++step_;
  }
  return name;
}

void IntroCaption::openStats() {
  if (!stats_) {
    stats_ = Stats{-100, -100, -10, -10, -10, -10};
  }
}

void IntroCaption::tickStats(const Stats& real) {
  counting_ = false;
  if (!stats_) {
    return;
  }
  // STD_tickIntroStats: 200 a frame for HP and MP, 20 for the others, up to the fighter's.
  for (std::size_t i = 0; i < stats_->size(); ++i) {
    stats_->at(i) = std::min(stats_->at(i) + (i < 2 ? 200 : 20), real.at(i));
  }
  counting_ = !counted(real);
}

} // namespace dwe::game::tournament
