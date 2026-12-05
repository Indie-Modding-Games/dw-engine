#pragma once

#include <AudioClip.hpp>
#include <AudioMixing.hpp>
#include <AudioVoice.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "orders.hpp"

namespace dwe::audio {

// The game thread's record of its voices: which slots are in use, and the clips the mixer is
// playing, held until it reports their voices ended because the audio thread never frees.
class VoiceBook {
public:
  VoiceBook() : slots_(MaxVoices) {}

  // A free slot for a voice that plays `clip`, or the oldest voice's, which the mixer then ends.
  [[nodiscard]] VoiceId begin(std::shared_ptr<const Clip> clip);
  // Takes the ends the mixer reported, freeing their slots and clips.
  void collectEnded(EndQueue& ends);
  // Whether a voice has not reported its end yet.
  [[nodiscard]] bool isActive(VoiceId voice) const;
  [[nodiscard]] std::size_t activeCount() const;
  // Warns about the voices that took the oldest one's slot since the last call.
  void warnStolen();

private:
  struct Slot {
    std::uint32_t generation = 0;
    bool active = false;
    std::uint64_t startOrder = 0;
  };

  [[nodiscard]] std::uint32_t takeSlot();

  std::vector<Slot> slots_;
  std::uint64_t nextStartOrder_ = 0;
  std::unordered_map<std::uint64_t, std::shared_ptr<const Clip>> playingClips_;
  std::size_t stolen_ = 0;
};

} // namespace dwe::audio
