#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>
#include <string_view>

#include "app_flow.hpp"
#include "flow/title/TitleDocuments.hpp"
#include "flow/title/TitleMenu.hpp"
#include "flow/title/TitleNewGame.hpp"
#include "flow/title/TitleSlots.hpp"
#include "options.hpp"

namespace dwe::app {

// The title screen with no game: the main menu (TitleMenu), the slot lists and their dialogs
// (TitleSlots), shown and hidden by the game as SaveFlow decides (apps/docs/architecture/
// save-and-load.md, 3.4 and 3.5), and a new game's questions (TitleNewGame). TitleController
// routes the title documents' commands to these parts.
class TitleScreen {
public:
  // `keepsSaves` as startGame takes it: without a saves folder a new game starts with no list.
  TitleScreen(const assets::VirtualFileSystem& files, const Options& options, bool keepsSaves,
              ui::Ui& ui, game::modes::ModeCatalog modes);

  // Shows the main menu, with Continue greyed when there is no save.
  void show() { menu_.show(false); }
  // Shows the title screen from its start: the original look's "Press Start" screen first, then
  // the main menu (main.c: main, runLandingScreen then runMainMenu); a look without that screen
  // shows the main menu. While the skin is to be asked (TitleMenu::setAsksSkin), the skin picker
  // comes first.
  void showBoot() { menu_.show(true); }
  void returnToCoop() { menu_.returnToCoop(); }
  void hide();

  // The main menu's entries: a new game (its slot list, or its questions without saves), the
  // continue and erase lists; and the save dialog's yes or no.
  void play();
  void continueGame() { slots_.showList(SlotListMode::Continue, true); }
  void answerDialog(const ui::UiValue& answer);

  [[nodiscard]] bool landing() const { return menu_.landing(); }
  [[nodiscard]] bool takesText() const { return newGame_.randomizer().takesText(); }
  void type(std::string_view text, bool enter) { newGame_.randomizer().type(text, enter); }

  // The game a command chose to start, once.
  [[nodiscard]] std::optional<PlayStart> takeStart();
  // Tells the player a chosen game did not start, or could not be saved to its slot, and goes back
  // to where it was chosen.
  void startFailed(const PlayStart& start, bool saveFailed) {
    slots_.startFailed(start, saveFailed);
  }

  [[nodiscard]] TitleMenu& menu() { return menu_; }
  [[nodiscard]] TitleSlots& slots() { return slots_; }
  [[nodiscard]] TitleNewGame& newGame() { return newGame_; }

private:
  TitleSlots slots_;
  TitleMenu menu_;
  std::optional<PlayStart> start_;
  TitleNewGame newGame_;
};

} // namespace dwe::app
