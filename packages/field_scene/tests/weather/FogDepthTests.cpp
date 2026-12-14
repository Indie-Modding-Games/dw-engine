// The fog by how far the scenery is (apps/docs/modules/game/weather.md, «Presentation»).

#include <WeatherParticles.hpp>

#include <doctest/doctest.h>
#include <glm/vec2.hpp>

#include <array>
#include <optional>

#include "weather/FogDepth.hpp"

using dwe::app::depthFog;
using dwe::app::FogDepths;
using dwe::app::fogDepths;
using dwe::app::fogReach;
using dwe::app::LayerRect;
using dwe::app::sceneryDepth;
using dwe::app::WeatherQuad;
using dwe::app::WeatherShape;

namespace {

WeatherQuad gradient() {
  WeatherQuad fog{.color = {0.8F, 0.8F, 0.8F, 1.0F},
                  .cornerAlpha = {0.6F, 0.6F, 0.2F, 0.2F},
                  .shape = WeatherShape::Fog};
  fog.corners = {glm::vec2{0.0F, 0.0F}, glm::vec2{320.0F, 0.0F}, glm::vec2{0.0F, 240.0F},
                 glm::vec2{320.0F, 240.0F}};
  return fog;
}

} // namespace

TEST_CASE("the nearest depth layer over a place hides the ground behind it") {
  const std::array layers{LayerRect{.from = {10.0F, 10.0F}, .to = {50.0F, 50.0F}, .depth = 900.0F},
                          LayerRect{.from = {20.0F, 20.0F}, .to = {40.0F, 40.0F}, .depth = 600.0F}};
  CHECK(sceneryDepth({30.0F, 30.0F}, 4000.0F, layers) == doctest::Approx(600.0F));
  CHECK(sceneryDepth({12.0F, 12.0F}, 4000.0F, layers) == doctest::Approx(900.0F));
  CHECK(sceneryDepth({100.0F, 100.0F}, 4000.0F, layers) == doctest::Approx(4000.0F));
  CHECK(sceneryDepth({12.0F, 12.0F}, 500.0F, layers) == doctest::Approx(500.0F));
  CHECK_FALSE(sceneryDepth({100.0F, 100.0F}, std::nullopt, layers).has_value());
}

TEST_CASE("the fog thickens with each doubling of distance and is full where nothing is seen") {
  CHECK(fogReach(1000.0F, 1000.0F) == doctest::Approx(0.0F));
  CHECK(fogReach(500.0F, 1000.0F) == doctest::Approx(0.0F));
  CHECK(fogReach(2000.0F, 1000.0F) == doctest::Approx(0.5F));
  CHECK(fogReach(4000.0F, 1000.0F) == doctest::Approx(1.0F));
  CHECK(fogReach(9000.0F, 1000.0F) == doctest::Approx(1.0F));
  CHECK(fogReach(std::nullopt, 1000.0F) == doctest::Approx(1.0F));
}

TEST_CASE("the fog's cells cover its quad and follow the scenery's depth, not the screen") {
  // A near house on the upper left: thin fog there although the gradient is thick at the top.
  const FogDepths depths =
      fogDepths(4, 3, [](glm::vec2 at) { return at.x <= 0.5F && at.y <= 0.34F ? 0.0F : 1.0F; });
  REQUIRE(depths.reach.size() == 20);
  const std::vector<WeatherQuad> cells = depthFog(gradient(), depths);
  REQUIRE(cells.size() == 12);
  CHECK(cells.front().corners[0] == glm::vec2{0.0F, 0.0F});
  CHECK(cells.back().corners[3] == glm::vec2{320.0F, 240.0F});
  CHECK(cells[1].corners[0] == glm::vec2{80.0F, 0.0F});
  CHECK(cells.front().cornerAlpha[0] == doctest::Approx(0.2F));
  CHECK(cells[3].cornerAlpha[1] == doctest::Approx(0.6F));
  CHECK(cells.back().cornerAlpha[3] == doctest::Approx(0.6F));
  for (const WeatherQuad& cell : cells) {
    CHECK(cell.shape == WeatherShape::Fog);
  }
}

TEST_CASE("without a grid the fog stays the gradient") {
  const std::vector<WeatherQuad> same = depthFog(gradient(), FogDepths{});
  REQUIRE(same.size() == 1);
  CHECK(same.front().cornerAlpha == gradient().cornerAlpha);
}
