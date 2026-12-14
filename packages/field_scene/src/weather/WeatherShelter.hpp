#pragma once

#include <WeatherShelters.hpp>

#include <glm/vec2.hpp>

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "WeatherParticles.hpp"
#include "weather/LayerRect.hpp"

namespace dwe::app {

// Where a falling particle meets the ground, in window pixels: a streak's head, the centre of a
// flake, a splash, a leaf or a petal; nothing for the veils (the sky, the fog, a tint).
[[nodiscard]] std::optional<glm::vec2> particleLanding(const WeatherQuad& quad);

// A map's cover from the weather as the window sees it: `toBackground` turns window pixels into
// background pixels.
struct ShelterView {
  std::function<glm::vec2(glm::vec2)> toBackground;
  std::span<const game::weather::ShelterRect> shelters;
  std::span<const LayerRect> layers;
};

// Drops the particles that land on a map's shelters (under its roofs and eaves), and the splashes
// that land on a depth layer (a wall or a roof in front, not the ground).
void shelterParticles(std::vector<WeatherQuad>& quads, const ShelterView& view);

} // namespace dwe::app
