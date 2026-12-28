#pragma once

#include <SaveSlots.hpp>
#include <ScreenSettings.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "app_flow.hpp"

namespace dwe::app {

// Which list the title screen shows: the empty slots for a new game, the saves to continue, or the
// saves to erase.
enum class SlotListMode : std::uint8_t { NewGame, Continue, Erase };

// The text keys of what a save's summary names by ID; an empty key when the packs do not know it,
// and the list shows the ID.
struct SaveNames {
  std::function<std::string(std::string_view)> species;
  std::function<std::string(std::string_view)> map;
  std::function<std::string(std::string_view)> mode;
  // Whether the packs hold a ruleset; a save of one they lack cannot be continued. Unset: all do.
  std::function<bool(std::string_view)> rulesetInstalled;
};

// A message of the title screen: a text key, the save file it is about, and whether it asks yes or
// no.
struct SaveDialog {
  std::string text;
  std::string file;
  bool question = false;
  // A question starts on yes (the original's "Record new adventure?") instead of no.
  bool startOnYes = false;

  friend bool operator==(const SaveDialog&, const SaveDialog&) = default;
};

// The save a New Game+ starts from (docs/modules/apps/game.md, «New Game+»): the newest manual
// save written after the ending, with the ruleset and the mode the new game keeps.
struct ClearedSave {
  game::save::SlotId slot;
  std::string rulesetId;
  std::string mode;
};

// What the title screen does with the save slots (docs/architecture/save-and-load.md, 3.4, 3.5
// and 4): the lists, the questions, and the game each answer starts. It knows no UI: the game
// publishes its settings and shows the documents.
class SaveFlow {
public:
  // `slots` is null when the game is not saved, and must outlive the flow.
  SaveFlow(game::save::SaveSlots* slots, SaveNames names);

  // Whether there are slots to list; without them a new game starts with no list.
  [[nodiscard]] bool keepsSaves() const { return slots_ != nullptr; }
  // The main menu's settings: whether there is a slot to continue, and a cleared one.
  [[nodiscard]] screens::ScreenSettings titleSettings() const;
  [[nodiscard]] std::optional<ClearedSave> clearedSave() const;

  // Reads the slots again and lists those `mode` can choose, as the save_slots document's
  // settings.
  [[nodiscard]] screens::ScreenSettings open(SlotListMode mode);
  [[nodiscard]] SlotListMode mode() const { return mode_; }

  // The listed entry `entry` (from 0) was chosen: the question or the notice to show, nothing when
  // there is no such entry.
  [[nodiscard]] std::optional<SaveDialog> choose(std::size_t entry);
  // A new game with no slot was chosen.
  [[nodiscard]] SaveDialog chooseWithoutSaving();
  // The answer to the dialog shown last: the game to start, or nothing to go back to the list. A
  // slot holds its playthrough's newest save, its autosaves included, so continuing loads it at
  // once.
  [[nodiscard]] std::optional<PlayStart> answer(bool yes);
  // Whether the dialog shown last asks to erase a save; its answer goes to answerErase.
  [[nodiscard]] bool erasing() const { return pendingErase_.has_value(); }
  // The answer to the question to erase a save: erases it on yes. The notice to show when the save
  // could not be erased (the error goes to the log), nothing to go back to the list.
  [[nodiscard]] std::optional<SaveDialog> answerErase(bool yes);
  // The notice of a game that did not start, or whose new game could not be saved to its slot
  // (`saveFailed`). `cause`, the error in the log, goes under the text, so that a player's picture
  // of the notice says what went wrong.
  [[nodiscard]] static SaveDialog startFailed(const PlayStart& start, bool saveFailed,
                                              std::string_view cause);

private:
  game::save::SaveSlots* slots_;
  SaveNames names_;
  SlotListMode mode_ = SlotListMode::NewGame;
  std::vector<game::save::SlotInfo> entries_;
  std::optional<PlayStart> pending_;
  std::optional<game::save::SlotId> pendingErase_;
};

// A dialog as the settings of the dialog document; `atTitle` when the title screen shows it, over
// its boxes (dialog.at_title).
[[nodiscard]] screens::ScreenSettings dialogSettings(const SaveDialog& dialog,
                                                     bool atTitle = false);

} // namespace dwe::app
