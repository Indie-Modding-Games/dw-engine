#include <MapLayers.hpp>

#include <doctest/doctest.h>

#include <format>
#include <string>
#include <utility>

#include "LayeredMap.hpp"

using dwe::assets::MapInsectKind;
using dwe::assets::parseMapLayers;
using dwe::assets::testing::LayeredMap;

namespace {

std::string insectsYaml(std::string_view keys) {
  return std::format("hours: {{day: {{picture: day}}}}\ninsects: [{{{}}}]\n", keys);
}

} // namespace

TEST_CASE("a group of insects is read with all it may have") {
  const auto parsed = parseMapLayers(
      insectsYaml("kind: butterfly, at: [40, 30], reach: [20, 12], count: 2, size: 7, "
                  "foot: [40, 44], hours: [day], colours: ['#ff8000', '#0000ff'], "
                  "rests: [[38, 34], [44, 33]]"));
  REQUIRE_MESSAGE(parsed.has_value(), (parsed ? "" : parsed.error().message));
  REQUIRE(parsed->insects.size() == 1);
  const auto& insects = parsed->insects[0];
  CHECK(insects.kind == MapInsectKind::Butterfly);
  CHECK(insects.at == glm::vec2{40.0F, 30.0F});
  CHECK(insects.reach == glm::vec2{20.0F, 12.0F});
  CHECK(insects.count == 2);
  CHECK(insects.size == 7.0F);
  CHECK(insects.foot == glm::vec2{40.0F, 44.0F});
  CHECK(insects.hours == dwe::assets::PerHour<bool>{true, false, false});
  REQUIRE(insects.colours.size() == 2);
  CHECK(insects.colours[1] == glm::vec3{0.0F, 0.0F, 1.0F});
  CHECK(insects.rests.size() == 2);
}

TEST_CASE("insects that cannot be are told") {
  constexpr std::string_view Moth = "kind: moth, at: [4, 4], reach: [9, 9], count: 2, depth: 5";
  CHECK(parseMapLayers(insectsYaml(Moth)).has_value());
  for (const auto& [keys, problem] :
       {std::pair{"kind: moth, at: [4, 4], reach: [9, 9], count: 2", "a depth or a foot"},
        std::pair{"kind: moth, at: [4, 4], reach: [9, 9], count: 49, depth: 5", "48 insects"},
        std::pair{"kind: moth, at: [4, 4], reach: [0, 9], count: 2, depth: 5", "reach is"},
        std::pair{"kind: moth, at: [4, 4], reach: [9, 9], count: 2, depth: 5, colours: [red]",
                  "is not a colour"},
        std::pair{"kind: wasp, at: [4, 4], reach: [9, 9], count: 2, depth: 5", "is not one of"}}) {
    const auto wrong = parseMapLayers(insectsYaml(keys));
    REQUIRE_FALSE(wrong.has_value());
    CHECK_MESSAGE(wrong.error().message.contains(problem), wrong.error().message);
  }
}

TEST_CASE("insects round a place that is not on the map are told") {
  LayeredMap map{insectsYaml("kind: fly, at: [900, 4], reach: [9, 9], count: 2, depth: 5")};
  CHECK(map.with("day", 384, 256).failure().contains("fly or sit out of the map"));
}
