#pragma once

#include <Audio.hpp>
#include <CoreError.hpp>
#include <InputState.hpp>
#include <MoviePlayer.hpp>
#include <Renderer.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "movie/MovieClock.hpp"
#include "movie/MoviePicture.hpp"
#include "movie_drawer.hpp"
#include "movie_rules.hpp"

namespace dwe::app {

// Plays the packs' movies over a black screen: the picture letterboxed as the original shows it
// (320 x 176 at line 32 of a 320 x 240 screen, mov.c: MOV_playMovie), scaled to the window, or
// the picture alone fitted to the window (setFillWindow; movieFrame), and the sound on the music
// bus, whose position is the clock the pictures follow.
class MovieScreen {
  // Only create builds one, which needs make_unique to reach the constructor.
  struct Key {
    explicit Key() = default;
  };

public:
  static core::Result<std::unique_ptr<MovieScreen>> create(render::Renderer& renderer,
                                                           audio::Audio& sound);

  MovieScreen(const MovieScreen&) = delete;
  MovieScreen& operator=(const MovieScreen&) = delete;
  MovieScreen(MovieScreen&&) = delete;
  MovieScreen& operator=(MovieScreen&&) = delete;
  ~MovieScreen();
  MovieScreen(Key /*key*/, render::Renderer& renderer, audio::Audio& sound, MovieDrawer quads)
      : clock_(sound), picture_(renderer, std::move(quads)) {}

  // Starts a movie; false, with a warning, when it cannot play (a pack without it, an old
  // extraction), and the caller goes on as if it had ended, as the original does when the file is
  // not on the disc.
  bool play(const assets::VirtualFileSystem& files, const MovieRule& rule);

  [[nodiscard]] bool playing() const { return player_.has_value(); }

  // Once per tick: Start, confirm or cancel ends a skippable movie.
  void tick(const input::InputState& input);

  // Once per frame: moves the clock, shows the picture of the moment and ends the movie at its
  // last frame.
  void update(double frameSeconds);

  // Where the picture goes: its drawers, the texture filter and the «widescreen pictures» option.
  [[nodiscard]] auto& picture(this auto& self) { return self.picture_; }

private:
  void stop();

  MovieClock clock_;
  MoviePicture picture_;
  std::optional<video::MoviePlayer> player_;
  std::string file_;
  bool skippable_ = true;
  // Set once a tick has seen no skip key since the movie started.
  bool armed_ = false;
};

} // namespace dwe::app
