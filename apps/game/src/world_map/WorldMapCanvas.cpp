#include "world_map/WorldMapCanvas.hpp"

#include <CoreLog.hpp>

#include <utility>

namespace dwe::app {

WorldMapDrawer* WorldMapCanvas::drawer(render::Renderer& renderer) {
  if (!std::exchange(drawerTried_, true)) {
    making_.start([&renderer, files = files_] { return WorldMapDrawer::create(renderer, *files); });
  }
  if (auto made = making_.poll()) {
    if (*made) {
      drawer_ = std::make_unique<WorldMapDrawer>(std::move(**made));
    } else {
      core::logWarning("world map: the picture cannot be drawn: {}", made->error().message);
    }
  }
  return drawer_.get();
}

void WorldMapCanvas::prepare(render::Renderer& renderer,
                             std::span<const game::world_chart::Picture> pictures) {
  if (WorldMapDrawer* made = drawer(renderer)) {
    made->getReady(pictures);
  }
}

void WorldMapCanvas::close() {
  if (drawer_ != nullptr) {
    drawer_->close();
  }
  shown_ = nullptr;
}

void WorldMapCanvas::compose(render::Renderer& renderer, const WorldMapPicture& picture) {
  WorldMapDrawer* made = drawer(renderer);
  if (made == nullptr) {
    return;
  }
  if (!std::exchange(opened_, true)) {
    made->open(picture.visit);
  }
  made->compose(picture);
  shown_ = made;
}

std::span<render::Drawer* const> WorldMapCanvas::drawers() const {
  return shown_ != nullptr ? std::span<render::Drawer* const>{&shown_, 1}
                           : std::span<render::Drawer* const>{};
}

} // namespace dwe::app
