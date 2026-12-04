#include "flow/GameStarts.hpp"

#include <dwe/core/log.hpp>

#include "autotest/Autotest.hpp"
#include "net/CoopLink.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

core::Result<void> GameStarts::first(const Options& options) {
  Autotest* autotest = deps_.autotest;
  if ((autotest != nullptr && !autotest->startsAtMainMenu()) || options.newGame || options.load ||
      options.startMap) {
    deps_.commands.drop(autotest);
    if (auto started =
            deps_.flow.play({.load = options.load,
                             .backup = false,
                             .saveTo = std::nullopt,
                             .choice = autotest ? autotest->newGameNames() : std::nullopt});
        !started) {
      return std::unexpected{started.error()};
    }
    if (const auto moment = deps_.flow.playing()->takeMovieRequest()) {
      deps_.movies.play(*moment);
    }
  } else if (deps_.movies.play(MovieMoment::Boot)) {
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
    deps_.title.startFailed(start, deps_.flow.saveFailed());
    return;
  }
  deps_.clock.restart();
  deps_.coop.rooms().gameStarted(start, *deps_.flow.playing());
  // A finished game's movie plays before its field (main.c: main, MAIN_STATE 2).
  if (const auto moment = deps_.flow.playing()->takeMovieRequest()) {
    deps_.movies.play(*moment);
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
