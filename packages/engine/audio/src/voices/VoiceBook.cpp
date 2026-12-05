#include "voices/VoiceBook.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>

#include <algorithm>
#include <iterator>
#include <limits>
#include <utility>

#include "messages.hpp"

namespace dwe::audio {

namespace {

std::uint64_t keyOf(VoiceId voice) {
  return (std::uint64_t{voice.slot} << std::numeric_limits<std::uint32_t>::digits) |
         voice.generation;
}

} // namespace

VoiceId VoiceBook::begin(std::shared_ptr<const Clip> clip) {
  const std::uint32_t slot = takeSlot();
  Slot& taken = slots_[slot];
  const VoiceId voice{.slot = slot, .generation = ++taken.generation};
  taken.active = true;
  taken.startOrder = nextStartOrder_++;
  playingClips_.insert_or_assign(keyOf(voice), std::move(clip));
  return voice;
}

void VoiceBook::collectEnded(EndQueue& ends) {
  while (const auto ended = ends.pop()) {
    playingClips_.erase(keyOf(ended->voice));
    if (isActive(ended->voice)) {
      slots_[ended->voice.slot].active = false;
    }
  }
}

bool VoiceBook::isActive(VoiceId voice) const {
  return voice.slot < slots_.size() && slots_[voice.slot].active &&
         slots_[voice.slot].generation == voice.generation;
}

std::size_t VoiceBook::activeCount() const {
  return static_cast<std::size_t>(std::ranges::count_if(slots_, &Slot::active));
}

std::uint32_t VoiceBook::takeSlot() {
  const auto free = std::ranges::find_if(slots_, [](const Slot& slot) { return !slot.active; });
  if (free != slots_.end()) {
    return static_cast<std::uint32_t>(std::distance(slots_.begin(), free));
  }
  ++stolen_;
  const auto oldest = std::ranges::min_element(slots_, {}, &Slot::startOrder);
  return static_cast<std::uint32_t>(std::distance(slots_.begin(), oldest));
}

void VoiceBook::warnStolen() {
  if (stolen_ > 0) {
    core::logWarning("{}", core::formatMessage(messages::VoicesStolen, stolen_, MaxVoices));
    stolen_ = 0;
  }
}

} // namespace dwe::audio
