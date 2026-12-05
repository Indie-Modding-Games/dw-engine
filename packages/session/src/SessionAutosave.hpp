#pragma once

#include <SaveAutosave.hpp>
#include <SaveSlots.hpp>
#include <SessionRecords.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::session {

struct SessionParts;

// The autosaves: the requests the session and its systems make, the window the ruleset gives them,
// and the wait for a care scene to end before any save is written.
class SessionAutosave {
public:
  explicit SessionAutosave(SessionParts& parts);

  // Asks for an autosave; the save module keeps one request and the ruleset decides which reasons
  // count.
  void requestAutosave(game::save::AutosaveReason reason);
  // The autosave written (or skipped) since the last call, for the HUD and the autotests.
  [[nodiscard]] std::optional<Autosave> takeAutosaved() { return std::exchange(autosaved_, {}); }
  // How many autosaves were skipped because no slot was free (Autosave::slot): the save indicator
  // says so instead of "Saving".
  [[nodiscard]] std::uint64_t autosavesSkipped() const { return skipped_; }
  // The player's autosave option (on by default): off, the session never autosaves and drops a
  // pending one; saves by hand are unchanged.
  void setAutosaveEnabled(bool enabled);
  [[nodiscard]] bool autosaveEnabled() const { return requests_ && requests_->enabled(); }

  // Whether a save must wait (a dwe safety rule, apps/docs/modules/apps/session.md): the field
  // holds the player for a care scene (a pile, the toilet, a praise or scold, feeding, the sleep),
  // whose state no save keeps, so a save written now would load with the scene gone and the
  // partner's care running at once; or the living partner has 0 HP, as a lost battle leaves it
  // until the death map's script gives the HP back (dg 212, section 0x48), so a save written now
  // would load a fainted partner with no script left to revive it. The original never saves there:
  // its save machine is a talk, which only the free player starts (tamer.c: checkMapInteraction in
  // tamerTickWalkingState), and it has no autosave. A requested autosave, the save command and the
  // save machine wait for the scene's end; after SaveWaitLimitSeconds of one wait they save anyway,
  // so no save waits forever.
  [[nodiscard]] bool savesWait() const;

  void setRules(const game::save::AutosaveRules& rules);
  // Each tick: the ruleset's window between autosaves and the wait of a held save.
  void advance(double realSeconds);
  // Writes a requested autosave, unless saves wait.
  void writeRequested();

private:
  [[nodiscard]] bool savesHeld() const;
  [[nodiscard]] std::optional<game::save::SlotId> slot() const;

  SessionParts* parts_;
  std::optional<game::save::AutosaveRequests> requests_;
  std::optional<Autosave> autosaved_;
  double heldSeconds_ = 0.0;
  bool waitLogged_ = false;
  std::uint64_t skipped_ = 0;
};

} // namespace dwe::session
