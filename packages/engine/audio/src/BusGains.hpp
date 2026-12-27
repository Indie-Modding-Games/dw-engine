#pragma once

#include <AudioMixing.hpp>

#include <array>
#include <cstddef>
#include <span>
#include <utility>

namespace dwe::audio {

// The nature's loops are made at -23 LUFS, 5 dB and more under the songs, so that none clips: its
// bus lifts them, 6 dB at the full volume.
inline constexpr float NatureLift = 2.0F;

// The volumes on their way to what the game asked for, and what they make of each bus's gain, frame
// by frame, in the pass being mixed.
class BusGains {
public:
  void set(VolumeControl control, float volume) {
    volumes_[std::to_underlying(control)].target = volume;
  }
  // Moves every volume over the frames of a pass.
  void ramp(std::size_t frameCount) noexcept;

  // The master volume is in it.
  [[nodiscard]] std::span<const float> bus(Bus bus) const {
    return buses_[std::to_underlying(bus)];
  }
  // The song's, over its bus's.
  [[nodiscard]] std::span<const float> song() const { return song_; }
  // Whether the song is stepped back for the whole pass: it is silent and stays where it is.
  [[nodiscard]] bool songWaits() const { return songWaits_; }

private:
  // A volume as it sounds now and where it is going.
  struct Ramp {
    float current = 1.0F;
    float target = 1.0F;
  };

  std::array<Ramp, VolumeControlCount> volumes_{};
  std::array<std::array<float, MaxRenderFrames>, BusCount> buses_{};
  std::array<float, MaxRenderFrames> song_{};
  bool songWaits_ = false;
};

} // namespace dwe::audio
