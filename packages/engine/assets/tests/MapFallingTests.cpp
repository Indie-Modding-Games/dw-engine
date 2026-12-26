#include <MapLayers.hpp>

#include <doctest/doctest.h>

#include <string>

using dwe::assets::parseMapLayers;

namespace {

const std::string OnlyDay = "hours:\n  day: {picture: day}\n";

} // namespace

TEST_CASE("a map says how much of the season falls on it, all of it unless told") {
  const auto silent = parseMapLayers(OnlyDay);
  REQUIRE(silent.has_value());
  CHECK(silent->falling == doctest::Approx(1.0F));
  const auto none = parseMapLayers(OnlyDay + "falling: 0\n");
  REQUIRE(none.has_value());
  CHECK(none->falling == doctest::Approx(0.0F));
  CHECK_FALSE(parseMapLayers(OnlyDay + "falling: 1.5\n").has_value());
  CHECK_FALSE(parseMapLayers(OnlyDay + "falling: -1\n").has_value());
}
