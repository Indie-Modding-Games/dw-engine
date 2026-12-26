#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using dwe::assets::MapJet;
using dwe::assets::parseMapLayers;

TEST_CASE("a piece says the jets of a fountain") {
  const auto jets = [](const std::string& list) {
    return parseMapLayers(
        "hours: {day: {picture: day}}\npieces: [{picture: day, box: [0, 0, 4, 4], "
        "depth: 9, jets: [" +
        list + "]}]\n");
  };
  const auto parsed = jets("{from: [60, 87], top: 69, lands: [5, 2.5]}, {from: [86, 70], top: 54, "
                           "lip: [11, 6], falls_to: [86, 84], lands: [16, 9]}");
  REQUIRE_MESSAGE(parsed.has_value(), (parsed ? "" : parsed.error().message));
  const auto& list = parsed->pieces[0].jets;
  REQUIRE(list.size() == 2);
  CHECK(list[0] ==
        MapJet{.from = {60.0F, 87.0F}, .top = 69.0F, .to = {60.0F, 87.0F}, .lands = {5.0F, 2.5F}});
  CHECK(list[1].lip == glm::vec2{11.0F, 6.0F});
  CHECK(list[1].to == glm::vec2{86.0F, 84.0F});
  CHECK_FALSE(list[1].lava);
  CHECK(jets("{from: [60, 87], top: 69, lands: [5, 2], lava: true}")->pieces[0].jets[0].lava);
  const auto says = [&](const std::string& one, std::string_view text) {
    const auto wrong = jets(one);
    return !wrong && wrong.error().message.contains(text);
  };
  CHECK(says("{from: [60, 87], top: 90, lands: [5, 2]}", "above its nozzle"));
  CHECK(says("{from: [60, 87], top: 69, lands: [0, 2]}", "over 0"));
  CHECK(says("{from: [60, 87], top: 69, lands: [5, 2], lip: [3, 2]}", "needs falls_to"));
  CHECK(says("{from: [60, 87], top: 69, lands: [5, 2], lip: [3, 2], falls_to: [60, 80]}", "lower"));
  std::string many;
  for (int jet = 0; jet < 17; ++jet) {
    many += "{from: [60, 87], top: 69, lands: [5, 2]}, ";
  }
  CHECK(says(many, "17 jets, more than 16"));
}
