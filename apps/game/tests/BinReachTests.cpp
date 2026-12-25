#include <CarerBins.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>
#include <MapDocument.hpp>
#include <PoopAdapter.hpp>
#include <PoopPiles.hpp>
#include <SceneWorld.hpp>
#include <TalkReach.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <utility>
#include <vector>

#include "care/field/BinReach.hpp"
#include "care/field/CareBins.hpp"
#include "care/field/CareTarget.hpp"
#include "packages/game/field/tests/fixture.hpp"

namespace dwe::app {

namespace {

using assets::MapCollision;
using game::field::Field;
using game::field::testing::fill;
using game::field::testing::originalRules;
using game::field::testing::roomMap;
using Interaction = game::field::TalkReach::Interaction;

constexpr assets::CollisionCell BinCell{.column = 50, .row = 50};
constexpr float StepSeconds = 0.05F;
constexpr CareHands SomeInBag{.scoops = true, .bag = {.held = 2, .capacity = 5}};

game::carer::TrashBin roomBin() {
  return {.id = "room_bin", .maps = {"room"}, .x = 50, .z = -50, .model = "props/room_bin"};
}

assets::MapDocument roomWithBin() {
  assets::MapDocument room = roomMap("room");
  fill(room, BinCell, BinCell, MapCollision::BlockedBit);
  return room;
}

// Walls on the bin's right and behind it, as Grey Lord's Mansion's stands.
assets::MapDocument cornerWithBin() {
  assets::MapDocument room = roomWithBin();
  fill(room, {.column = 51, .row = 30}, {.column = 51, .row = 69}, MapCollision::BlockedBit);
  fill(room, {.column = 30, .row = 49}, {.column = 69, .row = 49}, MapCollision::BlockedBit);
  return room;
}

struct BinRoom {
  explicit BinRoom(assets::MapDocument room) : map{std::move(room)} { field.enterMapAt(map, {}); }

  // Pushes the stick from this far off the bin until the player gets no nearer, and lets go.
  void pushAgainst(glm::vec2 stick, float away, float aside, bool sprint) {
    const glm::vec3 toward{stick.x, 0.0F, -stick.y};
    const glm::vec3 across{toward.z, 0.0F, toward.x};
    field.enterMapAt(map, {.position = binCentre(roomBin()) - (toward * away) + (across * aside)});
    field.actors().host().setInput({.stick = stick, .run = true, .sprint = sprint});
    field.tick(StepSeconds);
    float left = distanceToBin(roomBin(), player());
    for (float before = left + 1.0F; left < before;) {
      before = left;
      field.tick(StepSeconds);
      field.tick(StepSeconds);
      left = distanceToBin(roomBin(), player());
    }
    field.actors().host().setInput({});
    field.tick(StepSeconds);
  }

  [[nodiscard]] glm::vec3 player() const { return field.actors().host().state().position; }

  [[nodiscard]] CareTarget target(CareHands hands = SomeInBag, CareReach reach = {}) {
    CareTarget found;
    found.find(field, poop, bins, hands, reach);
    return found;
  }

  void dropPile(game::partner::Tile tile) {
    game::partner::ToiletRules limits;
    limits.pilesPerMap = 5;
    limits.pilesTotal = 5;
    poop.store().limit(limits);
    REQUIRE(poop.store().piles() != nullptr);
    const std::vector<game::partner::PoopPile> piles{{.map = "room", .tile = tile, .size = 1}};
    poop.store().piles()->replaceMap("room", piles);
  }

