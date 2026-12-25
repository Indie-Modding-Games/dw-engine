#include <SaveRecovery.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "messages.hpp"

namespace dwe::game::save {

void RecoveryPoints::find(const SaveSlots& slots, std::chrono::sys_seconds created) {
  points_.clear();
  for (const SlotId slot : slots.slots()) {
    if (slot.kind != SlotKind::Autosave) {
      continue;
    }
    const SlotInfo info = slots.info(slot);
    if (info.header && isRecoveryPoint(*info.header) && info.header->created == created) {
      points_.push_back(
          {.slot = slot, .playSeconds = info.header->playSeconds, .updated = info.header->updated});
    }
  }
}

core::Result<SlotId> RecoveryPoints::placeFor(const SaveSlots& slots,
                                              std::int64_t playSeconds) const {
  const auto covered = std::ranges::find_if(
      points_, [&](const Point& known) { return known.playSeconds <= playSeconds; });
  if (covered != points_.end()) {
    return covered->slot;
  }
  if (points_.size() >= MaxRecoveryPoints) {
    return std::ranges::min_element(points_, {}, &Point::updated)->slot;
  }
  const std::optional<SlotId> free = slots.firstFreeAutosave();
  if (!free) {
    return core::fail(std::string{messages::NoFreeAutosave});
  }
  return *free;
}

core::Result<SlotId> RecoveryPoints::write(SaveSlots& slots, SaveFile file) {
  // In a battle or a scene the point is the last good one, which may already be on disk or behind
  // it.
  const auto later = std::ranges::find_if(
      points_, [&](const Point& known) { return known.updated > file.header.updated; });
  if (later != points_.end()) {
    return later->slot;
  }
  auto place = placeFor(slots, file.header.playSeconds);
  if (!place) {
    return std::unexpected{place.error()};
  }
  const Point point{
      .slot = *place, .playSeconds = file.header.playSeconds, .updated = file.header.updated};
  if (auto written = slots.saveRecovery(point.slot, std::move(file)); !written) {
    return std::unexpected{written.error()};
  }
  std::erase_if(points_, [&](const Point& known) { return known.slot == point.slot; });
  points_.push_back(point);
  return point.slot;
}

core::Result<void> RecoveryPoints::dropCovered(SaveSlots& slots, std::int64_t playSeconds) {
  core::Result<void> result;
  std::erase_if(points_, [&](const Point& point) {
    if (point.playSeconds > playSeconds) {
      return false;
    }
    auto erased = slots.erase(point.slot);
    if (!erased) {
      result = std::move(erased);
      return false;
    }
    return true;
  });
  return result;
}

} // namespace dwe::game::save
