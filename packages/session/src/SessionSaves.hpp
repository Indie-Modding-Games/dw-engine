#pragma once

#include <CoreError.hpp>
#include <SaveAutosave.hpp>
#include <SaveFile.hpp>
#include <SaveSections.hpp>
#include <SaveSlots.hpp>
#include <SessionSaveSections.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "LastSave.hpp"

namespace dwe::session {

struct SessionParts;

// The playthrough's saves (apps/docs/architecture/save-and-load.md): the save sections of the
// session and its systems, the slots, and loading and writing them.
class SessionSaves {
public:
  // Made once the playthrough's state exists.
  explicit SessionSaves(SessionParts& parts);
  // Opens the slots (with the packs' save settings, when the session has a storage) and registers
  // the session's save sections and the systems'.
  core::Result<void> open();
  // A new game's file: nothing saved yet, no slot.
  void startPlaythrough();

  // Loads a slot (or its backup, for a damaged save), or a save already read, switching to its
  // ruleset if it is another one. The place it was saved at is in field().savedPlace() for whoever
  // enters the map.
  core::Result<void> load(game::save::SlotId slot, bool fromBackup = false);
  core::Result<void> loadFile(const game::save::SaveFile& file);
  // The playthrough as a save file: the loaded file's sections with every system's written over
  // them.
  [[nodiscard]] core::Result<game::save::SaveFile> saveFile() const;
  // A section of the loaded file no system read, handed over once.
  [[nodiscard]] std::optional<game::save::SavedSection> takeUnreadSection(std::string_view name);
  // Writes the playthrough to a slot at once. A manual slot becomes the playthrough's slot. Only
  // the sleep's own save writes during its care scene; every other save asks
  // autosave().savesWait() first.
  core::Result<void> save(game::save::SlotId slot);
  // An autosave to a slot with its reasons; the systems' beforeSave does not run.
  core::Result<void> writeAutosave(game::save::SlotId slot,
                                   const std::vector<game::save::AutosaveReason>& reasons);
  // Keeps a save taken now or a moment ago (saveFile) as the playthrough's recovery point, for when
  // the system may close the game: no slot of the player's changes, nor does homeSlot. Nothing when
  // the last save written or loaded already has as much play time, or without a saves folder.
  core::Result<std::optional<game::save::SlotId>> writeRecovery(game::save::SaveFile file);

  // The manual slot the playthrough saves and autosaves to: the one it was loaded from or last
  // saved to; loaded from an old autosave, the one the autosave names; for a new game, nothing
  // until it is saved or autosaved (the first empty slot). Each save's summary keeps it.
  [[nodiscard]] const std::optional<game::save::SlotId>& homeSlot() const { return homeSlot_; }
  // When the playthrough started, which its every save keeps: it tells this playthrough's saves
  // from another's.
  [[nodiscard]] std::chrono::sys_seconds playthroughStarted() const {
    return last_.file.header.created;
  }
  // The save slots, to check one before writing it; nothing for a session that never saves.
  [[nodiscard]] const game::save::SaveSlots* slots() const { return slots_ ? &*slots_ : nullptr; }
  // How many saves this session wrote, by hand or autosaved: what tells the game to show its save
  // indicator, whoever saved.
  [[nodiscard]] std::uint64_t savesWritten() const { return last_.written; }

private:
  SessionParts* parts_;
  sections::SessionSerializers serializers_;
  game::save::SaveSections sections_;
  LastSave last_;
  std::optional<game::save::SaveSlots> slots_;
  std::optional<game::save::SlotId> homeSlot_;
};

} // namespace dwe::session
