#pragma once

#include <CoreError.hpp>
#include <MoviePlayer.hpp>
#include <Renderer.hpp>

#include <optional>

#include "movie_drawer.hpp"

namespace dwe::app {

// A movie's picture: the texture its frames go to and the quad that shows it on the window.
class MoviePicture {
public:
  MoviePicture(render::Renderer& renderer, MovieDrawer quads);

  // A texture the size of the movie's frames.
  core::Result<void> open(const video::MovieInfo& info);
  [[nodiscard]] bool opened() const { return texture_.has_value(); }
  // The player's picture into the texture, after it changed.
  void upload(const video::MoviePlayer& player);
  // The quad where movieFrame puts the picture.
  void place(const video::MoviePlayer& player);
  void close();

  // Whether the picture fills the window with its shape kept (the «widescreen pictures» option)
  // instead of sitting on the original's 4:3 screen; from the next frame drawn.
  void setFillWindow(bool fill) { fillWindow_ = fill; }
  // Draws the picture; nothing when no movie plays.
  [[nodiscard]] render::Drawer& drawer() { return quads_; }
  // The frame's post pass while a movie shows: the upscaled picture's sharpen, or nothing.
  [[nodiscard]] render::Drawer* postDrawer() { return quads_.post(); }
  // The texture filter «upscaled»: the picture upscaled and sharpened instead of stretched.
  void setUpscaled(bool upscaled) { quads_.setUpscaled(upscaled); }

private:
  render::Renderer* renderer_;
  MovieDrawer quads_;
  std::optional<render::TextureId> texture_;
  bool fillWindow_ = true;
};

} // namespace dwe::app
