#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/save/slots.hpp>
#include <dwe/game/save/storage.hpp>
#include <dwe/ui/ui.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "app_flow.hpp"
#include "new_game_mode.hpp"
#include "new_game_randomizer.hpp"
#include "options.hpp"
#include "save_flow.hpp"
#include "core/skins/UiSkinSetting.hpp"

namespace dwe::app {

inline constexpr std::string_view SaveSlotsDocument = "save_slots";
inline constexpr std::string_view DialogDocument = "dialog";
inline constexpr std::string_view NewGameRulesDocument = "new_game_rules";
inline constexpr std::string_view NewGameModeDocument = "new_game_mode";
// The online screens (online_rooms.hpp), opened from the menu's multiplayer entry: the hub, the
// profile, the room search, the room, and the waiting and error screen.
inline constexpr std::string_view OnlineHubDocument = "online_hub";
inline constexpr std::string_view OnlineProfileDocument = "online_profile";
inline constexpr std::string_view OnlineRoomsDocument = "online_rooms";
inline constexpr std::string_view OnlineRoomDocument = "online_room";
inline constexpr std::string_view OnlineStatusDocument = "online_status";
// Every online screen, to hide them together.
inline constexpr std::array<std::string_view, 5> OnlineDocuments{
    OnlineHubDocument, OnlineProfileDocument, OnlineRoomsDocument, OnlineRoomDocument,
    OnlineStatusDocument};

// The title screen with no game: the main menu, the slot lists and their dialogs, shown and hidden
// by the game as SaveFlow decides (apps/docs/architecture/save-and-load.md, 3.4 and 3.5), and the
// pause menu's options page over it (title_options.hpp).
class TitleScreen {
public:
  // `keepsSaves` as startGame takes it: without a saves folder a new game starts with no list.
  TitleScreen(const assets::VirtualFileSystem& files, const Options& options, bool keepsSaves,
              ui::Ui& ui, game::modes::ModeCatalog modes);

  // Shows the main menu, with Continue greyed when there is no save.
  void show();
  // Shows the title screen from its start: the original look's "Press Start" screen first, then
  // the main menu (main.c: main, runLandingScreen then runMainMenu); a look without that screen
  // shows the main menu. While the skin is to be asked (setAsksSkin), the skin picker comes first.
  void showBoot();
  // Returns from a co-op profile/save selection to the existing room view without resetting it.
  void returnToCoop();
  // Hides every document of the title screen, for a movie.
  void hide();

  // The title documents' commands (TitleController routes them): the "Press Start" screen's
  // landing, the options page, the main menu's entries, the slot list, the new game's mode, rules
  // and randomizer. A value of the wrong kind does nothing.
  void setLanding(const ui::UiValue& landing);
  void openOptions();
  void closeOptions();
  void play();
  void continueGame();
  void erase();
  void slotsBack();
  void chooseSlot(const ui::UiValue& entry);
  void playWithoutSaving();
  void chooseRules(const ui::UiValue& ruleset);
  void rulesBack();
  void pickMode(const ui::UiValue& mode);
  void modeBack();
  void randomizerAction(const ui::UiValue& action);
  // The boot's skin picker: asked by the main menu, then closed once a skin is confirmed.
  void askSkin();
  void skinChosen();
  // The save dialog's yes or no.
  void answerDialog(const ui::UiValue& answer);
  // The co-op room's Continue, until it calls continueGame; false for any other command.
  bool handle(const ui::UiCommand& command);

  // Whether the "Press Start" screen shows and waits for Start (runLandingScreen), as the main
  // menu's script says with title_landing: only there does the boot movie come back on its own.
  [[nodiscard]] bool landing() const { return landing_; }

  // Whether a new game first asks its mode (ui/new_game_mode, only when the packs have more than
  // one) and its rules (ui/new_game_rules): always for the player; a test route only when it says
  // so (new_game_rules), the others start the original's story with the command line's ruleset.
  void setAsksRules(bool asks) { asksRules_ = asks; }
  // Whether a new game of a mode that offers it asks the randomizer (ui/new_game_randomizer):
  // always for the player; a test route only when it says so (new_game_randomizer).
  void setAsksRandomizer(bool asks) { asksRandomizer_ = asks; }

  // Whether the title asks the UI skin (ui/skin_picker, an addition) on this boot (asksUiSkin, only
  // until the player has chosen one): after the language box, before the "Press Start" screen; a
  // test route only when it says so (skin_first). Asked once a run: the title shown again later
  // goes straight on.
  void setAsksSkin(bool asks) { skinPicker_ = SkinPickerStep{asks}; }

  // The system clipboard, for the randomizer's seed.
  void setClipboard(std::function<std::string()> clipboard) {
    randomizer_.setClipboard(std::move(clipboard));
  }
  // Whether the randomizer's seed field takes the keyboard's letters, and the letters typed.
  [[nodiscard]] bool takesText() const { return randomizerShown_ && randomizer_.takesText(); }
  void type(std::string_view text, bool enter);

  // The game a command chose to start, once.
  [[nodiscard]] std::optional<PlayStart> takeStart();

  // Tells the player a chosen game did not start, or could not be saved to its slot, and goes back
  // to where it was chosen.
  void startFailed(const PlayStart& start, bool saveFailed);

private:
  // afterSkinPicker: the skin picker just closed, so the "Press Start" screen comes without the
  // language box, which came before the picker.
  void showMenu(bool boot, bool afterSkinPicker = false);
  // The options page over the title (TitleOptionsCommand).
  void showOptions();
  // fresh: opened from the main menu, so the list starts over at its first page and row instead of
  // the row a question or the rules came back to.
  void showList(SlotListMode mode, bool fresh = false);
  void showDialog(const SaveDialog& dialog);
  // The save dialog's answer: an erase goes on or back, a chosen game starts or goes back.
  void answer(bool yes);
  // Back from a dialog that started nothing: to the list, or to the main menu without one.
  void back();
  // A chosen game starts, or a new one asks its mode and rules first.
  void startOrAskRules(std::optional<PlayStart> start);
  // The new game waiting goes on in a mode: it asks its rules, or starts.
  void chooseMode(std::string_view mode);
  void showRules();
  // The new game's mode and rules are chosen: a mode that offers it asks the randomizer, then the
  // game starts.
  void finishNewGame();
  void showRandomizer();
  void handleRandomizer(std::string_view action);

  ui::Ui* ui_;
  std::unique_ptr<game::save::DiskSaveStorage> storage_;
  std::optional<game::save::SaveSlots> slots_;
  SaveFlow flow_;
  std::optional<PlayStart> start_;
  // The new game waiting for its mode or its rules.
  std::optional<PlayStart> pending_;
  NewGameModes modes_;
  NewGameRandomizer randomizer_;
  bool randomizerShown_ = false;
  // The command line's --seed, which a route's randomizer seed starts from.
  std::optional<std::uint64_t> fixedSeed_;
  bool asksRules_ = true;
  bool asksRandomizer_ = true;
  SkinPickerStep skinPicker_{false};
  // Whether the packs have the ruleset with the Mega step, which the rules offer.
  bool megaOffered_ = false;
  // Whether the packs have the rulesets of every species as a partner, which the rules offer on.
  bool allOffered_ = false;
  bool listShown_ = false;
  bool optionsShown_ = false;
  bool landing_ = false;
};

} // namespace dwe::app
