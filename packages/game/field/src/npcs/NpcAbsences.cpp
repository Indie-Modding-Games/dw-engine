#include <CoreLog.hpp>
#include <NpcAbsences.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::field {

bool NpcAbsences::takeOffUntilReload(std::size_t slot, NpcAbsence why) {
  NpcSnapshot stood;
  if (!roster_->unloadAt(slot, &stood)) {
    return false;
  }
  if (!std::ranges::contains(gone_, slot)) {
    gone_.insert(std::ranges::upper_bound(gone_, slot), slot);
  }
  why_.insert_or_assign(slot, why);
  if (why == NpcAbsence::Unseen) {
    unseen_.push_back(stood);
  }
  return true;
}

std::size_t NpcAbsences::returnUnseen() {
  std::size_t back = 0;
  for (const NpcSnapshot& stood : std::exchange(unseen_, {})) {
    const std::size_t slot = stood.npc.slot;
    const auto spawn = spawns_.find(slot);
    if (!std::ranges::contains(gone_, slot) || spawn == spawns_.end() ||
        !roster_->spawn(spawn->second, &stood)) {
      continue;
    }
    arrived(slot);
    ++back;
  }
  if (back > 0) {
    scripts_->noteArrival();
  }
  return back;
}

void NpcAbsences::arrived(std::size_t slot) {
  std::erase(gone_, slot);
  why_.erase(slot);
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
        (beatenToo || why_.at(slot) != NpcAbsence::Beaten)) {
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
    why_.insert_or_assign(slot, NpcAbsence::Saved);
  }
}

} // namespace dwe::game::field
