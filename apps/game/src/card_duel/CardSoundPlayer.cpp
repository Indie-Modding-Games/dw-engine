#include "card_duel/CardSoundPlayer.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <utility>

namespace dwe::app {

namespace {

using game::ambience::ClipState;

constexpr double SameSeconds = 0.06;
constexpr std::size_t MostVoices = 3;

} // namespace

void CardSoundPlayer::ask(const std::string& name) {
  if (!open_) {
    open();
  }
  const auto found = sounds_.find(name);
  if (found == sounds_.end() || found->second.clips.empty()) {
    return;
  }
  Sound& sound = found->second;
  if (sound.askedAt >= 0.0 && now_ - sound.askedAt < SameSeconds) {
    return;
  }
  sound.askedAt = now_;
  std::erase_if(voices_, [&](audio::VoiceId voice) { return !audio_->isActive(voice); });
  if (voices_.size() >= MostVoices) {
    audio_->stop(voices_.front());
    voices_.erase(voices_.begin());
  }
  const auto voice = audio_->play({.clip = sound.clips[sound.next++ % sound.clips.size()],
                                   .bus = audio::Bus::Effects,
                                   .gain = sound.volume});
  if (voice) {
    voices_.push_back(*voice);
  }
}

void CardSoundPlayer::open() {
  open_ = true;
  auto sounds = game::card_duel::loadCardSounds(*files_);
  if (!sounds) {
    core::logWarning("[card_duel] {}", sounds.error().message);
    return;
  }
  for (game::card_duel::CardSound& sound : *sounds) {
    waiting_.push_back(sound.name);
    sounds_.insert_or_assign(
        std::move(sound.name),
        Sound{.volume = sound.volume, .files = std::move(sound.files), .clips = {}});
  }
}

void CardSoundPlayer::update(double seconds) {
  now_ += seconds;
  if (waiting_.empty()) {
    return;
  }
  loader_.update(seconds);
  std::erase_if(waiting_, [&](const std::string& name) {
    Sound& sound = sounds_.find(name)->second;
    const auto loading =
        std::ranges::count(sound.files, ClipState::Loading,
                           [&](const std::string& file) { return loader_.state(file); });
    if (loading > 0) {
      return false;
    }
    for (const std::string& file : sound.files) {
      if (auto clip = loader_.clip(file)) {
        sound.clips.push_back(std::move(clip));
      }
    }
    return true;
  });
  if (waiting_.empty()) {
    loader_.clear();
  }
}

} // namespace dwe::app
