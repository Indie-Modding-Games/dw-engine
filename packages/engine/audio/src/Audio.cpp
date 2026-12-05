#include <Audio.hpp>
#include <CoreMessage.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "messages.hpp"
#include "orders.hpp"
#include "orders/AudioShared.hpp"

namespace dwe::audio {

namespace {

core::Result<void> checkRequest(const PlayRequest& request) {
  if (!request.clip) {
    return core::fail(std::string{messages::PlayNoClip});
  }
  if (auto playable = checkClip(*request.clip); !playable) {
    return std::unexpected{playable.error()};
  }
  if (std::isnan(request.pitch) || request.pitch < MinPitch || request.pitch > MaxPitch) {
    return core::fail(
        core::formatMessage(messages::PlayBadPitch, MinPitch, MaxPitch, request.pitch));
  }
  if (!std::isfinite(request.pan)) {
    return core::fail(core::formatMessage(messages::PlayBadPan, request.pan));
  }
  return {};
}

} // namespace

Audio::Audio(std::unique_ptr<Output> output)
    : shared_{std::make_unique<AudioShared>(std::move(output))} {}

Audio::Audio(Audio&&) noexcept = default;

Audio::~Audio() = default;

core::Result<VoiceId> Audio::play(const PlayRequest& request) {
  if (auto playable = checkRequest(request); !playable) {
    return std::unexpected{playable.error()};
  }
  OrderSender& orders = shared_->orders;
  if (!orders.reserve(1)) {
    return core::fail(core::formatMessage(messages::OrdersFull, CommandQueueCapacity));
  }
  const VoiceId voice = voices_.begin(request.clip);
  orders.send(PlayOrder{.voice = voice,
                        .clip = request.clip.get(),
                        .bus = request.bus,
                        .gain = clampedVolume(request.gain),
                        .pan = std::clamp(request.pan, -1.0F, 1.0F),
                        .pitch = request.pitch,
                        .envelope = request.envelope,
                        .reverbSend = clampedVolume(request.reverbSend)});
  return voice;
}

core::Result<std::vector<VoiceId>> Audio::playAll(std::span<const PlayRequest> requests) {
  for (const PlayRequest& request : requests) {
    if (auto playable = checkRequest(request); !playable) {
      return std::unexpected{playable.error()};
    }
  }
  if (!shared_->orders.reserve(requests.size())) {
    return core::fail(core::formatMessage(messages::OrdersFull, CommandQueueCapacity));
  }
  std::vector<VoiceId> voices;
  voices.reserve(requests.size());
  for (const PlayRequest& request : requests) {
    auto voice = play(request);
    if (!voice) {
      // Checked above, so this is a safety net: half an effect never plays.
      for (const VoiceId started : voices) {
        stop(started);
      }
      return std::unexpected{voice.error()};
    }
    voices.push_back(*voice);
  }
  return voices;
}

void Audio::stop(VoiceId voice) {
  if (voices_.isActive(voice)) {
    shared_->orders.send(StopOrder{.voice = voice});
  }
}

core::Result<void> Audio::playMusic(const MusicRequest& request) {
  if (!request.font || !request.song) {
    return core::fail(std::string{messages::MusicNoSong});
  }
  const std::uint64_t serial = music_.nextSerial();
  if (!shared_->orders.send(MusicOrder{.serial = serial,
                                       .synth = request.font->synth(),
                                       .song = request.song.get(),
                                       .loops = request.loops,
                                       .gain = clampedVolume(request.gain)})) {
    return core::fail(core::formatMessage(messages::MusicOrdersFull, CommandQueueCapacity));
  }
  music_.hold(serial, request.font, request.song);
  return {};
}

void Audio::stopMusic() {
  shared_->orders.send(MusicStopOrder{.serial = music_.nextSerial()});
}

void Audio::setVolume(VolumeControl control, float volume) {
  controls_.setVolume(shared_->orders, control, volume);
}

void Audio::setReverb(bool enabled) {
  controls_.setReverb(shared_->orders, enabled);
}

float Audio::volume(VolumeControl control) const {
  return controls_.volume(control);
}

bool Audio::isActive(VoiceId voice) const {
  return voices_.isActive(voice);
}

std::optional<std::uint64_t> Audio::position(VoiceId voice) const {
  if (voice.slot >= shared_->positions.size()) {
    return std::nullopt;
  }
  const std::uint64_t packed = shared_->positions[voice.slot].load(std::memory_order_relaxed);
  if (static_cast<std::uint32_t>(packed >> 32U) != voice.generation) {
    return std::nullopt;
  }
  return packed & 0xFFFF'FFFFU;
}

std::size_t Audio::activeVoiceCount() const {
  return voices_.activeCount();
}

void Audio::update(double seconds) {
  voices_.collectEnded(shared_->ends);
  music_.release(shared_->musicTaken.load(std::memory_order_acquire));
  shared_->orders.publish();
  shared_->orders.warnDropped();
  voices_.warnStolen();
  shared_->output->advance(seconds);
}

} // namespace dwe::audio
