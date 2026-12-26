#include <Field.hpp>
#include <FigureStore.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>

#include "FigureTestSupport.hpp"

using namespace dwe::game::field;
using namespace dwe::game::field::testing;
using dwe::assets::collisionCellAt;
using dwe::assets::figureKeyOf;
using dwe::assets::MapFigure;

namespace {

void standPlayer(CrateField& room, glm::vec3 place) {
  const auto player = room.field.actors().host().entity();
  dwe::scene::place(room.world.registry().get<dwe::scene::Transform>(player), place, 0.0F);
}

void checkBeside(const CrateField& room) {
  const glm::vec3 player = room.field.actors().host().state().position;
  CHECK(groundDistance(player, room.crate()) >= static_cast<float>(FigureRadius));
  CHECK_FALSE(room.blockedAt(player.x, player.z));
}

} // namespace

TEST_CASE("a figure blocks the cells under it and nothing else") {
  const CrateField room;
  CHECK(room.blockedAt(0.0F, -1000.0F));
  CHECK(room.blockedAt(60.0F, -1060.0F));
  CHECK_FALSE(room.blockedAt(0.0F, -700.0F));
  CHECK_FALSE(room.blockedAt(300.0F, -1000.0F));
}

TEST_CASE("the player walks up to a figure and no further") {
  CrateField room;
  runHost(room.field, {0.0F, 1.0F}, 1.5F);
  const float z = room.field.actors().host().state().position.z;
  CHECK(z < -400.0F);
  CHECK(z > -1000.0F + static_cast<float>(FigureRadius));
}

TEST_CASE("a figure slides at its pace, solid at both ends, and frees the cells it leaves") {
  CrateField room;
  REQUIRE(room.field.stage().figures().slideTo(room.key, {1000, 1000}));
  CHECK(room.blockedAt(1000.0F, -1000.0F));
  CHECK(room.blockedAt(0.0F, -1000.0F));
  // 1000 units at 50 a frame of the original: 20 frames, one second.
  run(room.field, 0.5F);
  CHECK(room.field.stage().figures().sliding());
  CHECK(room.crate().x == doctest::Approx(500.0F).epsilon(0.05));
  run(room.field, 0.6F);
  CHECK_FALSE(room.field.stage().figures().sliding());
  CHECK(room.crate().x == 1000.0F);
  CHECK_FALSE(room.blockedAt(0.0F, -1000.0F));
  CHECK(room.blockedAt(1000.0F, -1000.0F));
}

TEST_CASE("a figure gives back the trigger cell it stood on") {
  MapDocument map = roomWith(crateAt(0, 1000));
  const dwe::assets::CollisionCell sign = collisionCellAt({0.0F, 0.0F, -1000.0F});
  map.collision.setValue(sign, 85);
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F));
  CHECK(field.terrain().collision().isBlocked(sign));
  REQUIRE(field.stage().figures().put(figureKeyOf("crate"), {1000, 1000}));
  CHECK(field.terrain().collision().value(sign) == 85);
}

TEST_CASE("cells a script closes under a figure stay closed when it leaves") {
  CrateField room;
  room.field.terrain().blockCells(collisionCellAt({0.0F, 0.0F, -1000.0F}), 1, 1);
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
  CHECK(room.blockedAt(0.0F, -1000.0F));
}

TEST_CASE("a figure does not go into a wall, out of the grid or onto somebody") {
  CrateField room;
  Figures& figures = room.field.stage().figures();
  SUBCASE("the player") {
    CHECK_FALSE(figures.slideTo(room.key, {0, 100}));
  }
  SUBCASE("out of the grid") {
    CHECK_FALSE(figures.slideTo(room.key, {0, 5100}));
  }
  SUBCASE("no such figure") {
    CHECK_FALSE(figures.slideTo(figureKeyOf("lamp"), {1000, 1000}));
  }
  SUBCASE("a wall") {
    room.field.terrain().blockCells(collisionCellAt({1000.0F, 0.0F, -1000.0F}), 1, 1);
    CHECK_FALSE(figures.slideTo(room.key, {1000, 1000}));
  }
  CHECK_FALSE(figures.sliding());
  CHECK(room.crate().z == -1000.0F);
  CHECK(room.store.maps().empty());
}

TEST_CASE("two figures never share a place") {
  MapDocument map = roomWith(crateAt(0, 1000));
  MapFigure lamp = crateAt(1000, 1000);
  lamp.id = "lamp";
  map.figures.push_back(lamp);
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F));
  CHECK_FALSE(field.stage().figures().slideTo(figureKeyOf("crate"), {1000, 1000}));
  CHECK_FALSE(field.stage().figures().slideTo(figureKeyOf("crate"), {1000, 1200}));
  CHECK(field.stage().figures().slideTo(figureKeyOf("crate"), {1000, 1500}));
}

