#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapFlows.hpp>

#include <optional>

namespace dwe::assets {

struct MapLayerImages;

// Where the water of a fall lands, in background pixels.
struct FallFoot {
  glm::vec2 left{0.0F};
  glm::vec2 right{0.0F};
};

// The foot of a fall as the picture of the flows shows it, `scale` pixels to each of the map's.
[[nodiscard]] std::optional<FallFoot> fallFoot(const Image& mask, float scale, const MapFlow& fall);

// Every fall lands where the shore picture shows water, or leaves the map.
core::Result<void> checkFallFeet(const MapLayerImages& images);

} // namespace dwe::assets
