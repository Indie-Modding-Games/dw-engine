#include <Field.hpp>
#include <FigurePushes.hpp>
#include <FigureRide.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>
#include <ScriptedMotion.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "RideTestSupport.hpp"

using namespace dwe::game::field;
using namespace dwe::game::field::testing;
using dwe::assets::collisionCellAt;
using dwe::assets::MapFigure;

namespace {

constexpr glm::vec2 Right{1.0F, 0.0F};

} // namespace

TEST_CASE("a player on a figure sits on its seat and does not walk") {
  RideRoom room;
  CHECK_FALSE(room.ride().riding());
  REQUIRE(room.ride().mount(room.key));
  CHECK(room.player() == room.crate() + glm::vec3{0.0F, Seat, 0.0F});
  CHECK_FALSE(room.ride().mount(room.key));
  for (int count = 0; count < 30; ++count) {
    room.tick({.stick = Away});
  }
  CHECK(room.player() == room.crate() + glm::vec3{0.0F, Seat, 0.0F});
  CHECK(room.field.actors().timing().gameTimeRan());
  const auto* actor = room.world.registry().try_get<ScriptedActor>(room.field.bodies().player);
  REQUIRE(actor != nullptr);
  CHECK(actor->clip == SittingClip);
}

TEST_CASE("only a figure with a seat is ridden") {
  RideRoom room{crateAt(0, 1000)};
  CHECK_FALSE(room.ride().mount(room.key));
  CHECK_FALSE(room.ride().mount(room.key + 1));
  CHECK_FALSE(room.ride().dismount());
}

TEST_CASE("the marks are the places it fits, one of them chosen") {
  RideRoom room;
  SUBCASE("all of them") {
    REQUIRE(room.ride().mount(room.key));
    room.tick();
    CHECK(room.ride().marks().all().size() == 4);
  }
  SUBCASE("not onto a wall, nor onto a way out") {
    room.map.collision.setValue(collisionCellAt({400.0F, 0.0F, -1800.0F}), 112);
    room.field.enterMapAt(room.map, at(0.0F, -700.0F, Pi), at(0.0F, -300.0F));
    room.field.terrain().blockCells(collisionCellAt({-400.0F, 0.0F, -1800.0F}), 1, 1);
    REQUIRE(room.ride().mount(room.key));
    room.tick();
    CHECK(room.ride().marks().all().size() == 2);
  }
  CHECK(room.chosen().has_value());
}

TEST_CASE("the directions reach every mark, one press at a time") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  std::vector<glm::ivec2> seen;
  for (const glm::vec2 stick : {-Right, -Right, -Right, -Right, Right, Right, Right, Right}) {
    room.press(stick);
    REQUIRE(room.chosen());
    if (!std::ranges::contains(seen, *room.chosen())) {
      seen.push_back(*room.chosen());
    }
  }
  CHECK(seen.size() == 4);
  const std::optional<glm::ivec2> last = room.chosen();
  // Held, it counts once until it repeats.
  room.tick({.stick = -Right});
  const std::optional<glm::ivec2> next = room.chosen();
  CHECK(next != last);
  room.tick({.stick = -Right});
  CHECK(room.chosen() == next);
}

TEST_CASE("confirm takes the figure and its rider to the chosen mark, over a hop") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  const glm::ivec2 target = room.chosen().value();
  const float ground = room.crate().y;
  room.tick({.confirm = true});
  CHECK(room.ride().marks().all().empty());
  float highest = 0.0F;
  std::int32_t sections = 0;
  for (int count = 0; count < 90; ++count) {
    room.tick();
    highest = std::max(highest, room.player().y - ground);
    sections += room.field.triggers().events().confirmSection() == LeapLanded ? 1 : 0;
  }
  CHECK(room.field.stage().figures().all().front().point() == target);
  CHECK(room.player() == room.crate() + glm::vec3{0.0F, Seat, 0.0F});
  CHECK(highest > static_cast<float>(Seat) + 190.0F);
  CHECK(highest <= static_cast<float>(Seat) + 200.5F);
  CHECK(sections == 1);
  CHECK(room.ride().riding());
}

