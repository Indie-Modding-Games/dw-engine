#pragma once

#include <Ui.hpp>

#include "core/skins/UiSkinSetting.hpp"

namespace dwe::app {

class TitleSlots;

// The title's main menu: its "Press Start" screen, the boot's skin picker and the pause menu's
// options page over it (flow/title/TitleOptions.hpp).
class TitleMenu {
public:
  TitleMenu(ui::Ui& ui, TitleSlots& slots) : ui_(&ui), slots_(&slots) {}

  // Shows the main menu, with Continue greyed when there is no save. boot: from the "Press Start"
  // screen; afterSkinPicker: the skin picker just closed, so the "Press Start" screen comes
  // without the language box, which came before the picker.
  void show(bool boot, bool afterSkinPicker = false);
  // Returns from a co-op profile/save selection to the existing room view without resetting it.
  void returnToCoop();
  // Hides every document of the title screen, for a movie.
  void hide();
  // Back from a dialog that started nothing: to the list, or to the main menu without one.
  void back();
  // Back from the slot list to the main menu.
  void backFromList();

  void setLanding(const ui::UiValue& landing);
  // Whether the "Press Start" screen shows and waits for Start (runLandingScreen), as the main
  // menu's script says with title_landing: only there does the boot movie come back on its own.
  [[nodiscard]] bool landing() const { return landing_; }
  // Whether the main menu shows with no other screen of the title over it.
  [[nodiscard]] bool onTop() const;
  // Whether the title asks the UI skin (ui/skin_picker, an addition) on this boot (asksUiSkin, only
  // until the player has chosen one): after the language box, before the "Press Start" screen; a
  // test route only when it says so (skin_first). Asked once a run: the title shown again later
  // goes straight on.
  void setAsksSkin(bool asks) { skinPicker_ = SkinPickerStep{asks}; }
  // The boot's skin picker: asked by the main menu, then closed once a skin is confirmed.
  void askSkin();
  void skinChosen();
  // The pause menu's options page over the title (title_options), and back from it.
  void openOptions();
  void closeOptions();
  // The ending just played: the next menu starts on New Game+ when there is a cleared save.
  void offerNewGamePlus() { offersPlus_ = true; }

private:
  ui::Ui* ui_;
  TitleSlots* slots_;
  SkinPickerStep skinPicker_{false};
  bool optionsShown_ = false;
  bool landing_ = false;
  bool offersPlus_ = false;
};

} // namespace dwe::app
