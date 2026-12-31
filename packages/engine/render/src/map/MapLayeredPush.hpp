#pragma once

#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::render {

// map_picture.slang's push constants, field for field.
struct LayeredPush {
  // Where on the map, 0 to 1, the front planes open round the player, and one over how wide.
  glm::vec2 clearAt{0.0F};
  glm::vec2 clearScale{0.0F};
  std::array<std::uint32_t, assets::MapHours.size()> light{};
  std::array<float, assets::MapHours.size()> top{};
  std::array<float, assets::MapHours.size()> weight{};
  std::array<std::uint32_t, assets::MaxLampLights> lamps{};
  // How much more or less of each group of lamps than the pictures have, and how much of it comes
  // where the evening has lit it.
  std::array<float, assets::MaxLampLights> lampChange{};
  std::array<float, assets::MaxLampLights> lampEvening{};
  // What the light of the hour is multiplied by.
  std::array<float, 3> tint{1.0F, 1.0F, 1.0F};
  // How far the evening has gone, and the picture of the moment of it each lamp is lit at.
  float evening = 0.0F;
  std::uint32_t moments = 0;
  // The noise the haze is made from, and the map's ground.
  std::uint32_t hazeNoise = 0;
  std::uint32_t hazeGround = 0;

  bool operator==(const LayeredPush&) const = default;
};
// Every device takes 128 bytes, and the shader aligns a vector to all of its size.
static_assert(sizeof(LayeredPush) <= 128);
static_assert(offsetof(LayeredPush, light) == 16);

} // namespace dwe::render
