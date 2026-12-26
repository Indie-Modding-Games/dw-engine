#include <CoreLog.hpp>
#include <NpcAbsences.hpp>

#include <algorithm>

namespace dwe::game::field {

bool NpcAbsences::takeOffUntilReload(std::size_t slot, NpcAbsence why) {
  if (!roster_->unloadAt(slot)) {
    return false;
  }
  if (!std::ranges::contains(gone_, slot)) {
    gone_.insert(std::ranges::upper_bound(gone_, slot), slot);
  }
  if (why == NpcAbsence::Beaten) {
    beaten_.push_back(slot);
  }
  return true;
}

void NpcAbsences::arrived(std::size_t slot) {
  std::erase(gone_, slot);
  std::erase(keptOff_, slot);
  std::erase(beaten_, slot);
}

bool NpcAbsences::unload(std::int32_t scriptId) {
  if (roster_->unload(scriptId)) {
    return true;
  }
  if (const auto spawn = returning(scriptId, true)) {
    spawns_.erase(spawn->slot);
  }
  return false;
}

bool NpcAbsences::bringBack(std::int32_t scriptId) {
  return returnToMap(scriptId, false);
}

bool NpcAbsences::bringBackToFight(std::int32_t scriptId) {
  return returnToMap(scriptId, true);
}

bool NpcAbsences::returnToMap(std::int32_t scriptId, bool beatenToo) {
  if (roster_->find(scriptId) != nullptr) {
    return false;
  }
  const std::optional<NpcSpawn> spawn = returning(scriptId, beatenToo);
  if (!spawn || !roster_->spawn(*spawn)) {
    return false;
  }
  core::logInfo("[npc] the story names script id {}, which a battle took off the map: slot {} is "
                "back",
                scriptId, spawn->slot);
  arrived(spawn->slot);
  scripts_->noteArrival();
  return true;
}

std::optional<NpcSpawn> NpcAbsences::returning(std::int32_t scriptId, bool beatenToo) const {
  for (const std::size_t slot : gone_) {
    const assets::MapNpc* record = roster_->record(slot);
    const auto spawn = spawns_.find(slot);
    if (record != nullptr && record->scriptId == scriptId && spawn != spawns_.end() &&
        (beatenToo || !std::ranges::contains(beaten_, slot))) {
      return spawn->second;
    }
  }
  return std::nullopt;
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
