#pragma once

#include <glm/vec2.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "WeatherParticles.hpp"
#include "weather/LayerRect.hpp"

namespace dwe::app {

// How far the fog reaches at each vertex of a grid over the fog's quad, 0 (as thin as its near
// edge) to 1 (as thick as its far edge), row by row from the top.
struct FogDepths {
  std::size_t columns = 0;
  std::size_t rows = 0;
  std::vector<float> reach;
};

// The fog reaches its full thickness this many doublings of distance past the nearest ground.
inline constexpr float FogDoublings = 2.0F;

// What the fog sees at a background pixel: the nearest depth layer over it, else the ground there
// (nothing above the horizon: as far as it gets).
[[nodiscard]] std::optional<float> sceneryDepth(glm::vec2 pixel, std::optional<float> ground,
                                                std::span<const LayerRect> layers);

// The fog's reach at a view depth, from the nearest ground of the background: none there, full
// FogDoublings doublings farther, and full where nothing is seen.
[[nodiscard]] float fogReach(std::optional<float> depth, float nearest);

// The reach at each vertex of a columns x rows grid, from what is seen at its place in the quad
// (0 to 1 across and down).
[[nodiscard]] FogDepths fogDepths(std::size_t columns, std::size_t rows,
                                  const std::function<float(glm::vec2)>& reachAt);

// The fog's gradient quad (WeatherShape::Fog, far alpha on top, near below) as one quad per grid
// cell whose corners are as thick as the scenery there is far.
[[nodiscard]] std::vector<WeatherQuad> depthFog(const WeatherQuad& fog, const FogDepths& depths);

} // namespace dwe::app
