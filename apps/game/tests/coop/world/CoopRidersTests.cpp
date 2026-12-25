// Who rides a map's figures in a shared game: one player a figure, the same one in every game.
#include <Field.hpp>
#include <FigureRide.hpp>
#include <FigureRiders.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "CoopWorldStateSupport.hpp"
#include "CoopWorldSupport.hpp"
#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/world/CoopFigures.hpp"

namespace {

namespace coop = dwe::game::coop;
using dwe::app::coopFigureMove;
using dwe::app::CoopOutgoing;
using dwe::app::CoopWorldShare;
using dwe::app::CoopWorldView;
using dwe::app::test::coop_world::JoinedHost;
using dwe::app::test::coop_world::PlacedGuest;
using dwe::app::test::coop_world::stateOf;
using dwe::app::test::coop_world_state::wire;
using dwe::app::test::coop_world_state::WorldGame;
using dwe::game::field::testing::roomMap;
using dwe::net::Millis;

const std::int32_t Horse = dwe::assets::figureKeyOf("horse");
constexpr std::int32_t SeatHeight = 300;
constexpr std::uint32_t RidingClip = 9;
// In world space.
constexpr glm::ivec2 HorseHome{0, -1000};
constexpr glm::ivec2 LeftOfIt{-300, -1000};
constexpr glm::ivec2 RightOfIt{300, -1000};

dwe::assets::MapDocument horseMap(const std::string& id) {
  dwe::assets::MapFigure horse;
  horse.id = "horse";
  horse.model = "figure/horse";
  horse.position = {HorseHome.x, 0, -HorseHome.y};
  horse.radius = 150;
  horse.ride = {.seat = {0, -SeatHeight, 0},
                .clip = RidingClip,
                .steps = {{500, 1000}},
                .mark = "figure/mark",
                .chosen = "figure/chosen",
                .section = 0};
  dwe::assets::MapDocument map = roomMap(id);
  map.figures = {std::move(horse)};
  map.figuresOf = id == "cave_night" ? "cave" : "";
  return map;
}

// A host and two guests, each guest a stream of states as its own game would send them.
struct RiderSession : JoinedHost {
  WorldGame game;
  std::uint32_t serial = 0;
  std::uint32_t sequence = 0;
  std::uint32_t asks = 0;
  Millis now{0};
  // The corrections since the last `insist`, and the epoch each guest's states carry by them.
  std::map<coop::PlayerId, coop::PlayerCorrection> corrected;
  std::map<coop::PlayerId, std::uint16_t> epochs;

  RiderSession() {
    REQUIRE(host.join("Other", "patamon", Millis{0}) == coop::PlayerId{2});
    REQUIRE(field.actors().guests().add(2, {.position = {-500.0F, 0.0F, 0.0F}, .yaw = 0.0F}));
    host.setRoam(coop::CoopRoam::Free);
    enter("room");
    stand(1, LeftOfIt);
    stand(2, RightOfIt);
    step();
  }
  void enter(const std::string& map) {
    field.enterMapAt(horseMap(map), {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F});
    game.mapId = map;
    game.serial = ++serial;
    step();
    step();
  }
  // One tick of the host's game, as it runs: the field, the guests' bodies, the shared world.
  CoopWorldShare step() {
    now += Millis{50};
    field.tick(1.0F / 60.0F);
    for (const CoopOutgoing& sent : host.tick(field, serial, std::nullopt, now)) {
      if (const auto* correction = std::get_if<coop::PlayerCorrection>(&sent.message)) {
        corrected.insert_or_assign(sent.to, *correction);
        epochs[sent.to] = correction->epoch;
      }
    }
    CoopWorldView view = game.view();
    view.figures = &field.stage().figures();
    view.figuresMap = game.mapId == "cave_night" ? "cave" : game.mapId;
    return host.share(view);
  }
  void tell(coop::PlayerId id, coop::PlayerState state) {
    state.sequence = sequence += 3;
    state.epoch = epochs.at(id);
    host.receive(id, wire(state), now);
  }
  void stand(coop::PlayerId id, glm::ivec2 where, const std::string& map = "room") {
    tell(id, stateOf(id, 0, 0, where.x, where.y, map));
  }
  [[nodiscard]] static coop::PlayerState riderState(coop::PlayerId id,
                                                    const std::string& map = "room") {
    coop::PlayerState state = stateOf(id, 0, 0, HorseHome.x, HorseHome.y, map);
    state.y = SeatHeight;
    state.motion = coop::Motion::Idle;
    state.riding = Horse;
    return state;
  }
  // The states of as long as the host takes to put a refused player back.
  void insist(coop::PlayerId id, const std::string& map = "room") {
    corrected.clear();
    for (int count = 0; count < 3; ++count) {
      tell(id, riderState(id, map));
    }
    step();
  }
  [[nodiscard]] std::vector<coop::PlayerId> riders() const {
    std::vector<coop::PlayerId> ids;
    for (const auto& rider : field.stage().riders().all()) {
      ids.push_back(rider.id);
    }
    return ids;
  }
  [[nodiscard]] dwe::game::field::FigureRide& ride() { return field.stage().ride(); }
  // Whether the host moves the horse when this guest asks.
  bool pushes(coop::PlayerId id, const std::string& figuresMap) {
    host.receive(id,
                 wire(coop::WorldAsk{.ask = ++asks,
                                     .seen = 1000,
                                     .mapId = figuresMap,
                                     .edits = {coopFigureMove(Horse, {0, 1500})}}),
                 now);
    return !dwe::app::test::messagesOf<coop::WorldChange>(step().out, id).empty();
  }
};

using Ids = std::vector<coop::PlayerId>;

} // namespace

