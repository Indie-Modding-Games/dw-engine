#pragma once

#include <AssetsImage.hpp>
#include <MapDocument.hpp>
#include <UiMinimap.hpp>

namespace dwe::app {

// A map's small picture as the minimap lays it under its grid: with where the flat ground of each
// cell falls on it, through the map's own camera; empty when the camera looks too low to show it.
[[nodiscard]] ui::MinimapPicture minimapPictureOf(const assets::Image& picture,
                                                  const assets::MapDocument& map,
                                                  const ui::MinimapGrid& grid);

} // namespace dwe::app
