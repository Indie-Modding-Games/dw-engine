#include <CoreMath.hpp>
#include <MapFlows.hpp>

#include <doctest/doctest.h>
#include <map/MapLayeredFlows.hpp>

using dwe::assets::MapFlow;
using dwe::assets::MapWhirl;
using dwe::render::flowed;
using dwe::render::flowPart;
using dwe::render::LayeredRegion;

TEST_CASE("a fall is back where it began after a whole picture") {
  const MapFlow fall{.speed = 100.0F, .length = 250.0F};
  CHECK(flowed(fall, 0.0) == 0.0F);
  CHECK(flowed(fall, 1.0) == doctest::Approx(0.4F));
  CHECK(flowed(fall, 2.5) == doctest::Approx(0.0F));
  // Hours later it still goes as smoothly.
  CHECK(flowed(fall, 250'000.0 + 1.0) == doctest::Approx(0.4F));
}

TEST_CASE("a whirl counts its turns, and one that goes back runs the other way") {
  MapFlow whirl{.speed = 0.25F, .length = 9.0F, .whirl = MapWhirl{}};
  CHECK(flowed(whirl, 1.0) == doctest::Approx(0.25F));
  CHECK(flowed(whirl, 5.0) == doctest::Approx(0.25F));
  whirl.speed = -0.25F;
  CHECK(flowed(whirl, 1.0) == doctest::Approx(0.75F));
}

TEST_CASE("a flow is drawn only where its box and the region meet") {
  const LayeredRegion region{.clipMin = {-1.0F, 1.0F},
                             .clipMax = {1.0F, -1.0F},
                             .pixelMin = {100.0F, 100.0F},
                             .pixelMax = {300.0F, 200.0F}};
  const auto part = flowPart(region, {.position = {50.0F, 150.0F}, .size = {150.0F, 90.0F}});
  REQUIRE(part.has_value());
  CHECK(part->pixelMin == glm::vec2{100.0F, 150.0F});
  CHECK(part->pixelMax == glm::vec2{200.0F, 200.0F});
  CHECK(part->clipMin == glm::vec2{-1.0F, 0.0F});
  CHECK(part->clipMax == glm::vec2{0.0F, -1.0F});
  CHECK_FALSE(flowPart(region, {.position = {0.0F, 0.0F}, .size = {100.0F, 300.0F}}).has_value());
}
