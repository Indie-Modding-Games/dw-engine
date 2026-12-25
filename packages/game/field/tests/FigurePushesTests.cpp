#include <Field.hpp>
#include <FigurePushes.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>

#include "FigureTestSupport.hpp"

using namespace dwe::game::field;
using namespace dwe::game::field::testing;
using dwe::assets::collisionCellAt;
using dwe::assets::MapFigure;

namespace {

constexpr std::int32_t Landed = 160;

// A crate 1000 ahead that is pushed 500 further away, and no other way.
MapFigure pushedCrate() {
  MapFigure crate = crateAt(0, 1000);
  crate.push = {.steps = {{0, 500}}, .section = Landed};
  return crate;
}

// The player against the near side of a crate, with the partner out of the way.
struct PushRoom : CrateField {
  explicit PushRoom(const MapFigure& figure = pushedCrate()) : CrateField(figure) {
    field.enterMapAt(map, at(0.0F, -700.0F, Pi), at(-1500.0F, 0.0F));
  }

  // Holds the stick for a time, moving what is pushed as the game does; tells the sections asked.
  std::int32_t lean(glm::vec2 stick, float seconds) {
    std::int32_t sections = 0;
    field.actors().host().setInput({.stick = stick, .run = false});
    for (float left = seconds; left > 0.0F; left -= Tick) {
      field.tick(Tick);
      moveAsked(field);
      sections += field.triggers().events().confirmSection() == Landed ? 1 : 0;
    }
    return sections;
  }
};

} // namespace

TEST_CASE("leaning on a figure for half a second moves it one step") {
  PushRoom room;
  CHECK(room.lean(Away, 0.4F) == 0);
  CHECK(room.crate().z == -1000.0F);
  room.lean(Away, 0.4F);
  CHECK(room.crate().z < -1000.0F);
  // 500 at 50 a frame: half a second; its section runs once.
  CHECK(room.lean({}, 1.0F) == 1);
  CHECK(room.crate().z == -1500.0F);
  CHECK(room.lean({}, 1.0F) == 0);
}

TEST_CASE("letting go before the half second starts it over") {
  PushRoom room;
  for (int time = 0; time < 4; ++time) {
    room.lean(Away, 0.3F);
    room.lean({}, 0.1F);
  }
  CHECK(room.crate().z == -1000.0F);
}

TEST_CASE("a figure is pushed along its own steps only") {
  PushRoom room;
  SUBCASE("from the side") {
    room.field.enterMapAt(room.map, at(-300.0F, -1000.0F), at(-1500.0F, 0.0F));
    room.lean({1.0F, 0.0F}, 2.0F);
  }
  SUBCASE("from the far side, back") {
    room.field.enterMapAt(room.map, at(0.0F, -1300.0F), at(-1500.0F, 0.0F));
    room.lean({0.0F, -1.0F}, 2.0F);
  }
  SUBCASE("beside it, walking past") {
    room.field.enterMapAt(room.map, at(-300.0F, -700.0F), at(-1500.0F, 0.0F));
    room.lean(Away, 2.0F);
  }
  CHECK(room.crate().z == -1000.0F);
  CHECK(room.crate().x == 0.0F);
}

TEST_CASE("a figure without steps is not pushed") {
  PushRoom room{crateAt(0, 1000)};
  room.lean(Away, 2.0F);
  CHECK(room.crate().z == -1000.0F);
}

TEST_CASE("a push needs its whole way free") {
  PushRoom room;
  SUBCASE("a wall halfway") {
    room.field.terrain().blockCells(collisionCellAt({0.0F, 0.0F, -1300.0F}), 1, 1);
  }
  SUBCASE("another figure where it would land") {
    MapFigure lamp = crateAt(0, 1500);
    lamp.id = "lamp";
    room.map.figures.push_back(lamp);
    room.field.enterMapAt(room.map, at(0.0F, -700.0F, Pi), at(-1500.0F, 0.0F));
  }
  SUBCASE("a cell that leaves the map") {
    room.map.collision.setValue(collisionCellAt({0.0F, 0.0F, -1500.0F}), 112);
    room.field.enterMapAt(room.map, at(0.0F, -700.0F, Pi), at(-1500.0F, 0.0F));
  }
  room.lean(Away, 1.0F);
  CHECK(room.crate().z == -1000.0F);
}

TEST_CASE("a push nobody answers is forgotten") {
  PushRoom room;
  // Whoever decides says nothing: the figure stays.
  room.field.actors().host().setInput({.stick = Away, .run = false});
  for (float left = 0.7F; left > 0.0F; left -= Tick) {
    room.field.tick(Tick);
  }
  REQUIRE(room.field.stage().pushes().takeAsked());
  SUBCASE("then another player's move to the same place runs nothing here") {
    room.lean({}, 4.0F);
    REQUIRE(room.field.stage().figures().slideTo(room.key, {0, 1500}));
    CHECK(room.lean({}, 1.5F) == 0);
  }
  SUBCASE("but a late answer still counts") {
    room.lean({}, 1.5F);
    REQUIRE(room.field.stage().figures().slideTo(room.key, {0, 1500}));
    CHECK(room.lean({}, 1.5F) == 1);
  }
}

TEST_CASE("a push that would shut the player in is refused") {
  PushRoom room;
  // The player's room, twelve cells wide, opens onto a corridor with the exit at its end; the crate
  // would land in it.
  const auto corridorOf = [&room](std::int32_t halfWidth) {
    fill(room.map, {.column = 30, .row = 30}, {.column = 69, .row = 69}, Blocked);
    fill(room.map, {.column = 44, .row = 37}, {.column = 55, .row = 48}, 0);
    fill(room.map, {.column = 50 - halfWidth, .row = 32}, {.column = 49 + halfWidth, .row = 36}, 0);
    fill(room.map, {.column = 50 - halfWidth, .row = 30}, {.column = 49 + halfWidth, .row = 31},
         112);
    room.field.enterMapAt(room.map, at(0.0F, -700.0F, Pi), at(-400.0F, -300.0F));
    room.lean(Away, 1.0F);
    return room.crate().z != -1000.0F;
  };
  CHECK_FALSE(corridorOf(2));
  CHECK(corridorOf(6));
}
