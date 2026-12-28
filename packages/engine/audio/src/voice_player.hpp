#pragma once

#include <AudioClip.hpp>
#include <AudioMixing.hpp>
#include <AudioVoice.hpp>

#include <cstdint>
#include <span>

#include "envelope.hpp"
#include "orders.hpp"
#include "voices/ClipCursor.hpp"

namespace dwe::audio {

// How loud a voice is in each output channel.
struct StereoGains {
  float left = 0.0F;
  float right = 0.0F;
};

// Constant power, for a mono clip, is -3 dB per side in the centre. Balance keeps both sides whole
// there: a stereo clip's, and the sound chip's for the voices of a bank.
enum class PanLaw : std::uint8_t { ConstantPower, Balance };
[[nodiscard]] StereoGains panGains(float pan, PanLaw law);

// One voice on the audio thread: where it is in its clip, how fast it moves and how loud it is.
class VoicePlayer {
public:
  enum class State : std::uint8_t {
    Idle,
    Playing,
    // Done, but the game has not been told yet.
    Ended,
  };

  void start(const PlayOrder& order);
  void stop();
  // Ramps the voice to a new gain or pan.
  void setLoudness(const LoudnessOrder& order);
  void release();

  // Adds the voice to frames (interleaved stereo), scaled by its bus's gain at each frame, and its
  // reverb send to send, which is as long.
  void mixInto(std::span<float> frames, std::span<float> send,
               std::span<const float> busGains) noexcept;

  [[nodiscard]] State state() const { return state_; }
  [[nodiscard]] VoiceId voice() const { return voice_; }
  [[nodiscard]] Bus bus() const { return bus_; }
  // The clip frame the voice has reached; with a loop it wraps back into the loop.
  [[nodiscard]] std::uint64_t playedFrames() const { return cursor_.playedFrames(); }

private:
  void advance();

  State state_ = State::Idle;
  VoiceId voice_;
  Bus bus_ = Bus::Effects;
  // Its pan and the request's gain, each with the one it ramps to.
  struct Loudness {
    StereoGains pan;
    StereoGains panTarget;
    float gain = 1.0F;
    float target = 1.0F;
  };
  Loudness loudness_;
  float reverbSend_ = 0.0F;
  ClipCursor cursor_;
  bool stopping_ = false;
  float fade_ = 1.0F;
  bool enveloped_ = false;
  Envelope envelope_;
};

} // namespace dwe::audio
