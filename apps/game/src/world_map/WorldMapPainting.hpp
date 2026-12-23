#pragma once

#include <AssetsImage.hpp>
#include <UiWorldMap.hpp>

#include <optional>
#include <vector>

#include "world_map/WorldMapErrand.hpp"

namespace dwe::app {

struct WorldMapLayout;

// The island painted from the layout with the areas the player knows, for the interfaces that draw
// it (world_map.image). It takes long, so it is painted off the frame, and again only when he
// knows other areas.
class WorldMapPainting {
public:
  using Painter = assets::Image (*)(const ui::WorldMapPicture& picture);

  explicit WorldMapPainting(Painter painter = &paintIsland) : painter_{painter} {}

  // The layout must outlive it.
  void ask(const WorldMapLayout& layout, std::vector<bool> known);
  // The areas it was last asked for with.
  [[nodiscard]] const std::vector<bool>& known() const { return asked_; }
  // A picture just painted, once.
  std::optional<assets::Image> poll();

private:
  static assets::Image paintIsland(const ui::WorldMapPicture& picture);
  void paint();

  Painter painter_;
  const WorldMapLayout* layout_ = nullptr;
  std::vector<bool> asked_;
  std::vector<bool> painted_;
  WorldMapErrand<assets::Image> painting_;
};

} // namespace dwe::app
