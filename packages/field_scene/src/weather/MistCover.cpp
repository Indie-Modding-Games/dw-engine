#include "weather/MistCover.hpp"

#include <glm/glm.hpp>

#include <algorithm>

namespace dwe::app {

namespace {

constexpr float MostHidden = 0.5F;
// What mistPrims draws each layer with: a colour of 0x80 is 1, and the back layer adds a quarter.
constexpr float FrontStrength = static_cast<float>(MistLayers::FrontTint) / 128.0F;
constexpr float BackStrength = static_cast<float>(MistLayers::BackTint) / 512.0F;

float layerCover(const MistShare& share, float peak, float strength) {
  const glm::vec3 light = share.added + share.screen;
  return std::max({light.r, light.g, light.b}) * peak * strength;
}

} // namespace

float mistCover(const MistTextures& textures) {
  const float front =
      textures.front ? layerCover(textures.frontShare, textures.frontPeak, FrontStrength) : 0.0F;
  const float back =
      textures.back ? layerCover(textures.backShare, textures.backPeak, BackStrength) : 0.0F;
  return std::clamp(front + back, 0.0F, 1.0F);
}

float shownOverMist(float cover) {
  return cover > MostHidden ? 1.0F - (MostHidden / cover) : 0.0F;
}

} // namespace dwe::app