  assets::MapDocument map;
  scene::World world;
  Field field{world, originalRules()};
  CareBins bins{std::vector{roomBin()}};
  session::PoopAdapter poop;
};

// Whether the bin alone stops a body here on a walk's, a run's or a sprint's step any way.
bool binStops(glm::vec3 at) {
  constexpr std::int32_t Directions = 16;
  static const MapCollision BinOnly = roomWithBin().collision;
  for (std::int32_t direction = 0; direction < Directions; ++direction) {
    const float angle = 2.0F * std::numbers::pi_v<float> * static_cast<float>(direction) /
                        static_cast<float>(Directions);
    const glm::vec2 way{std::cos(angle), std::sin(angle)};
    if (std::ranges::any_of(std::array{20.0F, 50.0F, 70.0F}, [&](float step) {
          return game::field::stepCollides(BinOnly, at, way * step, originalRules().player.radius);
        })) {
      return true;
    }
  }
  return false;
}

// The farthest from the bin a body that fits on the map stands stopped by it.
float farthestContact(const assets::MapDocument& map) {
  constexpr std::int32_t Around = 350;
  constexpr std::int32_t Spacing = 10;
  float farthest = 0.0F;
  for (std::int32_t x = -Around; x <= Around; x += Spacing) {
    for (std::int32_t z = -Around; z <= Around; z += Spacing) {
      const glm::vec3 at =
          binCentre(roomBin()) + glm::vec3{static_cast<float>(x), 0.0F, static_cast<float>(z)};
      if (game::field::fitsOnGrid(map.collision, at, originalRules().player.radius) &&
          binStops(at)) {
        farthest = std::max(farthest, distanceToBin(roomBin(), at));
      }
    }
  }
  return farthest;
}

} // namespace

TEST_CASE("a bin's distance is from its solid cell, wherever in it the bin stands") {
  game::carer::TrashBin bin = roomBin();
  CHECK(distanceToBin(bin, {50.0F, 0.0F, 50.0F}) == doctest::Approx(0.0F));
  CHECK(distanceToBin(bin, {250.0F, 0.0F, 50.0F}) == doctest::Approx(150.0F));
  CHECK(distanceToBin(bin, {130.0F, 0.0F, -40.0F}) == doctest::Approx(50.0F));
  bin.x = 90;
  bin.z = -10;
  CHECK(distanceToBin(bin, {250.0F, 0.0F, 50.0F}) == doctest::Approx(150.0F));
}

TEST_CASE("the reach covers every place a bin's cell stops the player") {
  const float reach = contactReach(originalRules());
  for (const assets::MapDocument& map : {roomWithBin(), cornerWithBin()}) {
    const float farthest = farthestContact(map);
    CHECK(farthest > 0.0F);
    CHECK(farthest <= reach);
  }
}

TEST_CASE("a player stopped against any side of a bin gets its prompt") {
  constexpr float Away = 600.0F;
  BinRoom room{roomWithBin()};
  for (const glm::vec2 stick : {glm::vec2{0.0F, 1.0F}, glm::vec2{0.0F, -1.0F},
                                glm::vec2{1.0F, 0.0F}, glm::vec2{-1.0F, 0.0F}}) {
    for (const float aside : {-90.0F, -40.0F, 0.0F, 40.0F, 90.0F}) {
      for (const float phase : {0.0F, 15.0F, 30.0F, 45.0F, 60.0F}) {
        for (const bool sprint : {false, true}) {
          CAPTURE(stick.x);
          CAPTURE(stick.y);
          CAPTURE(aside);
          CAPTURE(phase);
          room.pushAgainst(stick, Away + phase, aside, sprint);
          CHECK(room.target().prompt() == "throw");
        }
      }
    }
  }
}

TEST_CASE("a bin in a corner gives its prompt from both of its open sides") {
  BinRoom room{cornerWithBin()};
  for (const float phase : {0.0F, 15.0F, 30.0F, 45.0F, 60.0F}) {
    CAPTURE(phase);
    room.pushAgainst({0.0F, 1.0F}, 600.0F + phase, 60.0F, true);
    CHECK(room.target().prompt() == "throw");
    room.pushAgainst({1.0F, 0.0F}, 600.0F + phase, 60.0F, true);
    CHECK(room.target().prompt() == "throw");
  }
}

TEST_CASE("a pile or a person behind a bin is left alone by the player against it") {
  BinRoom room{roomWithBin()};
  room.pushAgainst({0.0F, 1.0F}, 600.0F, 0.0F, false);
  room.dropPile({.x = 50, .y = 49});
  const CareTarget bin = room.target();
  CHECK(bin.prompt() == "throw");
  CHECK(bin.takesConfirm(Interaction::None));
  CHECK_FALSE(bin.takesConfirm(Interaction::Talk));
  CHECK_FALSE(bin.takesConfirm(Interaction::Cell));
  CHECK_FALSE(CareTarget{}.takesConfirm(Interaction::None));
}

TEST_CASE("a pile at the player's feet goes before the bin until the bag is full") {
  BinRoom room{roomWithBin()};
  room.pushAgainst({0.0F, 1.0F}, 600.0F, 0.0F, false);
  const assets::CollisionCell feet = assets::collisionCellAt(room.player());
  room.dropPile({.x = feet.column, .y = feet.row});
  CHECK(room.target().prompt() == "scoop");
  CHECK(room.target().takesConfirm(Interaction::Talk));
  CHECK(room.target({.scoops = true, .bag = {.held = 5, .capacity = 5}}).prompt() == "throw");
  room.field.enterMapAt(room.map, {.position = {50.0F, 0.0F, 1050.0F}});
  CHECK(room.target().prompt().empty());
}

} // namespace dwe::app
