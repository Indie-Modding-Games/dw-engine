#pragma once

#include <AssetsMusic.hpp>
#include <SoundFont.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace dwe::audio {

// The songs handed to the mixer, held on the game thread until a later music order is taken: the
// audio thread never frees.
class MusicHold {
public:
  // The serial of the next music order, which a stop also takes.
  [[nodiscard]] std::uint64_t nextSerial() { return ++lastSerial_; }
  void hold(std::uint64_t serial, std::shared_ptr<SoundFont> font,
            std::shared_ptr<const assets::Song> song);
  // Lets go of the music the mixer no longer plays: every one before `taken`.
  void release(std::uint64_t taken);

private:
  struct Held {
    std::uint64_t serial = 0;
    std::shared_ptr<SoundFont> font;
    std::shared_ptr<const assets::Song> song;
  };

  std::vector<Held> held_;
  std::uint64_t lastSerial_ = 0;
};

} // namespace dwe::audio