TEST_CASE("another player's ride puts its body on the figure in the host's game") {
  RiderSession session;
  session.tell(1, RiderSession::riderState(1));
  session.step();
  session.field.tick(1.0F / 60.0F);
  CHECK(session.riders() == Ids{1});
  const auto body = session.field.actors().guests().player(1);
  REQUIRE(body);
  CHECK(body->position == glm::vec3{HorseHome.x, SeatHeight, HorseHome.y});
}

TEST_CASE("two players who get on one figure at once: the first sits, the second is put back") {
  RiderSession session;
  session.tell(1, RiderSession::riderState(1));
  session.insist(2);
  CHECK(session.riders() == Ids{1});
  CHECK_FALSE(session.corrected.contains(1));
  REQUIRE(session.corrected.contains(2));
  CHECK(session.corrected.at(2).x == RightOfIt.x);
  CHECK(session.corrected.at(2).z == RightOfIt.y);
  // Nor does a move it asked for up there reach the figure.
  CHECK_FALSE(session.pushes(2, "room"));

  session.stand(1, LeftOfIt);
  session.tell(2, RiderSession::riderState(2));
  session.step();
  CHECK(session.riders() == Ids{2});
}

TEST_CASE("the host and a guest who get on at once: the host sits") {
  RiderSession session;
  session.tell(1, RiderSession::riderState(1));
  REQUIRE(session.ride().mount(Horse));
  session.step();
  CHECK(session.riders().empty());
  CHECK(session.ride().riding());
  CHECK_FALSE(session.pushes(1, "room"));
  session.insist(1);
  CHECK(session.corrected.contains(1));
  CHECK(session.riders().empty());
}

TEST_CASE("a seat is free again once its rider is no longer on it") {
  RiderSession session;
  session.tell(1, RiderSession::riderState(1));
  session.step();
  REQUIRE_FALSE(session.ride().mount(Horse));
  SUBCASE("he got off, by himself or for a battle or his partner's needs") {
    session.stand(1, LeftOfIt);
  }
  SUBCASE("he went to another map") {
    session.stand(1, {0, 0}, "cave");
  }
  SUBCASE("he is in a scene of his own") {
    coop::PlayerState away = stateOf(1, 0, 0, 0, 0);
    away.away = true;
    session.tell(1, away);
  }
  SUBCASE("he left the session") {
    session.host.leave(1);
    session.field.actors().guests().remove(1);
  }
  session.step();
  CHECK(session.riders().empty());
  CHECK(session.ride().mount(Horse));
}

TEST_CASE("a player who joins while somebody rides finds the seat taken") {
  RiderSession session;
  session.tell(1, RiderSession::riderState(1));
  session.step();
  REQUIRE(session.host.join("Late", "patamon", session.now) == coop::PlayerId{3});
  REQUIRE(session.field.actors().guests().add(3, {.position = {0.0F, 0.0F, 500.0F}, .yaw = 0.0F}));
  session.step();
  const auto snapshot = dwe::app::makeCoopSnapshot(session.field, "room", 1, 0);
  REQUIRE(snapshot);
  CHECK(snapshot->riders == std::vector<coop::FigureSeat>{{.player = 1, .figure = Horse}});
  session.insist(3);
  CHECK(session.riders() == Ids{1});
  CHECK(session.corrected.contains(3));
}

