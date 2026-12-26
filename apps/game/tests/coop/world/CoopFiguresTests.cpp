// The figures of a map in a shared game: every game ends with the same ones in the same places.
#include <Field.hpp>
#include <FigureStore.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "CoopWorldStateSupport.hpp"
#include "coop/world/CoopFigures.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world_state;
using dwe::assets::figureKeyOf;
using dwe::game::field::FigureStore;
using dwe::game::field::testing::originalRules;
using dwe::game::field::testing::roomMap;

namespace {

const std::int32_t Crate = figureKeyOf("crate");
const std::int32_t Barrel = figureKeyOf("barrel");
constexpr glm::ivec2 CrateHome{0, 1000};
constexpr glm::ivec2 BarrelHome{1000, 1000};
constexpr glm::ivec2 Free{0, 1500};

dwe::assets::MapFigure figureAt(std::string id, glm::ivec2 home, bool stays) {
  dwe::assets::MapFigure figure;
  figure.id = std::move(id);
  figure.model = "figure/crate";
  figure.position = {home.x, 0, home.y};
  figure.radius = 150;
  figure.stays = stays;
  return figure;
}

dwe::assets::MapDocument figureMap(const std::string& id) {
  dwe::assets::MapDocument map = roomMap(id);
  map.figures = {figureAt("crate", CrateHome, false), figureAt("barrel", BarrelHome, true)};
  // The cave by night is the cave.
  map.figuresOf = id == "cave_night" ? "cave" : "";
  return map;
}

// One player's game with a real field: what it shares of its figures, and what it takes.
struct FigureGame {
  WorldGame game;
  FigureStore store;
  dwe::scene::World world;
  dwe::game::field::Field field{world, originalRules()};

  FigureGame() {
    field.stage().figures().setStore(&store);
    load("room");
  }
  void load(const std::string& map) {
    field.enterMapAt(figureMap(map), {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F});
    game.mapId = map;
    ++game.serial;
  }
  CoopWorldView view() {
    CoopWorldView view = game.view();
    view.figures = &field.stage().figures();
    view.figuresMap = game.mapId == "cave_night" ? "cave" : game.mapId;
    view.figureStore = &store;
    return view;
  }
  void take(const CoopWorldShare& share) {
    for (const coop::WorldEdit& edit : share.mapEdits) {
      applyCoopFigureEdit(field.stage().figures(), edit, share.arriving);
    }
    // Longer than any slide.
    for (int tick = 0; tick < 200; ++tick) {
      field.stage().figures().tick(0.05F);
    }
  }
  [[nodiscard]] glm::ivec2 at(std::int32_t figure) const {
    return field.stage().figures().find(figure)->point();
  }
};

struct FigureSession {
  FigureGame hostGame;
  FigureGame firstGame;
  FigureGame secondGame;
  CoopHostWorld host{"Host", "agumon"};
  CoopGuestWorld first{1};
  CoopGuestWorld second{2};
  std::uint32_t sequence = 10;

  FigureSession() {
    joinBoth(host);
    settle();
  }
  void exchange() {
    auto hostView = hostGame.view();
    const CoopWorldShare fromHost = host.share(hostView);
    hostGame.take(fromHost);
    deliver(fromHost.out, 1, first);
    deliver(fromHost.out, 2, second);
    guestTurn(1, first, firstGame);
    guestTurn(2, second, secondGame);
  }
  // Enough for an ask, its change and what follows from it.
  void settle() {
    for (int tick = 0; tick < 4; ++tick) {
      exchange();
    }
  }
  void standOn(coop::PlayerId id, FigureGame& game, const std::string& map) {
    hearStanding(host, id, sequence += 3, map);
    game.load(map);
  }
  // The first guest, alone on a map the host is not on, moves its two figures.
  void moveBothInCave() {
    host.setRoam(coop::CoopRoam::Free);
    standOn(1, firstGame, "cave");
    settle();
    firstGame.game.mapEdits = {coopFigureMove(Crate, Free), coopFigureMove(Barrel, {1000, 1500})};
    settle();
  }
  [[nodiscard]] bool allAt(std::int32_t figure, glm::ivec2 point) const {
    return hostGame.at(figure) == point && firstGame.at(figure) == point &&
           secondGame.at(figure) == point;
  }

private:
  void guestTurn(coop::PlayerId id, CoopGuestWorld& guest, FigureGame& game) {
    auto view = game.view();
    const CoopWorldShare share = guest.share(view);
    game.take(share);
    deliver(share.out, id, host);
  }
};

} // namespace

TEST_CASE("a figure's place travels whole") {
  for (const glm::ivec2 point : {glm::ivec2{0, 0}, {-32768, 32767}, {300, -450}, {-1, -1}}) {
    CHECK(coopFigurePoint(coopFigureMove(Crate, point)) == point);
  }
}

TEST_CASE("a guest's figure moves in every game once the host says so") {
  FigureSession session;
  session.firstGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.exchange();
  // Asked, not moved.
  CHECK(session.firstGame.at(Crate) == CrateHome);
  session.settle();
  CHECK(session.allAt(Crate, Free));
}

TEST_CASE("a figure the host finds no room for stays where it is in every game") {
  FigureSession session;
  session.firstGame.game.mapEdits = {coopFigureMove(Crate, BarrelHome)};
  session.settle();
  CHECK(session.allAt(Crate, CrateHome));
}

