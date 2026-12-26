#pragma once

#include <CoreError.hpp>
#include <SaveFile.hpp>
#include <SaveRecovery.hpp>
#include <SaveSlots.hpp>

#include <cstdint>
#include <optional>

namespace dwe::session {

// The playthrough as it was last loaded or saved, and the recovery points that go past it.
struct LastSave {
  game::save::SaveFile file;
  game::save::RecoveryPoints recovery;
  std::uint64_t written = 0;

  // After a write to a slot: the points it covers go.
  void keep(game::save::SaveSlots& slots, game::save::SaveFile saved);
  // SessionSaves::writeRecovery, with slots to write to.
  core::Result<std::optional<game::save::SlotId>> writeRecovery(game::save::SaveSlots& slots,
                                                                game::save::SaveFile now);
};

} // namespace dwe::session
