#pragma once

#include <cstdint>
#include <functional>

#include "motion/MotionSlots.hpp"

namespace dwe::game::story::motion {

// What wait_for_entity waits on: the move slots, and the partner's sync for the scripts
// (partner.c: getScriptSyncBit).
class MotionWaits {
public:
  // The slots and the port must outlive the waits.
  MotionWaits(const MotionSlots& slots, const ScriptCharactersPort& characters)
      : slots_{&slots}, characters_{&characters} {}

  // wait_for_entity: what the section waits on, by the original's wait id.
  [[nodiscard]] std::function<bool()> waitFor(std::int64_t what);
  // The partner's routines clear and raise the sync. Until its owner connects, a sync a wait
  // cleared counts as raised.
  void connectPartnerSync() { syncConnected_ = true; }
  void setPartnerSync(bool raised) { partnerSync_ = raised; }
  // A script starts with the sync raised.
  void scriptBegins() { partnerSync_ = true; }

private:
  [[nodiscard]] bool partnerSynced() const;

  const MotionSlots* slots_;
  const ScriptCharactersPort* characters_;
  bool partnerSync_ = true;
  bool syncConnected_ = false;
};

} // namespace dwe::game::story::motion
