#include "LastSave.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>

#include <utility>

#include "SessionMessages.hpp"

namespace dwe::session {

void LastSave::keep(game::save::SaveSlots& slots, game::save::SaveFile saved) {
  file = std::move(saved);
  ++written;
  if (auto dropped = recovery.dropCovered(slots, file.header.playSeconds); !dropped) {
    core::logWarning("{}",
                     core::formatMessage(messages::RecoveryNotDropped, dropped.error().message));
  }
}

core::Result<std::optional<game::save::SlotId>>
LastSave::writeRecovery(game::save::SaveSlots& slots, game::save::SaveFile now) {
  const bool savedOrLoaded = !file.sections.empty();
  if (savedOrLoaded && now.header.playSeconds <= file.header.playSeconds) {
    return std::nullopt;
  }
  return recovery.write(slots, std::move(now));
}

} // namespace dwe::session
