#include "orders/MusicHold.hpp"

#include <utility>

namespace dwe::audio {

void MusicHold::hold(std::uint64_t serial, std::shared_ptr<SoundFont> font,
                     std::shared_ptr<const assets::Song> song) {
  held_.push_back({.serial = serial, .font = std::move(font), .song = std::move(song)});
}

void MusicHold::release(std::uint64_t taken) {
  std::erase_if(held_, [taken](const Held& held) { return held.serial < taken; });
}

} // namespace dwe::audio
