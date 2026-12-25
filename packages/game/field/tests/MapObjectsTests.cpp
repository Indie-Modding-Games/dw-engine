#include <MapDocument.hpp>
#include <MapObjects.hpp>
#include <MapTable.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

using dwe::assets::MapDoorSet;
using dwe::assets::MapDoorTurn;
using dwe::game::field::MapObject3D;
using dwe::game::field::MapObjects;

namespace {

constexpr glm::ivec3 At{100, -20, 300};
constexpr std::int32_t Rest = -1024;
constexpr std::int32_t MostFrames = 100;

struct Turned {
  MapObject3D object;
  std::int32_t frames = 0;
};

struct Asked {
  std::int32_t model = 0;
  std::int64_t direction = 1;
  std::optional<std::int32_t> map = std::nullopt;
  std::span<const MapDoorTurn> turns{};
};

MapDoorSet setOf(std::int32_t model) {
  MapDoorSet set;
  set.doors.front() = {.modelId = model, .position = At, .rotation = Rest};
  return set;
}

// The door after the whole turn, and the frames the script waits for it.
Turned turned(const Asked& asked) {
  const MapDoorSet set = setOf(asked.model);
  MapObjects objects;
  objects.place({.doors = &set, .turns = asked.turns, .originalMap = asked.map});
  std::int32_t frames = 1;
  while (!objects.turnByScript(0, asked.direction) && frames < MostFrames) {
    ++frames;
  }
  return {.object = *objects.slots().front(), .frames = frames};
}

} // namespace

TEST_CASE("a hinged door swings a quarter turn in 32 frames and stays there") {
  const Turned fridge = turned({.model = 14});
  CHECK(fridge.frames == 33);
  CHECK(fridge.object.rotation == Rest + 1056);
  CHECK(fridge.object.place == At);
  CHECK(turned({.model = 15, .direction = -1}).object.rotation == Rest - 1056);
  CHECK(turned({.model = 0}).object.rotation == Rest - 1056);
}

TEST_CASE("a room's door swings and is shut again when the script goes on") {
  const MapDoorSet set = setOf(9);
  MapObjects objects;
  objects.place({.doors = &set, .turns = {}, .originalMap = {}});
  for (std::int32_t frame = 1; frame <= 32; ++frame) {
    REQUIRE_FALSE(objects.turnByScript(0, 1));
    CHECK(objects.slots().front()->rotation == Rest + (33 * frame));
  }
  CHECK(objects.turnByScript(0, 1));
  CHECK(objects.slots().front()->rotation == Rest);
}

TEST_CASE("a gate goes up, or down again, in 9 frames") {
  const Turned up = turned({.model = 5});
  CHECK(up.frames == 10);
  CHECK(up.object.place == At - glm::ivec3{0, 1800, 0});
  CHECK(turned({.model = 31, .direction = -1}).object.place == At + glm::ivec3{0, 1800, 0});
}

TEST_CASE("the two leaves of a sliding door part, along Z on one map") {
  CHECK(turned({.model = 24}).object.place == At + glm::ivec3{270, 0, 0});
  CHECK(turned({.model = 25, .direction = -1}).object.place == At - glm::ivec3{270, 0, 0});
  CHECK(turned({.model = 24, .map = 129}).object.place == At + glm::ivec3{0, 0, 270});
  CHECK(turned({.model = 25, .map = 129}).object.place == At - glm::ivec3{0, 0, 270});
  CHECK(turned({.model = 24}).frames == 10);
}

TEST_CASE("a lid opens a quarter turn at most and closes flat") {
  const Turned open = turned({.model = 26});
  CHECK(open.frames == 20);
  CHECK(open.object.tilt == -1024);
  CHECK(turned({.model = 26, .direction = -1}).object.tilt == 0);
}

TEST_CASE("a model without a movement stays still and the script goes on") {
  const Turned still = turned({.model = 6});
  CHECK(still.frames == 1);
  CHECK(still.object.place == At);
  CHECK(still.object.rotation == Rest);
  MapObjects none;
  CHECK(none.turnByScript(0, 1));
  CHECK(none.turnByScript(-1, 1));
}

TEST_CASE("a pack gives a door its movement, and only that door") {
  using Movement = MapDoorTurn::Movement;
  const auto given = [](std::int32_t index, Movement movement, std::int32_t amount) {
    return std::array{MapDoorTurn{.index = index, .movement = movement, .amount = amount}};
  };
  const Turned hinge = turned({.model = 6, .turns = given(0, Movement::Hinge, 1000)});
  CHECK(hinge.frames == 33);
  CHECK(hinge.object.rotation == Rest + 1000);
  CHECK(turned({.model = 6, .turns = given(0, Movement::Lift, 100)}).object.place ==
        At - glm::ivec3{0, 100, 0});
  CHECK(turned({.model = 6, .turns = given(0, Movement::SlideX, -100)}).object.place ==
        At - glm::ivec3{100, 0, 0});
  CHECK(turned({.model = 6, .turns = given(0, Movement::SlideZ, 100)}).object.place ==
        At + glm::ivec3{0, 0, 100});
  CHECK(turned({.model = 6, .turns = given(1, Movement::Hinge, 1000)}).frames == 1);
}

TEST_CASE("a turned door is back in its place when the map is entered again") {
  const MapDoorSet set = setOf(14);
  MapObjects objects;
  objects.place({.doors = &set, .turns = {}, .originalMap = {}});
  REQUIRE_FALSE(objects.turnByScript(0, 1));
  objects.place({.doors = &set, .turns = {}, .originalMap = {}});
  CHECK(objects.slots().front()->rotation == Rest);
}

TEST_CASE("a turn that takes over from another goes on with its count") {
  MapDoorSet set = setOf(14);
  set.doors.at(1) = {.modelId = 15, .position = At, .rotation = Rest};
  MapObjects objects;
  objects.place({.doors = &set, .turns = {}, .originalMap = {}});
  REQUIRE_FALSE(objects.turnByScript(0, 1));
  std::int32_t frames = 1;
  while (!objects.turnByScript(1, 1) && frames < MostFrames) {
    ++frames;
  }
  CHECK(frames == 32);
  CHECK(objects.slots()[0]->rotation == Rest + 33);
  CHECK(objects.slots()[1]->rotation == Rest + (31 * 33));
}

TEST_CASE("the double door has a second leaf, turned the other way") {
  const MapObject3D door{.model = 10, .place = At, .rotation = Rest + 33, .rest = Rest};
  const auto leaf = MapObjects::otherLeaf(door);
  REQUIRE(leaf.has_value());
  CHECK(leaf->place == At - glm::ivec3{0, 0, 680});
  CHECK(leaf->rotation == -(Rest + 33));
  CHECK_FALSE(MapObjects::otherLeaf({.model = 9, .place = At}).has_value());
}