TEST_CASE("a moved figure goes home when the map is entered again, unless it stays") {
  MapFigure crate = crateAt(0, 1000);
  const auto afterReturning = [&crate] {
    CrateField room{crate};
    REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
    CHECK(room.store.of("room").size() == 1);
    room.field.enterMapAt(room.map, at(0.0F, 0.0F));
    return std::pair{room.crate().x, room.store.maps().size()};
  };
  CHECK(afterReturning() == std::pair{0.0F, std::size_t{0}});
  crate.stays = true;
  CHECK(afterReturning() == std::pair{1000.0F, std::size_t{1}});
}

TEST_CASE("one left where another began is still there on coming back") {
  MapFigure crate = crateAt(0, 1000);
  crate.stays = true;
  MapFigure lamp = crateAt(1000, 1000);
  lamp.id = "lamp";
  lamp.stays = true;
  CrateField room{crate};
  room.map.figures.push_back(lamp);
  Figures& figures = room.field.stage().figures();
  const auto comeBackWith = [&](glm::ivec2 cratePoint, glm::ivec2 lampPoint) {
    room.store.put("room", figureKeyOf("crate"), cratePoint);
    room.store.put("room", figureKeyOf("lamp"), lampPoint);
    room.field.enterMapAt(room.map, at(0.0F, 0.0F));
    return std::pair{figures.find(figureKeyOf("crate"))->point(),
                     figures.find(figureKeyOf("lamp"))->point()};
  };
  using Points = std::pair<glm::ivec2, glm::ivec2>;
  CHECK(comeBackWith({1000, 1000}, {1000, 1600}) == Points{{1000, 1000}, {1000, 1600}});
  CHECK(comeBackWith({1000, 1000}, {0, 1000}) == Points{{1000, 1000}, {0, 1000}});
  // Both on one spot: one of them keeps it.
  const Points shared = comeBackWith({-1000, 1000}, {-1000, 1000});
  CHECK(shared.first != shared.second);
  CHECK(room.store.of("room").size() == 1);
}

TEST_CASE("a figure moved on one of two maps that share it stands there on the other") {
  MapFigure crate = crateAt(0, 1000);
  crate.stays = true;
  CrateField room{crate};
  MapDocument night = roomMap("night");
  night.figures = room.map.figures;
  night.figuresOf = "room";
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
  room.field.enterMapAt(night, at(0.0F, 0.0F));
  CHECK(room.field.terrain().mapId() == "night");
  CHECK(room.crate().x == 1000.0F);
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1500}));
  CHECK(room.store.of("night").empty());
  room.field.enterMapAt(room.map, at(0.0F, 0.0F));
  CHECK(room.crate().z == -1500.0F);
}

TEST_CASE("nobody is left inside a figure that slides through him") {
  CrateField room;
  standPlayer(room, {500.0F, 0.0F, -1000.0F});
  REQUIRE(room.field.stage().figures().slideTo(room.key, {1000, 1000}));
  // The way is closed from the start.
  CHECK(room.blockedAt(700.0F, -1000.0F));
  run(room.field, 1.2F);
  REQUIRE(room.crate().x == 1000.0F);
  checkBeside(room);
  CHECK_FALSE(room.blockedAt(500.0F, -1000.0F));
}

TEST_CASE("a figure left where a wall is now goes home") {
  MapFigure crate = crateAt(0, 1000);
  crate.stays = true;
  CrateField room{crate};
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
  room.map.collision.setValue(collisionCellAt({1000.0F, 0.0F, -1000.0F}), Blocked);
  room.field.enterMapAt(room.map, at(0.0F, 0.0F));
  CHECK(room.crate().x == 0.0F);
  CHECK(room.store.maps().empty());
}

TEST_CASE("sending the figures home puts every one back and forgets it") {
  CrateField room;
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
  room.field.stage().figures().sendHome();
  CHECK(room.crate().x == 0.0F);
  CHECK(room.store.maps().empty());
}

TEST_CASE("a figure that goes home moves whoever stands there aside") {
  CrateField room;
  REQUIRE(room.field.stage().figures().put(room.key, {1000, 1000}));
  standPlayer(room, {0.0F, 0.0F, -1000.0F});
  room.field.stage().figures().sendHome();
  CHECK(room.crate().x == 0.0F);
  checkBeside(room);
}

TEST_CASE("a player placed inside a figure appears beside it") {
  CrateField room;
  room.field.enterMapAt(room.map, at(0.0F, -1000.0F));
  checkBeside(room);
}

TEST_CASE("confirm facing a figure asks for its section") {
  CrateField room;
  const auto asks = [&room](float yaw) {
    room.field.enterMapAt(room.map, at(0.0F, -700.0F, yaw));
    room.field.actors().host().setInput({.confirm = true});
    room.field.tick(Tick);
    return room.field.triggers().events().confirmSection().value_or(0);
  };
  CHECK(asks(Pi) == FigureSection);
  CHECK(asks(0.0F) == 0);
  CHECK(asks(Pi / 2.0F) == 0);
}

TEST_CASE("a figure without a section is not talked to") {
  MapFigure crate = crateAt(0, 1000);
  crate.section = 0;
  const CrateField room{crate};
  CHECK(room.field.stage().figures().faced({0.0F, 0.0F, -700.0F}, Pi) == nullptr);
}
