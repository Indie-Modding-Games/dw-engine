#include "movie/MoviePicture.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "movie_rules.hpp"

namespace dwe::app {

MoviePicture::MoviePicture(render::Renderer& renderer, MovieDrawer quads)
    : renderer_(&renderer), quads_(std::move(quads)) {}

core::Result<void> MoviePicture::open(const video::MovieInfo& info) {
  auto texture = renderer_->queueTexture({.width = info.width, .height = info.height});
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  texture_ = *texture;
  return {};
}

void MoviePicture::upload(const video::MoviePlayer& player) {
  if (!texture_) {
    return;
  }
  const auto& info = player.info();
  if (auto updated = renderer_->queueTextureUpdate(
          *texture_, {.x = 0, .y = 0, .width = info.width, .height = info.height},
          player.picture());
      !updated) {
    core::logWarning("movie picture not shown: {}", updated.error().message);
  }
}

// The picture where movieFrame puts it: on the original's screen fitted to the window, or fitted to
// the window alone with fillWindow_.
void MoviePicture::place(const video::MoviePlayer& player) {
  quads_.clear();
  if (!texture_ || player.picture().empty()) {
    return;
  }
  const rhi::Extent target = renderer_->targetExtent();
  const auto& info = player.info();
  const MovieFrame frame =
      movieFrame(static_cast<float>(target.width), static_cast<float>(target.height),
                 static_cast<float>(info.width), static_cast<float>(info.height), fillWindow_);
  quads_.add({.position = glm::vec2{frame.left, frame.top},
              .size = glm::vec2{frame.width, frame.height},
              .texture = *texture_});
}

void MoviePicture::close() {
  if (texture_) {
    renderer_->destroyTexture(*texture_);
    texture_.reset();
  }
  quads_.clear();
}

} // namespace dwe::app
