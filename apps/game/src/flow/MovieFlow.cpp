#include "flow/MovieFlow.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "autotest/Autotest.hpp"
#include "flow/title/TitleOptions.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace {

// Where main.c calls playMovie for each moment.
int movieCallSite(MovieMoment moment) {
  switch (moment) {
  case MovieMoment::Boot:
    return 3427;
  case MovieMoment::NewGame:
    return 3442;
  case MovieMoment::ClearedLoad:
    return 3476;
  case MovieMoment::Ending:
    return 3527;
  }
  return 0;
}

} // namespace

MoviePlayer::MoviePlayer(render::Renderer& renderer, audio::Audio& sound,
                         const assets::VirtualFileSystem& files, const Options& options,
                         const Autotest* autotest) {
  if (autotest != nullptr && !autotest->playsMovies()) {
    return;
  }
  rules_ = loadMovieRules(files, options.ruleset);
  if (auto screen = MovieScreen::create(renderer, sound); screen && rules_) {
    screen_ = std::move(*screen);
  } else if (!screen) {
    core::logWarning("movies: {}", screen.error().message);
  }
}

void MovieFlow::press(const input::InputState& input) {
  deps_.player.screen()->tick(input);
}

void MovieFlow::sync() {
  if (!playing()) {
    deps_.screens.remove(*this);
  }
}

bool MovieFlow::play(MovieMoment moment) {
  MovieScreen* movies = deps_.player.screen();
  if (movies == nullptr) {
    return false;
  }
  // The music stops before a movie and starts again after it (main.c:3441 finalizeMusic,
  // playMovie, initializeMusic): a game playing under the movie holds its music until finish.
  core::logDebug("[port:movie] playMovie (main.c:{}): movie {} '{}'", movieCallSite(moment),
                 static_cast<int>(moment), deps_.player.rules().of(moment).file);
  movies->picture().setFillWindow(
      deps_.settings.graphics.widescreenPictures.value_or(WidescreenPicturesDefault));
  if (!movies->play(deps_.files, deps_.player.rules().of(moment))) {
    return false;
  }
  if (PlaySession* play = deps_.flow.playing()) {
    play->holdMusicForMovie(true);
  }
  deps_.title.hide();
  played_ = true;
  if (!deps_.screens.contains(*this)) {
    deps_.screens.push(*this);
  }
  return true;
}

void MovieFlow::idle(bool landing) {
  if (deps_.flow.playing() != nullptr || !landing) {
    titleIdleTicks_ = 0;
    return;
  }
  const std::uint32_t frames = deps_.player.screen() ? deps_.player.rules().landingIdleFrames : 0;
  if (deps_.player.screen() && replayBoot_ && ++titleIdleTicks_ >= frames) {
    core::logDebug("[port:movie] runLandingScreen (main.c:3604): {} ticks on the \"Press "
                   "Start\" screen without Start, the boot movie again",
                   frames);
    titleIdleTicks_ = 0;
    replayBoot_ = play(MovieMoment::Boot);
    titleAfter_ = replayBoot_;
  }
}

void MovieFlow::playOver(MovieMoment moment) {
  if (moment == MovieMoment::Ending) {
    deps_.title.menu().offerNewGamePlus();
    deps_.flow.toTitle();
    titleAfter_ = true;
    next_ = movieAfter(moment);
  }
}

bool MovieFlow::update(double gameSeconds) {
  MovieScreen* movies = deps_.player.screen();
  if (movies == nullptr) {
    return false;
  }
  movies->update(gameSeconds);
  if (played_ && !movies->playing()) {
    played_ = false;
    return true;
  }
  return false;
}

std::optional<PlayStart> MovieFlow::finish() {
  core::logDebug("[port:movie] playMovie (main.c:3443): the movie is over");
  if (PlaySession* play = deps_.flow.playing()) {
    play->holdMusicForMovie(false);
  }
  if (const auto next = std::exchange(next_, std::nullopt); next && play(*next)) {
    // main.c: main goes round its loop: the boot movie, then the "Press Start" screen.
    titleIdleTicks_ = 0;
    return std::nullopt;
  }
  std::optional<PlayStart> start = std::exchange(startAfter_, std::nullopt);
  if (!start && std::exchange(titleAfter_, false)) {
    // After the boot movie, the "Press Start" screen (main.c: main, runLandingScreen).
    deps_.title.showBoot();
  }
  titleIdleTicks_ = 0;
  return start;
}

} // namespace dwe::app
