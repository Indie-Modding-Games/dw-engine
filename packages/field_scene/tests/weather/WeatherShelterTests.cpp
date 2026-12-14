// Rain and snow stop under roofs (apps/docs/modules/game/weather.md, «Presentation»).

#include <WeatherShelters.hpp>

#include <doctest/doctest.h>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <vector>

#include "weather/WeatherShelter.hpp"

using dwe::app::LayerRect;
using dwe::app::particleLanding;
using dwe::app::shelterParticles;
using dwe::app::WeatherQuad;
using dwe::app::WeatherShape;
using dwe::game::weather::ShelterRect;

namespace {

WeatherQuad around(glm::vec2 centre, WeatherShape shape) {
  WeatherQuad quad{.shape = shape};
  quad.corners = {centre - glm::vec2{2.0F}, centre + glm::vec2{2.0F, -2.0F},
                  centre + glm::vec2{-2.0F, 2.0F}, centre + glm::vec2{2.0F}};
  return quad;
}

WeatherQuad streak(glm::vec2 tail, glm::vec2 head) {
  WeatherQuad quad{.shape = WeatherShape::Streak};
  quad.corners = {tail - glm::vec2{1.0F, 0.0F}, tail + glm::vec2{1.0F, 0.0F},
                  head - glm::vec2{1.0F, 0.0F}, head + glm::vec2{1.0F, 0.0F}};
  return quad;
}

std::size_t count(const std::vector<WeatherQuad>& quads, WeatherShape shape) {
  return static_cast<std::size_t>(std::ranges::count(quads, shape, &WeatherQuad::shape));
}

// Window pixels are background pixels doubled.
glm::vec2 halved(glm::vec2 window) {
  return window * 0.5F;
}

} // namespace

TEST_CASE("a falling particle lands at a streak's head or a blob's centre, a veil nowhere") {
  CHECK(particleLanding(streak({10.0F, 0.0F}, {14.0F, 20.0F})) == glm::vec2{14.0F, 20.0F});
  CHECK(particleLanding(around({50.0F, 60.0F}, WeatherShape::Dot)) == glm::vec2{50.0F, 60.0F});
  CHECK_FALSE(particleLanding(around({50.0F, 60.0F}, WeatherShape::Clouds)).has_value());
  CHECK_FALSE(particleLanding(around({50.0F, 60.0F}, WeatherShape::Fog)).has_value());
}

TEST_CASE("rain, snow and splashes stop under a shelter; splashes never land on a depth layer") {
  const std::array shelters{ShelterRect{.x = 10, .y = 10, .width = 20, .height = 20}};
  const std::array layers{
      LayerRect{.from = {100.0F, 100.0F}, .to = {140.0F, 140.0F}, .depth = 500.0F}};
  std::vector<WeatherQuad> quads{
      streak({30.0F, 0.0F}, {40.0F, 40.0F}),        // lands at (20, 20): sheltered
      streak({100.0F, 0.0F}, {100.0F, 120.0F}),     // lands at (50, 60): falls
      around({40.0F, 40.0F}, WeatherShape::Dot),    // sheltered
      around({240.0F, 240.0F}, WeatherShape::Ring), // on the layer at (120, 120): dropped
      around({240.0F, 240.0F}, WeatherShape::Dot),  // a flake in front of the layer: falls
      around({400.0F, 400.0F}, WeatherShape::Ring), // on the ground: splashes
      around({40.0F, 40.0F}, WeatherShape::Clouds), // the sky: always drawn
  };
  shelterParticles(quads, {.toBackground = halved, .shelters = shelters, .layers = layers});
  CHECK(count(quads, WeatherShape::Streak) == 1);
  CHECK(count(quads, WeatherShape::Dot) == 1);
  CHECK(count(quads, WeatherShape::Ring) == 1);
  CHECK(count(quads, WeatherShape::Clouds) == 1);
}

TEST_CASE("without shelters or layers every particle falls") {
  std::vector<WeatherQuad> quads{around({40.0F, 40.0F}, WeatherShape::Ring),
                                 streak({0.0F, 0.0F}, {4.0F, 8.0F})};
  shelterParticles(quads, {.toBackground = halved, .shelters = {}, .layers = {}});
  CHECK(quads.size() == 2);
}
