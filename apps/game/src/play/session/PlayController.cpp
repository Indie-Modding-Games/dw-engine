#include "play/session/PlayController.hpp"

#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <GameSession.hpp>
#include <ScreenSettings.hpp>
#include <SessionFieldFacts.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Composition.hpp"
#include "chart_requirements.hpp"
#include "common.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "flow/options/NamingBox.hpp"
#include "flow/title/TitleScreen.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "save_command.hpp"
#include "session_start.hpp"
#include "story/text/StoryTextbox.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

// The pause menu's quit question: a co-op guest leaves the room, a launcher run goes back to the
// launcher, anything else closes the game.
constexpr std::string_view QuitQuestion = "save.quit_confirm";
constexpr std::string_view CoopGuestQuitQuestion = "save.coop_guest_quit_confirm";
constexpr std::string_view LauncherQuitQuestion = "save.launcher_confirm";

std::string_view quitQuestion(bool coopGuest, bool returnsToLauncher) {
  if (coopGuest) {
    return CoopGuestQuitQuestion;
  }
  return returnsToLauncher ? LauncherQuitQuestion : QuitQuestion;
}

} // namespace

void PlayController::quickSaveFromMenu() {
  // The pause menu's save entry: writes the game at once, in any safe moment (the menu itself only
  // opens there, but the guard keeps scripts and routes honest, as to_title's does).
  if (playing::safeForMenuEntry(parts_)) {
    parts_.core.ui.hide(MenuDocument);
    quickSave();
  }
}

void PlayController::askToTitle() {
  if (!playing::safeForMenuEntry(parts_)) {
    return;
  }
  parts_.core.ui.hide(MenuDocument);
  screens::publish(
      parts_.core.ui,
      dialogSettings({.text = parts_.coop.coopGuest ? "save.coop_guest_to_title_confirm"
                                                    : "save.to_title_confirm",
                      .file = {},
                      .question = true,
                      .startOnYes = false}),
      "dialog.revision");
  parts_.core.ui.show(DialogDocument, true);
  parts_.flags.toTitleAsked = true;
  parts_.flags.lockNoticeShown = false;
}

void PlayController::worldMapAction(const ui::UiValue& action) {
  WorldMapScreen& map = parts_.venues.worldMapScreen;
  const auto* name = std::get_if<std::string>(&action);
  if (name == nullptr || !map.isOpen()) {
    return;
  }
  switch (map.stage().press(*name)) {
  case WorldMapAnswer::Stay:
    return;
  case WorldMapAnswer::Leave:
    map.close();
    return;
  case WorldMapAnswer::GoToFriend: {
    const WorldMapFriends& friends = map.stage().friends();
    goToPlayer(static_cast<double>(friends.players()[*friends.picked()].id));
    return;
  }
  }
}

void PlayController::goToPlayer(const ui::UiValue& player) {
  if (const double* id = std::get_if<double>(&player);
      id != nullptr && *id >= 0.0 && *id < static_cast<double>(game::coop::MaxPlayers)) {
    parts_.coop.coopGoTo = static_cast<game::coop::PlayerId>(*id);
    parts_.venues.worldMapScreen.close();
  }
}

void PlayController::attach() {
  parts_.core.composition.modules().events.subscribe<StoryLockNoticed>(*this);
  SharedCommands& shared = parts_.core.composition.shared();
  shared.dialog.targets().add(parts_.story.sleepScreen, DialogAnswerOrder::Sleep);
  shared.dialog.targets().add(parts_.menus.gymScreen.batch(), DialogAnswerOrder::Gym);
  shared.dialog.targets().add(*this, DialogAnswerOrder::Play);
  shared.menu.targets().add(*this, MenuButtonOrder::Play);
  shared.quit.targets().add(*this, QuitOrder::Play);
  shared.story.targets().add(*this, StoryOrder::Play);
}

void PlayController::detach() {
  parts_.core.composition.modules().events.unsubscribe(*this);
  SharedCommands& shared = parts_.core.composition.shared();
  shared.dialog.targets().remove(parts_.story.sleepScreen);
  shared.dialog.targets().remove(parts_.menus.gymScreen.batch());
  shared.dialog.targets().remove(*this);
  shared.menu.targets().remove(*this);
  shared.quit.targets().remove(*this);
  shared.story.targets().remove(*this);
}

bool PlayController::pressStory(const StoryPress& press) {
  return parts_.story.storyTextbox && parts_.story.storyTextbox->press(press);
}

