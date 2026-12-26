#include <MapLayers.hpp>

#include <doctest/doctest.h>

#include <string>

using dwe::assets::MapGrit;
using dwe::assets::MapGritKind;
using dwe::assets::parseMapLayers;

TEST_CASE("a map says where a little sand or a few stones fall now and then") {
  const auto grit = [](const std::string& list) {
    return parseMapLayers("hours:\n  day: {picture: day}\ngrit: [" + list + "]\n");
  };
  const auto parsed = grit("{from: [412, 233], falls: 120, width: 9, kind: sand}, "
                           "{from: [120, 340], falls: 90, kind: pebbles}");
  REQUIRE(parsed);
  REQUIRE(parsed->grit.size() == 2);
  CHECK(
      parsed->grit[0] ==
      MapGrit{.kind = MapGritKind::Sand, .from = {412.0F, 233.0F}, .falls = 120.0F, .width = 9.0F});
  CHECK(parsed->grit[1] ==
        MapGrit{.kind = MapGritKind::Pebbles, .from = {120.0F, 340.0F}, .falls = 90.0F});
  CHECK(grit("")->grit.empty());
  for (const char* wrong : {"{from: [1, 2], kind: sand}", "{from: [1, 2], falls: 2, kind: sand}",
                            "{from: [1, 2], falls: 20, kind: snow}"}) {
    CAPTURE(wrong);
    CHECK_FALSE(grit(wrong).has_value());
  }
  std::string many;
  for (int count = 0; count < 7; ++count) {
    many += "{from: [1, 2], falls: 20, kind: sand}, ";
  }
  const auto tooMany = grit(many);
  REQUIRE_FALSE(tooMany.has_value());
  CHECK(tooMany.error().message.find("7 grit, more than 6") != std::string::npos);
}
