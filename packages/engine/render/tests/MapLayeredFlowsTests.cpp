#include <CoreMath.hpp>

#include <doctest/doctest.h>
#include <map/MapLayeredCurrent.hpp>
#include <map/MapLayeredFlows.hpp>

#include <cstddef>
#include <vector>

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

TEST_CASE("a current is drawn only where its picture shows it") {
  dwe::assets::Image picture{
      .width = 8, .height = 4, .pixels = std::vector<std::byte>(std::size_t{8} * 4 * 4)};
  CHECK_FALSE(dwe::render::boxOfCurrent(picture, {80.0F, 40.0F}).has_value());
  for (const std::size_t texel : {(1U * 8) + 5, (2U * 8) + 3}) {
    picture.pixels[(texel * 4) + 2] = std::byte{9};
  }
  const auto box = dwe::render::boxOfCurrent(picture, {80.0F, 40.0F});
  REQUIRE(box.has_value());
  CHECK(box->first == glm::vec2{30.0F, 10.0F});
  CHECK(box->last == glm::vec2{60.0F, 30.0F});
}
