#include "flow/GameStarts.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Ruleset.hpp>

#include "autotest/Autotest.hpp"
#include "core/ui/Messages.hpp"
#include "net/CoopLink.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

core::Result<void> GameStarts::playNow(const PlayStart& start) {
  deps_.commands.drop(deps_.autotest);
  if (auto started = deps_.flow.play(start); !started) {
    return std::unexpected{started.error()};
  }
  playFinishedGameMovie();
  return {};
}

// A standalone mode shows its entry screen, with the mode's id in entry.mode; a mode of the new
// game's list starts a new game in it, as the list would.
core::Result<void> GameStarts::startMode(const Options& options) {
  const game::modes::GameMode* mode = deps_.modes.findAny(*options.mode);
  if (mode == nullptr) {
    return core::fail(core::formatMessage(messages::NoSuchMode, *options.mode));
  }
  if (!mode->startsInField()) {
    core::logInfo("{}", core::formatMessage(messages::ModeEntry, mode->id, mode->entry));
    deps_.ui.setSetting(EntryModeSetting, mode->id);
    deps_.ui.show(mode->entry, true);
    return {};
  }
  const bool rulesetGiven = options.ruleset != ruleset::OriginalRuleset;
  return playNow({.load = std::nullopt,
                  .backup = false,
                  .saveTo = std::nullopt,
                  .choice = deps_.autotest ? deps_.autotest->newGameNames() : std::nullopt,
                  .rulesetId = rulesetGiven ? std::nullopt : std::optional{mode->ruleset},
                  .modeId = mode->id,
                  .battle = mode->battle});
}

core::Result<void> GameStarts::first(const Options& options) {
  Autotest* autotest = deps_.autotest;
  if (options.mode) {
    return startMode(options);
  }
  if ((autotest != nullptr && !autotest->startsAtMainMenu()) || options.newGame || options.load ||
      options.startMap) {
    return playNow({.load = options.load,
                    .backup = false,
                    .saveTo = std::nullopt,
                    .choice = autotest ? autotest->newGameNames() : std::nullopt});
  }
  if (deps_.movies.play(MovieMoment::Boot)) {
    deps_.movies.titleAfter();
  } else if (autotest != nullptr && !autotest->startsAtBootScreen()) {
    // A route starts at the main menu itself, unless it asks for the screen before it.
    deps_.title.show();
  } else {
    deps_.title.showBoot();
  }
  return {};
}

void GameStarts::start(const PlayStart& start) {
  deps_.commands.drop(deps_.autotest);
  if (auto started = deps_.flow.play(start); !started) {
    core::logError("game: {}", started.error().message);
    deps_.title.startFailed(start, deps_.flow.saveFailed(), started.error().message);
    return;
  }
  deps_.clock.restart();
  deps_.coop.rooms().gameStarted(start, *deps_.flow.playing());
  // A finished game's movie plays before its field (main.c: main, MAIN_STATE 2).
  playFinishedGameMovie();
}

void GameStarts::playFinishedGameMovie() {
  if (deps_.flow.playing()->loadedFinishedGame()) {
    deps_.movies.play(MovieMoment::ClearedLoad);
  }
}

void GameStarts::afterMovie() {
  if (const auto start = deps_.movies.finish()) {
    this->start(*start);
  }
}

void GameStarts::begin(const PlayStart& start) {
  if (deps_.movies.play(MovieMoment::NewGame)) {
    deps_.movies.startAfter(start);
  } else {
    this->start(start);
  }
}

void GameStarts::ask(const PlayStart& start) {
  if (!deps_.newGame.ask(start)) {
    begin(start);
    return;
  }
  deps_.title.hide();
  // Building the scene is not game time.
  deps_.clock.restart();
}

} // namespace dwe::app
