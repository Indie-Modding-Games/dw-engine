#include "flow/title/TitleMenu.hpp"

#include <ScreenSettings.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "common.hpp"
#include "flow/title/TitleDocuments.hpp"
#include "flow/title/TitleOptions.hpp"
#include "flow/title/TitleSlots.hpp"
#include "new_game_randomizer.hpp"
#include "screenshot.hpp"

namespace dwe::app {

void TitleMenu::show(bool boot, bool afterSkinPicker) {
  slots_->forget();
  landing_ = false;
  screens::ScreenSettings settings = slots_->titleSettings();
  // Read by the main menu as it shows (title.boot): whether it starts at the "Press Start" screen.
  settings.push_back({.name = "title.boot", .value = boot});
  // Whether it asks for the skin picker there first (title.skin_first), after its language box;
  // and whether the picker just closed, so it goes straight to "Press Start"
  // (title.after_skin_picker).
  settings.push_back({.name = "title.skin_first", .value = boot && skinPicker_.asks()});
  settings.push_back({.name = "title.after_skin_picker", .value = boot && afterSkinPicker});
  settings.push_back({.name = "title.after_ending", .value = std::exchange(offersPlus_, false)});
  settings.push_back({.name = "title.hour", .value = static_cast<double>(localNow().tm_hour)});
  screens::publish(*ui_, settings, "save.revision");
  ui_->show(MainMenuDocument, true);
}

void TitleMenu::returnToCoop() {
  slots_->forget();
  ui_->hide(SaveSlotsDocument);
  ui_->hide(DialogDocument);
  ui_->hide(NewGameRulesDocument);
  ui_->hide(NewGameModeDocument);
  ui_->setSetting("title.resume_coop", true);
  ui_->show(MainMenuDocument, true);
  ui_->setSetting("title.resume_coop", false);
}

void TitleMenu::hide() {
  landing_ = false;
  if (optionsShown_) {
    optionsShown_ = false;
    ui_->hide(MenuDocument);
  }
  skinPicker_.hide(*ui_);
  ui_->hide(MainMenuDocument);
  ui_->hide(SaveSlotsDocument);
  ui_->hide(DialogDocument);
  ui_->hide(NewGameRulesDocument);
  ui_->hide(NewGameModeDocument);
  ui_->hide(NewGameRandomizerDocument);
  for (const std::string_view document : OnlineDocuments) {
    ui_->hide(document);
  }
}

bool TitleMenu::onTop() const {
  constexpr std::array Over{SaveSlotsDocument, DialogDocument, NewGameRulesDocument,
                            NewGameModeDocument, NewGameRandomizerDocument};
  const auto shown = [this](std::string_view document) { return ui_->isVisible(document); };
  return shown(MainMenuDocument) && !landing_ && !optionsShown_ &&
         std::ranges::none_of(Over, shown) && std::ranges::none_of(OnlineDocuments, shown);
}

void TitleMenu::back() {
  if (!slots_->back()) {
    show(false);
  }
}

void TitleMenu::backFromList() {
  ui_->hide(SaveSlotsDocument);
  show(false);
}

void TitleMenu::setLanding(const ui::UiValue& landing) {
  const bool* shown = std::get_if<bool>(&landing);
  landing_ = shown != nullptr && *shown;
}

void TitleMenu::askSkin() {
  // The main menu's language box closed (or there was none): the picker over black, the menu
  // hidden meanwhile, as each skin it previews may lay the menu out again.
  if (skinPicker_.show(*ui_)) {
    ui_->hide(MainMenuDocument);
  } else {
    show(true, true);
  }
}

void TitleMenu::skinChosen() {
  // The skin is the player's now: on to the "Press Start" screen.
  skinPicker_.done(*ui_);
  show(true, true);
}

void TitleMenu::openOptions() {
  // The pause menu's options page over the title (apps/docs/modules/apps/game.md, «Opciones en
  // partida»): the main menu stays behind it, its own box hidden, so the title's picture shows;
  // the page reads both settings as it shows.
  optionsShown_ = true;
  ui_->setSetting(MenuAtTitleSetting, true);
  ui_->setSetting(MenuStartPageSetting, std::string{"options"});
  ui_->show(MenuDocument, true);
  ui_->setSetting(MenuStartPageSetting, std::string{});
  ui_->setSetting(MenuAtTitleSetting, false);
}

void TitleMenu::closeOptions() {
  // Back from the options to the main menu, on its Options entry.
  optionsShown_ = false;
  ui_->hide(MenuDocument);
  ui_->hide(MainMenuDocument);
  show(false);
}

} // namespace dwe::app
