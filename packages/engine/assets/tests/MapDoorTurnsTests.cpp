#include <AssetsMapPatch.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>

#include "AssetsTestValues.hpp"
#include "map_documents.hpp"

using dwe::assets::MapDoorTurn;
using dwe::assets::testing::errorOf;
using dwe::assets::testing::fixtureMap;
using dwe::assets::testing::Objects;
using dwe::assets::testing::patchOf;

TEST_CASE("map patches say how doors turn, the highest patch of each door winning") {
  const std::array patches{patchOf("door_turns:\n"
                                   "  - {index: 2, movement: hinge, amount: 1056}\n"
                                   "  - {index: 0, movement: lift, amount: 500}\n"),
                           patchOf("door_turns: [{index: 2, movement: slide_z, amount: -30}]\n")};
  const auto map = dwe::assets::patchMapDocument(fixtureMap(Objects), patches);
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  REQUIRE(map->doorTurns.size() == 2);
  CHECK(map->doorTurns[0].index == 0);
  CHECK(map->doorTurns[0].movement == MapDoorTurn::Movement::Lift);
  CHECK(map->doorTurns[1].index == 2);
  CHECK(map->doorTurns[1].movement == MapDoorTurn::Movement::SlideZ);
  CHECK(map->doorTurns[1].amount == -30);
  const auto sections =
      dwe::assets::mapPatchSections("door_turns: [{index: 0, movement: hinge, amount: 1}]\n");
  REQUIRE(sections.has_value());
  CHECK(sections->doorTurns);
  CHECK_FALSE(sections->onlyCollision());
}

TEST_CASE("a door's turn needs a door of the set, a movement and an amount") {
  const auto error = [](std::string_view yaml) {
    return errorOf(dwe::assets::checkMapPatch(yaml));
  };
  CHECK(error("door_turns: [{index: 6, movement: hinge, amount: 1}]\n").contains("no door 6"));
  CHECK(error("door_turns: [{index: 0, movement: spin, amount: 1}]\n").contains("not 'spin'"));
  CHECK_FALSE(error("door_turns: [{index: 0, movement: hinge}]\n").empty());
  CHECK(error("door_turns: [{index: 0, movement: hinge, amount: 1}, "
              "{index: 0, movement: lift, amount: 1}]\n")
            .contains("changed twice"));
}