TEST_CASE("a figure somebody rides moves for its rider alone") {
  RiderSession session;
  std::string figuresMap = "room";
  SUBCASE("on the host's map") {}
  SUBCASE("on a map the host is not on") {
    figuresMap = "cave";
    session.stand(1, LeftOfIt, "cave");
    session.stand(2, RightOfIt, "cave");
  }
  session.tell(1, RiderSession::riderState(1, figuresMap));
  session.step();
  CHECK_FALSE(session.pushes(2, figuresMap));
  CHECK(session.pushes(1, figuresMap));
}

TEST_CASE("a figure ridden by day is taken by night") {
  RiderSession session;
  session.enter("cave_night");
  session.stand(1, LeftOfIt, "cave");
  session.stand(2, RightOfIt, "cave_night");
  session.tell(1, RiderSession::riderState(1, "cave"));
  session.step();
  CHECK(session.riders() == Ids{1});
  CHECK_FALSE(session.field.stage().riders().all().front().entity);
  CHECK_FALSE(session.ride().mount(Horse));
  CHECK_FALSE(session.pushes(2, "cave"));
  session.insist(2, "cave_night");
  CHECK(session.corrected.contains(2));
  CHECK(session.riders() == Ids{1});
}

TEST_CASE("a figure number nobody knows seats nobody") {
  RiderSession session;
  coop::PlayerState state = RiderSession::riderState(1);
  state.riding = Horse + 1;
  session.tell(1, state);
  session.step();
  CHECK(session.riders().empty());
  const auto snapshot = dwe::app::makeCoopSnapshot(session.field, "room", 1, 0);
  REQUIRE(snapshot);
  CHECK(snapshot->riders.empty());
  CHECK(session.ride().mount(Horse));
}

TEST_CASE("the host's word of who rides: its own player too, and nobody who is away") {
  RiderSession session;
  session.tell(1, RiderSession::riderState(1));
  session.step();
  const std::vector<coop::PlayerId> away{1};
  const auto hidden = dwe::app::makeCoopSnapshot(session.field, "room", 1, 0, away);
  REQUIRE(hidden);
  CHECK(hidden->riders.empty());
  session.stand(1, LeftOfIt);
  session.step();
  REQUIRE(session.ride().mount(Horse));
  const auto own = dwe::app::makeCoopSnapshot(session.field, "room", 2, 0);
  REQUIRE(own);
  CHECK(own->riders ==
        std::vector<coop::FigureSeat>{{.player = coop::HostPlayerId, .figure = Horse}});
}

TEST_CASE("a rider's partner waits where he got on, however far the figure is") {
  RiderSession session;
  REQUIRE(session.field.actors().guests().addPartner(1, "models/guest_partner", 120.0F));
  // Farther than a held partner is drawn from a player on foot.
  constexpr std::int32_t Waiting = 1500;
  for (int count = 0; count < 8; ++count) {
    coop::PlayerState state = RiderSession::riderState(1);
    state.partner = coop::HeldPartner{.x = 0, .y = 0, .z = Waiting, .yaw = 0};
    session.tell(1, state);
    session.step();
  }
  const auto partner = session.field.actors().guests().partner(1);
  REQUIRE(partner);
  CHECK(partner->position.z == doctest::Approx(static_cast<float>(Waiting)));
}

TEST_CASE("a guest tells the figure it rides and the clip it sits with") {
  PlacedGuest game;
  game.field.enterMapAt(horseMap("room"), {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F});
  REQUIRE(game.field.stage().ride().mount(Horse));
  const auto riding = game.guest.report(game.field, false, 3, false);
  REQUIRE(riding);
  CHECK(riding->riding == Horse);
  CHECK(riding->y == SeatHeight);
  REQUIRE(riding->action);
  CHECK(riding->action->clip == RidingClip);
  REQUIRE(game.field.stage().ride().dismount());
  const auto afoot = game.guest.report(game.field, false, 6, false);
  REQUIRE(afoot);
  CHECK_FALSE(afoot->riding);
  CHECK_FALSE(afoot->action);
}
