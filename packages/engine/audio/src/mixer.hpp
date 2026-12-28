#pragma once

#include <AudioMixing.hpp>
#include <AudioOutput.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

#include "chip_reverb.hpp"
#include "mix/BusGains.hpp"
#include "music_player.hpp"
#include "orders.hpp"
#include "voice_player.hpp"

namespace dwe::audio {

// The audio thread's side: applies the game's orders at the start of each pass, mixes the voices
// into the buses and the buses into the output, and reports the voices that end. It never
// allocates, locks or logs.
class Mixer final : public MixSource {
public:
  // musicTaken receives the serial of each music order once applied: the music of every earlier
  // order is no longer played, so the game thread may free it.
  Mixer(OrderQueue& orders, EndQueue& ends, VoicePositions& positions,
        std::atomic<std::uint64_t>& musicTaken);

  void render(std::span<float> frames) noexcept override;

private:
  void applyOrders() noexcept;
  void apply(const PlayOrder& order) noexcept;
  void apply(const StopOrder& order) noexcept;
  void apply(const LoudnessOrder& order) noexcept;
  void apply(const VolumeOrder& order) noexcept;
  void apply(const MusicOrder& order) noexcept;
  void apply(const MusicStopOrder& order) noexcept;
  void apply(const ReverbOrder& order) noexcept;
  void renderPass(std::span<float> frames);
  void reportEnd(VoicePlayer& voice);

  OrderQueue& orders_;
  EndQueue& ends_;
  VoicePositions& positions_;
  std::atomic<std::uint64_t>& musicTaken_;
  MusicPlayer music_;
  std::array<VoicePlayer, MaxVoices> voices_{};
  BusGains gains_;
  // What the voices send to the chip's reverb in this pass, after their bus's gain.
  std::array<float, MaxRenderFrames * OutputChannels> reverbSend_{};
  ChipReverb reverb_;
  bool reverbOn_ = true;
};

} // namespace dwe::audio
