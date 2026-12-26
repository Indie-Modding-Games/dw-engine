#include "ambience/NatureVoices.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace dwe::app {

namespace {

using game::ambience::AmbienceCall;
using game::ambience::AmbienceDirector;
using game::ambience::AmbienceLoop;
using game::ambience::AmbienceMoment;
using game::ambience::ClipState;

// A change of gain or side below this is not worth an order to the mixer.
constexpr float Unheard = 0.0005F;
// Two or three waves that overlap, and the animals over them.
constexpr std::size_t MostCalls = 6;
// A call whose clip takes longer than this to come is dropped.
constexpr double LongestWait = 3.0;

} // namespace

NatureVoices::~NatureVoices() {
  stop();
}

bool NatureVoices::heard() const {
  return audio_ != nullptr && audio_->volume(audio::VolumeControl::Nature) > 0.0F &&
         audio_->volume(audio::VolumeControl::Master) > 0.0F;
}

void NatureVoices::stop() {
  if (audio_ != nullptr) {
    for (const auto& [id, loop] : loops_) {
      audio_->stop(loop.voice);
    }
    for (const Call& call : calls_) {
      if (call.voice) {
        audio_->stop(*call.voice);
      }
    }
  }
  loops_.clear();
  calls_.clear();
  clips_.clear();
}

void NatureVoices::update(double seconds, const AmbienceMoment& moment,
                          AmbienceDirector& director) {
  clips_.update(seconds);
  director.update(seconds, moment, [this](const std::string& file) { return clips_.state(file); });
  playLoops(director);
  playCalls(seconds, director);
}

void NatureVoices::playLoops(const AmbienceDirector& director) {
  std::erase_if(loops_, [&](const auto& item) {
    const bool gone = !std::ranges::contains(director.loops(), item.first, &AmbienceLoop::id);
    if (gone) {
      audio_->stop(item.second.voice);
    }
    return gone || !audio_->isActive(item.second.voice);
  });
  for (const AmbienceLoop& loop : director.loops()) {
    const auto playing = loops_.find(loop.id);
    if (playing == loops_.end()) {
      const auto clip = clips_.clip(loop.file);
      if (clip == nullptr || loop.gain <= 0.0F) {
        continue;
      }
      if (const auto voice = audio_->play({.clip = clip,
                                           .bus = audio::Bus::Nature,
                                           .gain = loop.gain,
                                           .pan = loop.pan,
                                           .pitch = loop.pitch})) {
        loops_.emplace(loop.id, Loop{.voice = *voice, .gain = loop.gain, .pan = loop.pan});
      }
      continue;
    }
    Loop& now = playing->second;
    if (std::abs(loop.gain - now.gain) > Unheard || (loop.gain <= 0.0F && now.gain > 0.0F)) {
      now.gain = loop.gain;
      audio_->setGain(now.voice, loop.gain);
    }
    if (std::abs(loop.pan - now.pan) > Unheard) {
      now.pan = loop.pan;
      audio_->setPan(now.voice, loop.pan);
    }
  }
}

void NatureVoices::playCalls(double seconds, const AmbienceDirector& director) {
  for (const AmbienceCall& call : director.calls()) {
    if (calls_.size() < MostCalls) {
      calls_.push_back({.call = call, .voice = std::nullopt});
    }
  }
  const float share = director.sceneShare();
  std::erase_if(calls_, [&](Call& call) {
    if (call.voice) {
      audio_->setGain(*call.voice, call.call.gain * share);
      return !audio_->isActive(*call.voice);
    }
    const ClipState state = clips_.state(call.call.file);
    call.waited += seconds;
    if (state == ClipState::Loading) {
      return call.waited > LongestWait;
    }
    const auto voice = audio_->play({.clip = clips_.clip(call.call.file),
                                     .bus = audio::Bus::Nature,
                                     .gain = call.call.gain * share,
                                     .pan = call.call.pan});
    if (voice) {
      call.voice = *voice;
    }
    return !voice;
  });
}

} // namespace dwe::app
