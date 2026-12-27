#include "loop/FrameUpdate.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "card_duel/CardDuelScreen.hpp"
#include "card_duel/CardTableMusic.hpp"
#include "coop/hud/CoopHud.hpp"
#include "core/settings/SettingsApply.hpp"
#include "core/ui/UiShell.hpp"
#include "dev/control/RemoteControl.hpp"
#include "flow/GameStarts.hpp"
#include "flow/MovieFlow.hpp"
#include "flow/NewGameFlow.hpp"
#include "launcher_hand_off.hpp"
#include "loop/FrameClock.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"
#include "platform/PlatformShell.hpp"

namespace dwe::app {

FrameUpdate::FrameUpdate(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {
  deps_.events.subscribe<GameExitChosen>(*this);
  deps_.events.subscribe<GameEnded>(*this);
}

FrameUpdate::~FrameUpdate() {
  deps_.events.unsubscribe(*this);
}

void FrameUpdate::onEvent(const GameExitChosen& event) {
  if (event.exit == GameExit::ToTitle) {
    exits_.toTitle = true;
  } else {
    exits_.quit = true;
  }
}

void FrameUpdate::update() {
  endGames();
  updateGame();
  const double seconds = coopHudSeconds(state_.ticks, state_.ticksPerTick, TickSeconds);
  deps_.coop.present().advance(seconds);
  deps_.tableMusic.update(seconds, cardTableMoment(deps_.cardDuel),
                          deps_.cardDuel.shown().look.music);
}

void FrameUpdate::endGames() {
  const Exits exits = std::exchange(exits_, {});
  if (deps_.flow.playing() != nullptr && exits.toTitle) {
    // As the original after its ending (main.c: main): the game is torn down whole and the title
    // screen comes back.
    core::logDebug("[port:save] main (main.c:3522-3527): back to the title screen");
    deps_.flow.toTitle();
    deps_.fade.setDarkness(0.0F);
    deps_.fade.setWhiteness(0.0F);
    deps_.title.showBoot();
  }
  deps_.coop.rooms().leaveIfHostLeft();
  if (deps_.flow.playing() != nullptr && exits.quit) {
    // The pause menu's quit, confirmed: the game is saved (quickSave, in its handler) and this
    // closes the window, as the title screen's quit does.
    core::logInfo("game: the player saved and quit from the pause menu");
    if (deps_.launcherRun) {
      returnToLauncher();
    }
    state_.running = false;
  }
}

void FrameUpdate::updateGame() {
  if (const auto start =
          deps_.newGame.update(state_.gameSeconds, deps_.shell.device(), deps_.fade)) {
    deps_.starts.begin(*start);
  }
  // Where between the last two ticks the frame is drawn: the clock's, or the control channel's
  // while it holds the logic paused at one (captures of smooth motion).
  RemoteControl* control = deps_.control;
  state_.drawAlpha =
      static_cast<float>(control != nullptr && control->drawAlpha() ? *control->drawAlpha()
                                                                    : deps_.clock.step().alpha());
  deps_.versus.update(state_.gameSeconds, state_.drawAlpha, deps_.settings.graphics().options());
  if (PlaySession* play = deps_.flow.playing()) {
    updatePlay(*play);
  } else {
    deps_.commands.drop(deps_.autotest);
    deps_.coop.present().noGame();
  }
}

void FrameUpdate::updatePlay(PlaySession& play) {
  deps_.coop.present().beforeUpdate(&play);
  play.update(deps_.commands, deps_.autotest, deps_.frameStats, state_.gameSeconds,
              state_.drawAlpha);
  deps_.coop.present().afterUpdate(&play);
  deps_.fade.setDarkness(play.fadeLevel());
  deps_.fade.setWhiteness(play.whiteLevel());
  deps_.ui.mapChange().show(play.scene(), play.fadeLevel());
  // The play's update publishes outside the tick phases: what it published reaches its subscribers
  // here, so the ending's movie starts on this frame.
  deps_.events.drain();
  if (std::exchange(ended_, false)) {
    // The ending closes the game before its movie, then the title (main.c: main, MAIN_STATE 3).
    deps_.movies.playOver(MovieMoment::Ending);
    if (!deps_.movies.play(MovieMoment::Ending)) {
      deps_.starts.afterMovie();
    }
  }
}

} // namespace dwe::app
