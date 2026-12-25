#pragma once

#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <array>
#include <cstdint>

namespace dwe::render {

// map_layers.slang's push constants, field for field.
struct LayeredPush {
  std::array<std::uint32_t, assets::MapHours.size()> light{};
  std::array<float, assets::MapHours.size()> top{};
  std::array<float, assets::MapHours.size()> weight{};
  std::array<std::uint32_t, assets::MaxLampLights> lamps{};
  std::array<float, assets::MaxLampLights> lampChange{};
  // Where on the map, 0 to 1, the front planes open round the player, and one over how wide.
  glm::vec2 clearAt{0.0F};
  glm::vec2 clearScale{0.0F};

  bool operator==(const LayeredPush&) const = default;
};

} // namespace dwe::render
