#include "weather/WeatherShelter.hpp"

#include <algorithm>
#include <optional>

namespace dwe::app {

std::optional<glm::vec2> particleLanding(const WeatherQuad& quad) {
  switch (quad.shape) {
  case WeatherShape::Streak:
    return (quad.corners[2] + quad.corners[3]) * 0.5F;
  case WeatherShape::Dot:
  case WeatherShape::Ring:
  case WeatherShape::Leaf:
  case WeatherShape::Petal:
    return (quad.corners[0] + quad.corners[3]) * 0.5F;
  default:
    return std::nullopt;
  }
}

void shelterParticles(std::vector<WeatherQuad>& quads, const ShelterView& view) {
  if (view.shelters.empty() && view.layers.empty()) {
    return;
  }
  std::erase_if(quads, [&](const WeatherQuad& quad) {
    const std::optional<glm::vec2> landing = particleLanding(quad);
    if (!landing) {
      return false;
    }
    const glm::vec2 pixel = view.toBackground(*landing);
    const bool sheltered = std::ranges::any_of(
        view.shelters, [&](const auto& rect) { return rect.contains(pixel.x, pixel.y); });
    return sheltered || (quad.shape == WeatherShape::Ring &&
                         std::ranges::any_of(view.layers, [&](const LayerRect& layer) {
                           return layer.contains(pixel);
                         }));
  });
}

} // namespace dwe::app
