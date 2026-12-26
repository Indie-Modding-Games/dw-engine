#pragma once

#include <CoreError.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::game::save {

// Going back to an older save and leaving the game again keeps the points further on, up to these.
inline constexpr std::size_t MaxRecoveryPoints = 3;

// The recovery points of one playthrough: what the system closing the game in the background would
// lose, kept in an autosave file of its own (apps/docs/architecture/save.md). It never writes a
// manual slot, nor over an autosave that is not a recovery point. A point goes once a save has as
// much play time.
class RecoveryPoints {
public:
  // The points the playthrough that started at `created` has on disk.
  void find(const SaveSlots& slots, std::chrono::sys_seconds created);

  // Writes a point over one it covers, to a new autosave file, or with MaxRecoveryPoints over the
  // one written longest ago. One made before a point already on disk is not written: the answer is
  // that point.
  core::Result<SlotId> write(SaveSlots& slots, SaveFile file);

  // After a save with that play time: erases the points it covers.
  core::Result<void> dropCovered(SaveSlots& slots, std::int64_t playSeconds);

private:
  struct Point {
    SlotId slot;
    std::int64_t playSeconds = 0;
    std::chrono::sys_seconds updated;
  };

  [[nodiscard]] core::Result<SlotId> placeFor(const SaveSlots& slots,
                                              std::int64_t playSeconds) const;

  std::vector<Point> points_;
};

} // namespace dwe::game::save