TEST_CASE("a figure in the air blocks where it left and where it lands, not between") {
  RideRoom room;
  REQUIRE(room.field.stage().figures().slideTo(room.key, {400, 1800}));
  for (int count = 0; count < 24; ++count) {
    room.tick();
  }
  const glm::vec3 now = room.crate();
  REQUIRE(room.field.stage().figures().sliding());
  CHECK(room.blockedAt(0.0F, -1000.0F));
  CHECK(room.blockedAt(400.0F, -1800.0F));
  CHECK_FALSE(room.blockedAt(now.x, now.z));
}

TEST_CASE("a click chooses a mark, and a second one goes there") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  const FieldInput click{.moveTarget = glm::vec3{-800.0F, 0.0F, -1400.0F}};
  room.tick(click);
  CHECK(room.chosen() == glm::ivec2{-800, 1400});
  room.tick({.moveTarget = glm::vec3{0.0F, 0.0F, 2000.0F}});
  CHECK(room.chosen() == glm::ivec2{-800, 1400});
  room.tick(click);
  CHECK(room.field.stage().figures().sliding());
}

TEST_CASE("cancel puts the player and the partner beside the figure") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  room.tick({.cancelTarget = true});
  CHECK_FALSE(room.ride().riding());
  CHECK(room.player().y == room.crate().y);
  CHECK(room.ride().marks().all().empty());
  CHECK_FALSE(room.world.registry().all_of<ScriptedActor>(room.field.bodies().player));
  const glm::vec3 before = room.player();
  for (int count = 0; count < 30; ++count) {
    room.tick({.stick = -Away});
  }
  CHECK(room.player().z > before.z + 100.0F);
}

TEST_CASE("a script holds the ride and leaves the player sitting") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  room.field.stage().holds().holdForScript(true);
  room.tick({.confirm = true});
  CHECK(room.ride().marks().all().empty());
  CHECK_FALSE(room.field.stage().figures().sliding());
  room.field.stage().holds().holdForScript(false);
  const auto* actor = room.world.registry().try_get<ScriptedActor>(room.field.bodies().player);
  REQUIRE(actor != nullptr);
  CHECK(actor->clip == SittingClip);
  room.tick();
  CHECK(room.ride().marks().all().size() == 4);
}

TEST_CASE("a figure steps a short way with its rider") {
  MapFigure crate = riddenCrate();
  crate.ride->steps = {{0, 200}};
  RideRoom room{crate};
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  CHECK(room.ride().marks().all().size() == 1);
}

TEST_CASE("one of the partner's scenes gets the player off first") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.tick();
  SUBCASE("standing") {}
  SUBCASE("in the air") {
    room.tick({.confirm = true});
    for (int count = 0; count < 20; ++count) {
      room.tick();
    }
    REQUIRE(room.field.stage().figures().sliding());
  }
  room.field.stage().holds().holdForCare(true);
  CHECK_FALSE(room.ride().riding());
  CHECK(room.player().y == room.crate().y);
  CHECK_FALSE(room.blockedAt(room.player().x, room.player().z));
  const glm::vec3 beside = room.player();
  for (int count = 0; count < 90; ++count) {
    room.tick();
  }
  CHECK(room.player() == beside);
  room.field.stage().holds().holdForCare(false);
  CHECK_FALSE(room.field.stage().figures().sliding());
  CHECK_FALSE(room.ride().riding());
}

TEST_CASE("sending the figures home takes the rider along") {
  RideRoom room;
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
  REQUIRE(room.ride().mount(room.key));
  room.field.stage().figures().sendHome();
  room.tick();
  CHECK(room.crate().x == 0.0F);
  CHECK(room.player() == room.crate() + glm::vec3{0.0F, Seat, 0.0F});
}

TEST_CASE("a place kept up on a seat is on the ground when the map is entered") {
  RideRoom room;
  room.field.enterMapAt(room.map, {.position = {0.0F, Seat, -1000.0F}, .yaw = 0.0F});
  CHECK(room.player().y == 0.0F);
  CHECK(groundDistance(room.player(), room.crate()) >= static_cast<float>(FigureRadius));
}

TEST_CASE("entering a map ends the ride") {
  RideRoom room;
  REQUIRE(room.ride().mount(room.key));
  room.field.enterMapAt(room.map, at(0.0F, 0.0F));
  CHECK_FALSE(room.ride().riding());
  CHECK(room.player() == glm::vec3{0.0F, 0.0F, 0.0F});
}
