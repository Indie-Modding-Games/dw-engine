#include "world_map/WorldMapPainting.hpp"

#include <utility>

#include "world_map.hpp"

namespace dwe::app {

void WorldMapPainting::ask(const WorldMapLayout& layout, std::vector<bool> known) {
  layout_ = &layout;
  asked_ = std::move(known);
  if (!painting_.started() && asked_ != painted_) {
    paint();
  }
}

std::optional<assets::Image> WorldMapPainting::poll() {
  auto image = painting_.poll();
  if (image && asked_ != painted_) {
    paint();
  }
  return image;
}

void WorldMapPainting::paint() {
  painted_ = asked_;
  painting_.start([painter = painter_, picture = worldMapPicture(*layout_, asked_)] {
    return painter(picture);
  });
}

assets::Image WorldMapPainting::paintIsland(const ui::WorldMapPicture& picture) {
  return ui::paintWorldMap(picture);
}

} // namespace dwe::app
