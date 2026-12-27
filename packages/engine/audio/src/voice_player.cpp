#include "voice_player.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

#include "voices/VolumeRamp.hpp"

namespace dwe::audio {

namespace {

constexpr float FadeStep =
    static_cast<float>(1.0 / (StopFadeSeconds * static_cast<double>(MixSampleRate)));

PanLaw panLawOf(bool enveloped, std::uint16_t channels) {
  return enveloped || channels == 2 ? PanLaw::Balance : PanLaw::ConstantPower;
}

} // namespace

StereoGains panGains(float pan, PanLaw law) {
  const float clamped = std::clamp(pan, -1.0F, 1.0F);
  if (law == PanLaw::Balance) {
    return {.left = std::min(1.0F, 1.0F - clamped), .right = std::min(1.0F, 1.0F + clamped)};
  }
  const float angle = (clamped + 1.0F) * std::numbers::pi_v<float> / 4.0F;
  return {.left = std::cos(angle), .right = std::sin(angle)};
}

void VoicePlayer::start(const PlayOrder& order) {
  state_ = State::Playing;
  voice_ = order.voice;
  bus_ = order.bus;
  const StereoGains sides =
      panGains(order.pan, panLawOf(order.envelope.has_value(), order.clip->channels));
  loudness_ = {.pan = sides, .panTarget = sides, .gain = order.gain, .target = order.gain};
  reverbSend_ = order.reverbSend;
  cursor_.start(*order.clip,
                static_cast<double>(order.clip->sampleRate) / static_cast<double>(MixSampleRate) *
                    static_cast<double>(order.pitch),
                order.envelope ? ClipCursor::Filter::Chip : ClipCursor::Filter::Linear);
  stopping_ = false;
  fade_ = 1.0F;
  enveloped_ = order.envelope.has_value();
  envelope_ = enveloped_ ? Envelope{*order.envelope} : Envelope{};
}

void VoicePlayer::stop() {
  stopping_ = true;
}

void VoicePlayer::setLoudness(const LoudnessOrder& order) {
  if (order.gain && std::isfinite(*order.gain)) {
    loudness_.target = std::clamp(*order.gain, 0.0F, 1.0F);
  }
  if (order.pan && std::isfinite(*order.pan)) {
    loudness_.panTarget = panGains(
        *order.pan, panLawOf(enveloped_, static_cast<std::uint16_t>(cursor_.lastChannel() + 1)));
  }
}

void VoicePlayer::release() {
  state_ = State::Idle;
  cursor_.clear();
}

void VoicePlayer::mixInto(std::span<float> frames, std::span<float> send,
                          std::span<const float> busGains) noexcept {
  const std::size_t frameCount = frames.size() / OutputChannels;
  const std::uint16_t lastChannel = cursor_.lastChannel();
  for (std::size_t i = 0; i < frameCount && state_ == State::Playing; ++i) {
    const float envelope = enveloped_ ? envelope_.advance() : 1.0F;
    loudness_.gain = rampToward(loudness_.gain, loudness_.target);
    loudness_.pan = {.left = rampToward(loudness_.pan.left, loudness_.panTarget.left),
                     .right = rampToward(loudness_.pan.right, loudness_.panTarget.right)};
    const float gain = busGains[i] * fade_ * envelope * loudness_.gain;
    const float left = cursor_.sample(0) * loudness_.pan.left * gain;
    const float right = cursor_.sample(lastChannel) * loudness_.pan.right * gain;
    frames[i * OutputChannels] += left;
    frames[(i * OutputChannels) + 1] += right;
    if (reverbSend_ > 0.0F) {
      send[i * OutputChannels] += left * reverbSend_;
      send[(i * OutputChannels) + 1] += right * reverbSend_;
    }
    advance();
  }
}

void VoicePlayer::advance() {
  if (!cursor_.advance() || (enveloped_ && envelope_.silentForGood())) {
    state_ = State::Ended;
  }
  if (stopping_) {
    fade_ -= FadeStep;
    if (fade_ <= 0.0F) {
      state_ = State::Ended;
    }
  }
}

} // namespace dwe::audio
