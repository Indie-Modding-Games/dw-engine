#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>

#include <vector>

namespace dwe::render {

// A part of a map's sprite that the story broke up, and how far it has gone. The pieces of a map in
// layers that stand for it go the same way, each about its own middle.
struct MapLayerPart {
  // What it holds of the sprite's picture, in pixels from the picture's corner.
  std::vector<PixelRect> rows{};
  // What it turns about, in background pixels.
  glm::vec2 middle{0.0F};
  // Background pixels, and radians clockwise.
  glm::vec2 offset{0.0F};
  float turn = 0.0F;

  bool operator==(const MapLayerPart&) const = default;
};

// Where a background pixel of something that went like `part`, about `middle`, is now.
[[nodiscard]] glm::vec2 movedWith(const MapLayerPart& part, glm::vec2 pixel, glm::vec2 middle);

// The view depth of the floor at a background pixel, a little under it so that the feet on it stay
// whole; `otherwise` where the pixel shows no floor.
[[nodiscard]] float floorDepth(const MapCamera& camera, glm::vec2 pixel, float otherwise);

} // namespace dwe::render
