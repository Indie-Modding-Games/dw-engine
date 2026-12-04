#pragma once

#include <FeatureScreen.hpp>
#include <ScreenStack.hpp>
#include <dwe/audio/output.hpp>

#include <cstdint>
#include <memory>
#include <optional>

#include "core/settings/UserSettings.hpp"
#include "flow/PlayFlow.hpp"
#include "flow/title/TitleScreen.hpp"
#include "movie_rules.hpp"
#include "movie_screen.hpp"

namespace dwe::app {

class Autotest;

// The original's movies (apps/docs/architecture/movies.md). None in an autotest, whose routes
// start where they say, unless its route asks for them (movies: true).
class MoviePlayer {
public:
  MoviePlayer(render::Renderer& renderer, audio::Audio& sound,
              const assets::VirtualFileSystem& files, const Options& options,
              const Autotest* autotest);

  [[nodiscard]] MovieScreen* screen() const { return screen_.get(); }
  [[nodiscard]] const MovieRules& rules() const { return *rules_; }
  [[nodiscard]] bool playing() const { return screen_ && screen_->playing(); }
  void close() { screen_.reset(); }

private:
  std::optional<MovieRules> rules_;
  std::unique_ptr<MovieScreen> screen_;
};

// What plays a movie and what waits for it: the title, a game to start, or the next movie
// (main.c: main). While a movie plays it is the screen on top: it takes the tick and nothing else
// runs.
class MovieFlow final : public modules::FeatureScreen {
public:
  struct Deps {
    MoviePlayer& player;
    const assets::VirtualFileSystem& files;
    const UserSettings& settings;
    PlayFlow& flow;
    TitleScreen& title;
    modules::ScreenStack& screens;
  };

  explicit MovieFlow(const Deps& deps) : deps_{deps} {}

  [[nodiscard]] std::string_view name() const override { return "movie"; }
  void press(const input::InputState& input) override;

  bool play(MovieMoment moment);
  [[nodiscard]] bool playing() const { return deps_.player.playing(); }
  // Keeps the screen on the stack only while a movie plays.
  void sync();
  // The boot movie plays again after the "Press Start" screen idled long enough.
  void idle(bool landing);
  // A finished game's movie: the ending's closes the game first and goes to the title after.
  void playOver(MovieMoment moment);
  // Advances the movie; true when the one that played is over.
  [[nodiscard]] bool update(double gameSeconds);
  // After a movie: the next movie, the game that waited for it (returned), or the title.
  [[nodiscard]] std::optional<PlayStart> finish();
  void startAfter(const PlayStart& start) { startAfter_ = start; }
  void titleAfter() { titleAfter_ = true; }

private:
  Deps deps_;
  std::optional<PlayStart> startAfter_;
  bool titleAfter_ = false;
  bool played_ = false;
  std::uint32_t titleIdleTicks_ = 0;
  std::optional<MovieMoment> next_;
  bool replayBoot_ = true;
};

} // namespace dwe::app
