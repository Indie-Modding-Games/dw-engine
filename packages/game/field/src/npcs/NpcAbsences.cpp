#include <CoreLog.hpp>
#include <NpcAbsences.hpp>

#include <algorithm>

namespace dwe::game::field {

bool NpcAbsences::takeOffUntilReload(std::size_t slot) {
  if (!roster_->unloadAt(slot)) {
    return false;
  }
  if (!std::ranges::contains(gone_, slot)) {
    gone_.insert(std::ranges::upper_bound(gone_, slot), slot);
  }
  return true;
}

void NpcAbsences::keepOffUntilReload(std::span<const std::size_t> slots) {
  for (const std::size_t slot : slots) {
    if (roster_->record(slot) == nullptr) {
      core::logWarning("[npc] the save keeps slot {} off the map, which has no such NPC record",
                       slot);
      continue;
    }
    roster_->unloadAt(slot);
    if (!std::ranges::contains(gone_, slot)) {
      gone_.insert(std::ranges::upper_bound(gone_, slot), slot);
    }
    if (!std::ranges::contains(keptOff_, slot)) {
      keptOff_.push_back(slot);
    }
  }
}

} // namespace dwe::game::field
