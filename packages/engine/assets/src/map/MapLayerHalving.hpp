#pragma once

#include <string_view>

namespace dwe::assets {

struct MapLayerImages;
struct MapLayers;

// The cover's red is a depth, the shore's channels are distances and the flows' a mask and a light:
// numbers, not colours.
[[nodiscard]] bool holdsNumbers(const MapLayers& layers, std::string_view name);

// Halves the sides of the pictures of light, and of those with two pixels or more in a background
// pixel. Those that hold numbers stay whole, and so do those with an odd side.
void halvePictures(MapLayerImages& images);

} // namespace dwe::assets
