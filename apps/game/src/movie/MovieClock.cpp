#include "movie/MovieClock.hpp"

#include <AudioClip.hpp>
#include <CoreLog.hpp>
#include <MoviePlayer.hpp>

#include <cmath>
#include <memory>
#include <utility>

namespace dwe::app {

void MovieClock::start(const assets::VirtualFileSystem& files, const std::string& file) {
  clock_ = 0.0;
  elapsed_ = 0.0;
  loggedDrift_ = 0.0;
  auto sound = video::MoviePlayer::loadSound(files, file);
  if (!sound) {
    core::logWarning("movie '{}' plays without sound: {}", file, sound.error().message);
    return;
  }
  if (!*sound) {
    return;
  }
  soundRate_ = (*sound)->sampleRate;
  auto clip = std::make_shared<const audio::Clip>(audio::Clip{.sampleRate = (*sound)->sampleRate,
                                                              .channels = (*sound)->channels,
                                                              .pcm = std::move((*sound)->pcm),
                                                              .loop = std::nullopt});
  auto voice = sound_->play({.clip = std::move(clip), .bus = audio::Bus::Music});
  if (voice) {
    voice_ = *voice;
  } else {
    core::logWarning("movie '{}' plays without sound: {}", file, voice.error().message);
  }
}

double MovieClock::advance(double frameSeconds, const std::string& file) {
  clock_ = after(frameSeconds);
  elapsed_ += frameSeconds;
  logDrift(file);
  return clock_;
}

// The sound leads: while it plays, the clock is its position; before it starts, or once it has
// ended or failed, game time moves the clock on from there.
double MovieClock::after(double frameSeconds) const {
  if (voice_ && soundRate_ > 0 && sound_->isActive(*voice_)) {
    const auto position = sound_->position(*voice_);
    return position ? static_cast<double>(*position) / soundRate_ : clock_;
  }
  return clock_ + frameSeconds;
}

// How far the sound's clock is from the frames' time, logged when it moves by DriftStep: the
// sound leads, so a growing gap is the game falling behind.
void MovieClock::logDrift(const std::string& file) {
  constexpr double DriftStep = 0.1;
  const double drift = clock_ - elapsed_;
  if (std::abs(drift - loggedDrift_) >= DriftStep) {
    loggedDrift_ = drift;
    core::logDebug("[port:movie] MOV_playMovie (mov.c:256): '{}' sound clock {:.2f} s, game time "
                   "{:.2f} s, drift {:+.2f} s",
                   file, clock_, elapsed_, drift);
  }
}

void MovieClock::stop() {
  if (voice_) {
    sound_->stop(*voice_);
    voice_.reset();
  }
  soundRate_ = 0;
}

} // namespace dwe::app
