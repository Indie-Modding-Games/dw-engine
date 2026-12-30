#include "loop/MenuTick.hpp"

#include <CoreLog.hpp>
#include <DebugUi.hpp>
#include <ScreenStack.hpp>

#include <utility>

#include "ScreenshotTaker.hpp"
#include "battle/screen/BattleStances.hpp"
#include "card_deck/CardDeckScreen.hpp"
#include "card_duel/CardDuelScreen.hpp"
#include "common.hpp"
#include "controls/ControlsController.hpp"
#include "debug/MapOverlay.hpp"
#include "dev/control/RemoteControl.hpp"
#include "dev_tools.hpp"
#include "flow/MovieFlow.hpp"
#include "flow/NewGameFlow.hpp"
#include "flow/TitleFlow.hpp"
#include "game_audio.hpp"
#include "net/CoopLink.hpp"
#include "notebook/NotebookPage.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/session/PlaySession.hpp"
#include "shared_pause.hpp"

namespace dwe::app {

void MenuTick::onTick(modules::TickPhase phase) {
  if (phase != modules::TickPhase::Input) {
    return;
  }
  feedRoute();
  devTools();
  const bool controlsPage = deps_.controls.visible();
  MenuState menu = menuState();
  if (controlsPage) {
    // The options key and Start are the page's, not the pause menu's under it.
    if (menu.chordStart || deps_.input.wasPressed("settings")) {
      deps_.controls.leave();
    }
    menu.optionsOpen = menu.settingsPressed = menu.settingsAsked = menu.chordStart = false;
  }
  if (pause(menu)) {
    state_.tickHeld = true;
    return;
  }
  openMenus(menu);
  deps_.ui.setMenuDirections(menuDirections());
  deps_.ui.tick(deps_.input, TickSeconds);
  deps_.menuSounds.play(deps_.ui.takeCues());
  // A movie or the opening's questions take the tick whole.
  deps_.movies.sync();
  if (modules::FeatureScreen* top = deps_.screens.top()) {
    top->press(deps_.input);
    state_.tickHeld = true;
  }
}

void MenuTick::feedRoute() {
  if (deps_.autotest && !state_.routeOver) {
    deps_.autotest->feedTick(state_.ticksRun, deps_.input);
  }
  if (deps_.control) {
    controlKeys_.clear();
    deps_.control->beforeTick(state_.ticksRun, controlKeys_);
    for (const platform::KeyChanged& change : controlKeys_) {
      deps_.input.handle(change);
    }
  }
}

void MenuTick::devTools() {
  // The developer tools (dev_tools.hpp): while the option is off their keys do nothing, and
  // turning it off closes the console. --tuning asks for the console.
  const bool devTools =
      deps_.config.settings.app.devTools.value_or(DevToolsDefault) || deps_.options.tuning;
  if (!devTools && deps_.debugUi.visible()) {
    deps_.debugUi.toggle();
  }
  // The hidden developer menu: only Ctrl+Shift+F9 opens it, over a game or the
  // title.
  PlaySession* const devMenuPlay = deps_.flow.playing();
  const bool devMenuAsked = deps_.title.devMenuChord().asked(
      deps_.input,
      devMenuPlay != nullptr ? devMenuPlay->devMenuOpen() : deps_.title.devMenu().isOpen());
  if (devMenuPlay != nullptr) {
    if (devMenuAsked) {
      devMenuPlay->toggleDevMenu();
    }
  } else if (devMenuAsked && deps_.title.devMenu().isOpen()) {
    deps_.title.devMenu().close();
  } else if (devMenuAsked && deps_.title.screen().menu().onTop()) {
    deps_.title.devMenu().open(DevMenuLists{.items = {}, .species = {}, .maps = {}, .game = false});
  }
  if (devTools && deps_.input.wasPressed("debug_console")) {
    deps_.debugUi.toggle();
  }
  if (devTools && deps_.input.wasPressed("debug_map_overlay")) {
    deps_.overlay.show(std::nullopt);
  }
  state_.reportAsked = deps_.input.wasPressed("report_bug") || state_.reportAsked;
  state_.screenshotAsked = deps_.input.wasPressed(ScreenshotAction) || state_.screenshotAsked;
}

MenuTick::MenuState MenuTick::menuState() {
  // The original has no pause menu on the title, over a movie, the opening's questions, a
  // naming box or a gym course: there `menu` skips the movie (Start, mov.c: MOV_playMovie),
  // puts the cursor on OK or ends the session (the American cancel, trn_*.c), and must not
  // open it too.
  const bool menuHeld = deps_.flow.playing() == nullptr || deps_.movies.playing() ||
                        deps_.newGame.interview() != nullptr || deps_.flow.playing()->holdsMenu();
  deps_.ui.setMenuDocument(menuHeld ? std::string_view{} : MenuDocument);
  // The walking state's tick (tamer.c:520): the game menu opens only while the player walks
  // freely, with no script, fade or dialogue box running; utils2.c: handlePause: no pause
  // during a fade (FADE_PROTECTION). The pad's Select options open the same menu and follow
  // both.
  const bool menuShut = !menuHeld && !deps_.flow.playing()->menuShutBy().empty();
  const bool fadeProtected = !menuHeld && deps_.flow.playing()->fadeProtected();
  deps_.ui.setMenuShut(menuShut);
  // Select/Back on a pad: the game menu's options page, straight away
  // (docs/modules/apps/game.md, «In-game options»). From Start's pause it ends the pause
  // first; with the menu open it switches it to the options page (or closes it when Select
  // opened it there); over another menu or where the menu is held it does nothing.
  // Select and Start held together ask for a bug report (ReportChord).
  const input::touch::ReportChordStep chord = reportChord_.tick(
      !menuHeld && deps_.input.devices().lastDevice() == input::DeviceKind::Gamepad,
      deps_.input.wasPressed("settings"), deps_.input.wasPressed("pause"),
      deps_.input.isDown("settings"), deps_.input.isDown("pause"), TickSeconds);
  if (chord.report) {
    state_.reportAsked = true;
    deps_.menuSounds.play(ui::UiCue::Confirm);
  }
  // The notebook lies over the menu, and the options key closes it.
  const bool optionsOpen =
      !menuHeld && !deps_.ui.isVisible(NotebookDocument) &&
      (deps_.ui.isVisible(MenuDocument) || (!deps_.ui.hasModal() && !menuShut));
  // The menu was closed by another path: the next settings press opens it again, not closes it.
  if (!deps_.ui.isVisible(MenuDocument)) {
    state_.optionsDirect = false;
  }
  // Co-op: menus and pause hold only this player's input; the world goes on (shared_pause.hpp).
  const bool coopShared = deps_.coop.sharesWorld();
  if (PlaySession* shared = deps_.flow.playing()) {
    shared->shareWorld(coopShared);
  }
  // Start's pause freezes everything but the box, menus and battle included (handlePause).
  return {.held = menuHeld,
          .shut = menuShut,
          .fadeProtected = fadeProtected,
          .optionsOpen = optionsOpen,
          .settingsPressed = !menuHeld && chord.select,
          .settingsAsked = optionsOpen && chord.select,
          .chordStart = chord.start,
          .coopShared = coopShared};
}

bool MenuTick::pause(const MenuState& menu) {
  const bool allowed = !menu.held && !menu.fadeProtected;
  PauseStep step = pauseBox_.tick(menu.chordStart, menu.settingsPressed, allowed);
  if (std::exchange(state_.focusLost, false) &&
      deps_.config.settings.tweaks.autoPause.value_or(false) && !step.closed) {
    const PauseStep lost = pauseBox_.focusLost(allowed);
    step.opened = step.opened || lost.opened;
    step.paused = lost.paused;
  }
  if (step.opened) {
    showPauseBox(menu.optionsOpen);
    deps_.menuSounds.play(ui::UiCue::Confirm);
  } else if (step.closed) {
    deps_.ui.hide(PauseBoxDocument);
    // Where the options are shut (a fight, a script) the key only ends the pause.
    if (menu.settingsPressed && !menu.settingsAsked) {
      deps_.input.endTick();
    }
  }
  if (!step.paused) {
    return false;
  }
  if (!step.opened && pauseDevice_ != deps_.input.devices().lastDevice()) {
    deps_.ui.hide(PauseBoxDocument);
    showPauseBox(menu.optionsOpen);
  }
  if (localScreensHoldWorld({.pauseBox = true}, menu.coopShared)) {
    return true;
  }
  deps_.input.endTick();
  return false;
}

void MenuTick::showPauseBox(bool optionsOpen) {
  deps_.ui.show(PauseBoxDocument, false, {{"options", optionsOpen}});
  pauseDevice_ = deps_.input.devices().lastDevice();
}

// A Folder battle's stances use the movement keys and the cross, and the card duel's table and
// the deck builder the keys; the duel's own menu is a menu like any other.
ui::MenuDirections MenuTick::menuDirections() const {
  const bool stances = stancesTakeDirections(deps_.ui);
  const bool duel = deps_.cardDuel != nullptr && deps_.cardDuel->table().tableHasKeys();
  const bool deck = deps_.cardDeck != nullptr && deps_.cardDeck->active();
  return {.movementKeys = !stances && !duel && !deck && !state_.typing, .cross = !stances};
}

void MenuTick::openMenus(const MenuState& menu) {
  if (deps_.flow.playing() != nullptr && deps_.input.wasPressed("menu")) {
    publishPlayerPoint(deps_.ui, deps_.flow.playing()->scene());
    deps_.flow.playing()->preparePauseMenu();
  }
  if (menu.settingsAsked) {
    const bool open = deps_.ui.isVisible(MenuDocument) && state_.optionsDirect;
    if (open) {
      deps_.ui.hide(MenuDocument);
      state_.optionsDirect = false;
    } else {
      // A menu another key opened (Tab) is already visible: the setting switches it to its
      // options page in place, without closing and reopening its box.
      publishPlayerPoint(deps_.ui, deps_.flow.playing()->scene());
      deps_.flow.playing()->preparePauseMenu();
      deps_.ui.setSetting(MenuStartPageSetting, std::string{"options"});
      if (!deps_.ui.isVisible(MenuDocument)) {
        deps_.ui.show(MenuDocument, true);
      }
      deps_.ui.setSetting(MenuStartPageSetting, std::string{});
      state_.optionsDirect = true;
    }
    deps_.menuSounds.play(open ? ui::UiCue::Cancel : ui::UiCue::Confirm);
  }
  // M: the island map (world_map.hpp), where the game menu could open; M or cancel close it.
  if (PlaySession* play = deps_.flow.playing(); play != nullptr && !menu.held) {
    const bool canOpen = !menu.shut && !menu.fadeProtected && !deps_.ui.hasModal();
    play->pressWorldMap(deps_.input, canOpen);
    play->pressCare(deps_.input, canOpen);
  }
}

} // namespace dwe::app
