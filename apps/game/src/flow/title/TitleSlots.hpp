#pragma once

#include <ModeCatalog.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>
#include <ScreenSettings.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>
#include <optional>
#include <string_view>

#include "app_flow.hpp"
#include "options.hpp"
#include "save_flow.hpp"

namespace dwe::app {

// The title's slot lists and their save dialogs, as SaveFlow decides (docs/architecture/
// save-and-load.md, 3.4 and 3.5).
class TitleSlots {
public:
  // What the save dialog's answer led to: a game to start, or back to where it was asked.
  struct Answer {
    std::optional<PlayStart> start;
    bool back = false;
  };

  // `keepsSaves` as startGame takes it: without a saves folder a new game starts with no list.
  TitleSlots(const assets::VirtualFileSystem& files, const Options& options, bool keepsSaves,
             ui::Ui& ui, const game::modes::ModeCatalog& modes);

  [[nodiscard]] bool keepsSaves() const { return flow_.keepsSaves(); }
  [[nodiscard]] screens::ScreenSettings titleSettings() const { return flow_.titleSettings(); }
  // fresh: opened from the main menu, so the list starts over at its first page and row instead of
  // the row a question or the rules came back to.
  void showList(SlotListMode mode, bool fresh = false);
  // The New Game+ list (docs/modules/apps/game.md, «New Game+»): the empty slots, and the
  // newest cleared save carried into the game chosen. False without a cleared save.
  bool showPlusList();
  // The list is no longer behind the title's screens (the main menu shows instead).
  void forget() { listShown_ = false; }
  void choose(const ui::UiValue& entry);
  void chooseWithoutSaving();
  // The save dialog's answer: an erase goes on or back, a chosen game starts or goes back.
  Answer answer(bool yes);
  // Back from a dialog that started nothing: to the list when it was shown; false without one.
  bool back();
  // Tells the player a chosen game did not start, or could not be saved to its slot.
  void startFailed(const PlayStart& start, bool saveFailed, std::string_view cause);

private:
  void showDialog(const SaveDialog& dialog);

  ui::Ui* ui_;
  std::unique_ptr<game::save::DiskSaveStorage> storage_;
  std::optional<game::save::SaveSlots> slots_;
  SaveFlow flow_;
  bool listShown_ = false;
  std::optional<ClearedSave> carry_;
};

} // namespace dwe::app
