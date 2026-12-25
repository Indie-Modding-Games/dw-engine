// The other players of a shared game who ride a figure.
#include <Field.hpp>
#include <FigurePushes.hpp>
#include <FigureRide.hpp>
#include <FigureRiders.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>

#include "RideTestSupport.hpp"

using namespace dwe::game::field;
using namespace dwe::game::field::testing;
using dwe::assets::MapFigure;
using dwe::scene::Transform;

namespace {

constexpr glm::vec3 OnSeat{0.0F, Seat, 0.0F};
constexpr glm::ivec2 Leap{400, 1800};

// The room with another player beside the crate.
struct SharedRoom : RideRoom {
  explicit SharedRoom(const MapFigure& figure = riddenCrate()) : RideRoom(figure) {
    REQUIRE(field.actors().guests().add(GuestPlayerId, at(-400.0F, -1000.0F)));
  }
  [[nodiscard]] FigureRiders& riders() { return field.stage().riders(); }
  void seat(std::int32_t figure) {
    riders().set({{.id = GuestPlayerId,
                   .figure = figure,
                   .entity = field.actors().guests().playerEntity(GuestPlayerId)}});
  }
  [[nodiscard]] const Transform& other() {
    return world.registry().get<Transform>(
        field.actors().guests().playerEntity(GuestPlayerId).value());
  }
};

MapFigure crateToPush() {
  MapFigure crate = riddenCrate();
  crate.push.steps = {{0, 500}};
  return crate;
}

} // namespace

TEST_CASE("another player on a figure goes with it, drawn between the same two places") {
  SharedRoom room;
  room.seat(room.key);
  CHECK(room.other().position == room.crate() + OnSeat);
  const auto teleports = room.other().placements;
  REQUIRE(room.field.stage().figures().slideTo(room.key, Leap));
  float highest = 0.0F;
  for (int count = 0; count < 200; ++count) {
    room.tick();
    const FigureOnMap& crate = room.field.stage().figures().all().front();
    CHECK(room.other().position == crate.raised() + OnSeat);
    CHECK(room.other().previousPosition == crate.drawnLast + OnSeat);
    highest = std::max(highest, room.other().position.y);
  }
  CHECK(highest > Seat + 150.0F);
  CHECK(room.field.stage().figures().all().front().point() == Leap);
  CHECK(room.other().placements == teleports);
}

TEST_CASE("where his own game has him does not take him off the seat") {
  SharedRoom room;
  room.seat(room.key);
  REQUIRE(room.field.actors().guests().drive(GuestPlayerId,
                                             CharacterState{.position = {300.0F, 0.0F, 0.0F}}));
  room.tick();
  CHECK(room.other().position == room.crate() + OnSeat);
  room.riders().set({});
  room.tick();
  CHECK(room.other().position == glm::vec3{300.0F, 0.0F, 0.0F});
}

TEST_CASE("nobody gets on a figure somebody rides, on this map or on the one it shares it with") {
  SharedRoom room;
  SUBCASE("here") {
    room.seat(room.key);
  }
  SUBCASE("on the other map") {
    room.riders().set({{.id = GuestPlayerId, .figure = room.key, .entity = {}}});
  }
  CHECK(room.riders().figureUnder(GuestPlayerId) == room.key);
  CHECK_FALSE(room.ride().mount(room.key));
  room.tick();
  room.riders().set({});
  CHECK(room.ride().mount(room.key));
}

TEST_CASE("a figure somebody rides is not pushed") {
  SharedRoom room{crateToPush()};
  const glm::vec3 home = room.crate();
  room.seat(room.key);
  for (int count = 0; count < 90; ++count) {
    room.tick({.stick = Away});
  }
  CHECK(room.crate() == home);
  CHECK_FALSE(room.field.stage().figures().sliding());
  room.riders().set({});
  // The other one gets off beside it, and the player is before it again: leaning eased him round.
  auto& registry = room.world.registry();
  dwe::scene::place(
      registry.get<Transform>(room.field.actors().guests().playerEntity(GuestPlayerId).value()),
      {-400.0F, 0.0F, -1000.0F}, 0.0F);
  dwe::scene::place(registry.get<Transform>(room.field.bodies().player), {0.0F, 0.0F, -700.0F}, Pi);
  for (int count = 0; count < 90; ++count) {
    room.tick({.stick = Away});
  }
  CHECK(room.crate() != home);
}

TEST_CASE("a figure the map does not have, or with no seat, carries nobody") {
  SharedRoom room{crateAt(0, 1000)};
  const glm::vec3 before = room.other().position;
  room.seat(room.key);
  CHECK(room.riders().all().empty());
  room.seat(room.key + 1);
  CHECK(room.riders().all().empty());
  room.tick();
  CHECK(room.other().position == before);
}

TEST_CASE("entering a map forgets who rode on the last one") {
  SharedRoom room;
  room.seat(room.key);
  room.field.enterMapAt(room.map, at(0.0F, 0.0F));
  CHECK(room.riders().all().empty());
}

TEST_CASE("a seat turns with its figure: up and ahead are negative, its right is the figure's") {
  MapFigure crate = riddenCrate();
  crate.ride->seat = {40, -Seat, 130};
  float way = 1.0F;
  SUBCASE("facing the camera") {
    crate.rotation = 0;
  }
  SUBCASE("facing away") {
    crate.rotation = 2048;
    way = -1.0F;
  }
  RideRoom room{crate};
  REQUIRE(room.ride().mount(room.key));
  const glm::vec3 seat = room.player() - room.crate();
  // World z grows toward the camera, so behind one that faces it is less.
  CHECK(seat.x == doctest::Approx(40.0F * way));
  CHECK(seat.y == doctest::Approx(static_cast<float>(Seat)));
  CHECK(seat.z == doctest::Approx(-130.0F * way));
}