bool PlayController::askNaming(const NamingAsk& ask) {
  return parts_.scenes.namingBox != nullptr && parts_.scenes.namingBox->ask(ask);
}

bool PlayController::pressMenu() {
  // The walking state's tick (tamer.c:520).
  if (const std::string_view shutBy = playing::menuShutBy(parts_); !shutBy.empty()) {
    core::logDebug("[port:menu] walking state (tamer.c:520): the menu stays shut ({})", shutBy);
    return true;
  }
  parts_.hud.partnerMenu.publishPlayer(true);
  return false;
}

bool PlayController::quit() {
  // The pause menu's quit entry, before the app's bare quit (QuitOrder::App): the player is
  // asked to save first; yes writes the quick save and closes the game, no stays in it (the
  // dialog's cancel also answers no, so it can never quit by accident).
  if (playing::safeForMenuEntry(parts_)) {
    parts_.core.ui.hide(MenuDocument);
    screens::publish(parts_.core.ui,
                     dialogSettings({.text = std::string{quitQuestion(
                                         parts_.coop.coopGuest, parts_.core.returnsToLauncher)},
                                     .file = {},
                                     .question = true,
                                     .startOnYes = true}),
                     "dialog.revision");
    parts_.core.ui.show(DialogDocument, true);
    parts_.flags.quitAsked = true;
    parts_.flags.lockNoticeShown = false;
  }
  return true;
}

bool PlayController::answerDialog(const ui::UiValue& answer) {
  if (parts_.flags.lockNoticeShown) {
    parts_.core.ui.hide(DialogDocument);
    parts_.flags.lockNoticeShown = false;
    return true;
  }
  if (parts_.flags.toTitleAsked) {
    const bool* yes = std::get_if<bool>(&answer);
    parts_.core.ui.hide(DialogDocument);
    parts_.flags.toTitleAsked = false;
    if (yes != nullptr && *yes) {
      parts_.core.composition.modules().events.publish(GameExitChosen{.exit = GameExit::ToTitle});
    }
    return true;
  }
  if (parts_.flags.quitAsked) {
    const bool* yes = std::get_if<bool>(&answer);
    parts_.core.ui.hide(DialogDocument);
    parts_.flags.quitAsked = false;
    // Yes: the game writes its save once, and only then the app closes; a failed write shows its
    // notice and the game goes on, so no progress is lost quietly. A co-op guest's game has nothing
    // of its own to save: yes closes it.
    if (yes != nullptr && *yes && (parts_.coop.coopGuest || quickSave())) {
      parts_.core.composition.modules().events.publish(GameExitChosen{.exit = GameExit::Quit});
    }
    return true;
  }
  return false;
}

void PlayController::showLockNotice(const std::string& textKey) {
  if (parts_.core.ui.isVisible(DialogDocument)) {
    return;
  }
  screens::publish(
      parts_.core.ui,
      dialogSettings({.text = textKey, .file = {}, .question = false, .startOnYes = false}),
      "dialog.revision");
  parts_.core.ui.show(DialogDocument, true);
  parts_.flags.lockNoticeShown = true;
}

bool PlayController::quickSave() {
  if (parts_.coop.coopGuest) {
    // A co-op guest's game is the host's world: it is never saved, here or anywhere.
    showLockNotice("save.coop_guest");
    return false;
  }
  session::GameSession& session = *parts_.core.game.session;
  const std::optional<game::save::SlotId> home = session.saves().homeSlot();
  std::vector<game::save::SlotInfo> listed;
  if (const game::save::SaveSlots* slots = session.saves().slots(); slots != nullptr) {
    listed = slots->list();
  } else {
    // A session with no save storage (a run that must not write, --saves-less autotests): the
    // quick save has nowhere to go.
    core::logWarning("play session: the quick save found no save storage");
    showLockNotice("save.failed");
    return false;
  }
  const std::optional<game::save::SlotId> slot = quickSaveSlot(home, listed);
  if (!slot) {
    // Every manual slot holds a game and this playthrough has no home: nowhere to write.
    core::logWarning("play session: the quick save found no manual slot");
    showLockNotice("save.slots.full");
    return false;
  }
  if (auto saved = session.saves().save(*slot); !saved) {
    core::logError("play session: the quick save failed: {}", saved.error().message);
    showLockNotice("save.failed");
    return false;
  }
  // A written save shows the save indicator on its own (savesWritten, in update()).
  return true;
}

} // namespace dwe::app
