#pragma once

#include <ModeCatalog.hpp>
#include <Ui.hpp>

#include <string_view>

#include "flow/MovieFlow.hpp"
#include "flow/NewGameFlow.hpp"
#include "flow/PlayFlow.hpp"
#include "flow/title/TitleScreen.hpp"
#include "loop/FrameClock.hpp"

namespace dwe::app {

// The standalone mode a run started in (--mode), for its entry screen.
inline constexpr std::string_view EntryModeSetting = "entry.mode";

class Autotest;
class CoopLink;
struct SessionCommands;

// How a game starts: from the title, after the opening's questions, after a movie or from the
// command line (main.c: main's states).
class GameStarts {
public:
  struct Deps {
    PlayFlow& flow;
    TitleScreen& title;
    MovieFlow& movies;
    NewGameFlow& newGame;
    FrameClock& clock;
    SessionCommands& commands;
    Autotest* autotest;
    CoopLink& coop;
    const game::modes::ModeCatalog& modes;
    ui::Ui& ui;
  };

  explicit GameStarts(const Deps& deps) : deps_{deps} {}

  // The game starts at the title screen, with no game; --new-game, --load, --start and an autotest
  // whose route does not ask for the main menu start playing. --mode starts a new game in a mode of
  // the list, or opens a standalone mode's own screen instead of the title.
  [[nodiscard]] core::Result<void> first(const Options& options);
  void start(const PlayStart& start);
  // A new game: its movie, then its first map (main.c: main, MAIN_STATE 0).
  void begin(const PlayStart& start);
  // A new game asks the opening's questions first (main.c: main: newGameScene).
  void ask(const PlayStart& start);
  // After a movie: the game that waited for it, or the title.
  void afterMovie();

private:
  [[nodiscard]] core::Result<void> startMode(const Options& options);
  [[nodiscard]] core::Result<void> playNow(const PlayStart& start);
  void playFinishedGameMovie();

  Deps deps_;
};

} // namespace dwe::app
