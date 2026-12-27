#include "mix/BusGains.hpp"

#include "voices/VolumeRamp.hpp"

namespace dwe::audio {

namespace {

constexpr std::size_t busVolume(Bus bus) {
  switch (bus) {
  case Bus::Music:
    return std::to_underlying(VolumeControl::Music);
  case Bus::Nature:
    return std::to_underlying(VolumeControl::Nature);
  case Bus::Effects:
    break;
  }
  return std::to_underlying(VolumeControl::Effects);
}

} // namespace

void BusGains::ramp(std::size_t frameCount) noexcept {
  const Ramp& master = volumes_[std::to_underlying(VolumeControl::Master)];
  const Ramp& song = volumes_[std::to_underlying(VolumeControl::Song)];
  songWaits_ = song.current == 0.0F && song.target == 0.0F;
  for (std::size_t i = 0; i < frameCount; ++i) {
    for (Ramp& volume : volumes_) {
      volume.current = rampToward(volume.current, volume.target);
    }
    for (const Bus bus : {Bus::Music, Bus::Effects, Bus::Nature}) {
      const float lift = bus == Bus::Nature ? NatureLift : 1.0F;
      buses_[std::to_underlying(bus)][i] = master.current * volumes_[busVolume(bus)].current * lift;
    }
    song_[i] = buses_[std::to_underlying(Bus::Music)][i] * song.current;
  }
}

} // namespace dwe::audio
