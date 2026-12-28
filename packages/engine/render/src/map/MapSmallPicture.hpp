#pragma once

#include <AssetsImage.hpp>

namespace dwe::render {

struct MapSceneData;

// The map's picture by day, opaque and half the background's size, for what shows the map from far:
// the minimap.
[[nodiscard]] assets::Image smallPictureOf(const MapSceneData& scene);

} // namespace dwe::render
