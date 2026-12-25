#include <CoreMath.hpp>

#include <doctest/doctest.h>
#include <map/MapLayeredFlows.hpp>

using dwe::render::LayeredRegion;
using dwe::render::partOf;

TEST_CASE("a flow is drawn only where its box and the region meet") {
  const LayeredRegion region{.clipMin = {-1.0F, 1.0F},
                             .clipMax = {1.0F, -1.0F},
                             .pixelMin = {100.0F, 100.0F},
                             .pixelMax = {300.0F, 200.0F}};
  const auto part = partOf(region, {{50.0F, 150.0F}, {200.0F, 240.0F}});
  REQUIRE(part.has_value());
  CHECK(part->pixelMin == glm::vec2{100.0F, 150.0F});
  CHECK(part->pixelMax == glm::vec2{200.0F, 200.0F});
  CHECK(part->clipMin == glm::vec2{-1.0F, 0.0F});
  CHECK(part->clipMax == glm::vec2{0.0F, -1.0F});
  CHECK_FALSE(partOf(region, {{0.0F, 0.0F}, {100.0F, 300.0F}}).has_value());
}