TEST_CASE("two players who move one figure at once end with the same map") {
  FigureSession session;
  constexpr glm::ivec2 Other{-500, 1000};
  session.firstGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.secondGame.game.mapEdits = {coopFigureMove(Crate, Other)};
  session.settle();
  CHECK(session.allAt(Crate, Free));
}

TEST_CASE("two players who push one figure the same way move it once") {
  FigureSession session;
  session.firstGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.secondGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.settle();
  CHECK(session.allAt(Crate, Free));
  // One already there is no change to tell.
  CHECK_FALSE(
      coopFigureMayMove(session.hostGame.field.stage().figures(), coopFigureMove(Crate, Free)));
  const std::vector<dwe::game::coop::WorldEdit> live{coopFigureMove(Crate, Free)};
  CHECK_FALSE(coopFigureMayMove(live, coopFigureMove(Crate, Free)));
}

TEST_CASE("all the figures go home in every game") {
  FigureSession session;
  session.hostGame.field.stage().figures().put(Crate, Free);
  session.hostGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.settle();
  REQUIRE(session.allAt(Crate, Free));
  session.secondGame.game.mapEdits = {coopFiguresHome()};
  session.settle();
  CHECK(session.allAt(Crate, CrateHome));
}

TEST_CASE("a player who loads the map later finds the figures where the host has them") {
  FigureSession session;
  session.hostGame.field.stage().figures().put(Crate, Free);
  session.hostGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.settle();
  // Its own load starts from home.
  session.firstGame.load("room");
  REQUIRE(session.firstGame.at(Crate) == CrateHome);
  session.settle();
  CHECK(session.allAt(Crate, Free));
}

TEST_CASE("in free roam a figure moved where the host is not is there for whoever comes") {
  FigureSession session;
  session.moveBothInCave();
  CHECK(session.firstGame.at(Crate) == Free);
  CHECK(session.hostGame.at(Crate) == CrateHome);

  session.standOn(2, session.secondGame, "cave");
  session.settle();
  CHECK(session.secondGame.at(Crate) == Free);
  // Nobody may put another on the same point.
  session.secondGame.game.mapEdits = {coopFigureMove(Barrel, Free)};
  session.settle();
  CHECK(session.firstGame.at(Barrel) == glm::ivec2{1000, 1500});

  session.hostGame.load("cave");
  session.settle();
  CHECK(session.allAt(Crate, Free));
  CHECK(session.allAt(Barrel, {1000, 1500}));
}

TEST_CASE("a figure that stays is where it was left, for a player who was not there") {
  FigureSession session;
  session.moveBothInCave();
  session.standOn(1, session.firstGame, "room");
  session.settle();
  session.standOn(2, session.secondGame, "cave");
  session.settle();
  CHECK(session.secondGame.at(Crate) == CrateHome);
  CHECK(session.secondGame.at(Barrel) == glm::ivec2{1000, 1500});
}

TEST_CASE("two players on the two maps of one place have the same figures") {
  FigureSession session;
  session.moveBothInCave();
  // The hour changes: the second comes in by night while the first is still in the day's map.
  session.standOn(2, session.secondGame, "cave_night");
  session.settle();
  CHECK(session.secondGame.at(Crate) == Free);
  CHECK(session.secondGame.at(Barrel) == glm::ivec2{1000, 1500});

  // Whoever moves one, moves it on both.
  session.secondGame.game.mapEdits = {coopFigureMove(Barrel, {1000, 2000})};
  session.settle();
  CHECK(session.firstGame.at(Barrel) == glm::ivec2{1000, 2000});
  session.firstGame.game.mapEdits = {coopFigureMove(Crate, {500, 1500})};
  session.settle();
  CHECK(session.secondGame.at(Crate) == glm::ivec2{500, 1500});

  // The one by night alone keeps them for who comes next, on either.
  session.standOn(1, session.firstGame, "room");
  session.settle();
  session.standOn(1, session.firstGame, "cave_night");
  session.settle();
  CHECK(session.firstGame.at(Crate) == glm::ivec2{500, 1500});
  session.hostGame.load("cave");
  session.settle();
  CHECK(session.allAt(Crate, {500, 1500}));
  CHECK(session.allAt(Barrel, {1000, 2000}));
}

TEST_CASE("the host by night and a guest by day move the same figures") {
  FigureSession session;
  session.host.setRoam(dwe::game::coop::CoopRoam::Free);
  session.standOn(1, session.firstGame, "cave");
  session.hostGame.load("cave_night");
  session.settle();
  session.hostGame.field.stage().figures().put(Crate, Free);
  session.hostGame.game.mapEdits = {coopFigureMove(Crate, Free)};
  session.settle();
  CHECK(session.firstGame.at(Crate) == Free);
  // By the host's own field, where the crate is now.
  session.firstGame.game.mapEdits = {coopFigureMove(Barrel, Free)};
  session.settle();
  CHECK(session.hostGame.at(Barrel) == BarrelHome);
  session.firstGame.game.mapEdits = {coopFigureMove(Barrel, {1000, 1500})};
  session.settle();
  CHECK(session.hostGame.at(Barrel) == glm::ivec2{1000, 1500});
}
