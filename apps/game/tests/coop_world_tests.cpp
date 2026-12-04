// The co-op game's shared world on each side (#353 authority, #354 transforms, #355 lifecycle,
// #356 maps, #358 smoothing), against bare fields: the host's field with the guests' bodies, a
// guest's field with its own player.

#include <dwe/game/coop/battle.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/scene/world.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/world/CoopWorld.hpp"
#include "death/death/DeathScene.hpp"
#include "packages/game/field/tests/fixture.hpp"

using namespace dwe::app;
namespace coop = dwe::game::coop;
using dwe::game::field::Field;
using dwe::game::field::testing::originalRules;
using dwe::game::field::testing::roomMap;
using dwe::net::Millis;

namespace {

dwe::assets::SpawnPoint at(float x, float z) {
  return {.position = {x, 0.0F, z}, .yaw = 0.0F};
}

coop::PlayerState stateOf(coop::PlayerId id, std::uint32_t sequence, std::uint16_t epoch,
                          std::int32_t x, std::int32_t z, std::string map = "room") {
  return {.player = id,
          .sequence = sequence,
          .epoch = epoch,
          .mapId = std::move(map),
          .x = x,
          .y = 0,
          .z = z,
          .yaw = 0,
          .motion = coop::Motion::Run};
}

template <typename T>
std::vector<T> messagesOf(const std::vector<CoopOutgoing>& out, coop::PlayerId to) {
  std::vector<T> found;
  for (const CoopOutgoing& message : out) {
    if (message.to == to) {
      if (const auto* typed = std::get_if<T>(&message.message)) {
        found.push_back(*typed);
      }
    }
  }
  return found;
}

// A host on "room" with guest 1 in its field, joined and placed (its first correction taken).
struct HostSession {
  dwe::scene::World world;
  Field field{world, originalRules()};
  CoopHostWorld host{"Host", "agumon"};
  std::uint32_t serial = 1;
  coop::PlayerCorrection placed;

  HostSession() {
    field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
    REQUIRE(host.join("Guest", "gabumon", Millis{0}) == coop::GuestPlayerId);
    REQUIRE(field.addPlayer(coop::GuestPlayerId, at(500.0F, 0.0F)));
    const auto out = host.tick(field, serial, std::nullopt, Millis{0});
    const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
    REQUIRE(corrections.size() == 1);
    placed = corrections.front();
  }
};

} // namespace

TEST_CASE("a joining guest is placed at the host's free spot and told who is in the session") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopHostWorld host{"Host", "agumon"};
  REQUIRE(host.join("Guest", "gabumon", Millis{0}) == coop::GuestPlayerId);
  REQUIRE(field.addPlayer(coop::GuestPlayerId, at(500.0F, 0.0F)));

  const auto out = host.tick(field, 1, std::nullopt, Millis{0});
  const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
  REQUIRE(corrections.size() == 1);
  CHECK(corrections.front().mapId == "room");
  CHECK(corrections.front().x == 500);
  CHECK(corrections.front().epoch == 1);
  const auto rosters = messagesOf<coop::Roster>(out, coop::GuestPlayerId);
  REQUIRE(rosters.size() == 1);
  REQUIRE(rosters.front().players.size() == 2);
  CHECK(rosters.front().players[1].partnerSpecies == "gabumon");
  // Nothing new, nothing sent.
  CHECK(host.tick(field, 1, std::nullopt, Millis{16}).empty());
  CHECK(host.authority().playersOn("room") ==
        std::vector<coop::PlayerId>{coop::HostPlayerId, coop::GuestPlayerId});
}

TEST_CASE("the host drives the guest's body from its valid states, smoothed and never stale") {
  HostSession session;
  // The guest runs along x from where it was put, a state every 50 ms.
  for (std::uint32_t i = 1; i <= 10; ++i) {
    session.host.receive(coop::GuestPlayerId,
                         stateOf(coop::GuestPlayerId, i * 3, 1, 500 + static_cast<int>(i * 50), 0),
                         Millis{i * 50});
  }
  // A late state and one from another map change nothing.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, -900, 0),
                       Millis{520});
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 33, 1, 1100, 0, "other"),
                       Millis{530});
  // The authority holds the newest valid state; the drawn body runs a little behind it (#358).
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->x == 1000);
  (void)session.host.tick(session.field, session.serial, std::nullopt, Millis{525});
  session.field.tick(1.0F / 60.0F);
  const float drawn = session.field.player(coop::GuestPlayerId)->position.x;
  CHECK(drawn == doctest::Approx(925.0F).epsilon(0.01));
  CHECK(session.field.player(coop::GuestPlayerId)->motion == dwe::scene::Motion::Run);
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->x == 1000);
  // Starved of states (a loss), it runs on a short way past the newest one and holds there.
  (void)session.host.tick(session.field, session.serial, std::nullopt, Millis{5000});
  session.field.tick(1.0F / 60.0F);
  const float held = session.field.player(coop::GuestPlayerId)->position.x;
  CHECK(held >= 1000.0F);
  CHECK(held <= 1100.0F);
  (void)session.host.tick(session.field, session.serial, std::nullopt, Millis{9000});
  session.field.tick(1.0F / 60.0F);
  CHECK(session.field.player(coop::GuestPlayerId)->position.x == doctest::Approx(held));
  // States again: the newest arrives where the guest is.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 33, 1, 1050, 0),
                       Millis{9050});
  (void)session.host.tick(session.field, session.serial, std::nullopt, Millis{20000});
  session.field.tick(1.0F / 60.0F);
  CHECK(session.field.player(coop::GuestPlayerId)->position.x >= 1050.0F);
}

TEST_CASE("a guest in a scene of its own or on another map is not drawn by the others") {
  HostSession session;
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 500, 0), Millis{50});
  CHECK(session.host.away("room").empty());
  coop::PlayerState away = stateOf(coop::GuestPlayerId, 6, 1, 0, 0);
  away.away = true;
  session.host.receive(coop::GuestPlayerId, away, Millis{100});
  CHECK(session.host.away("room") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  // Its pose is not taken while it is away.
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->x == 500);
  // A late state does not bring it back.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 5, 1, 500, 0),
                       Millis{110});
  CHECK_FALSE(session.host.away("room").empty());
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 520, 0),
                       Millis{150});
  CHECK(session.host.away("room").empty());
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 12, 1, 0, 0, "wake"),
                       Millis{200});
  CHECK(session.host.away("room") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  session.host.leave(coop::GuestPlayerId);
  CHECK(session.host.away("room").empty());
}

TEST_CASE("a guest in a scene of its own reports only that, without a pose") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, true, 6, true);
  REQUIRE(state);
  CHECK(state->away);
  CHECK(state->mapId == "room");
  CHECK_FALSE(state->partner);
  CHECK_FALSE(guest.report(field, true, 6, false));
}

TEST_CASE("a guest that keeps sending impossible states is put back on both sides") {
  HostSession session;
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  // Thousands of units in a few ticks: refused, three in a row.
  for (std::uint32_t i = 2; i <= 4; ++i) {
    session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, i * 3, 1, 9000, 0),
                         Millis{i * 50});
  }
  const auto out = session.host.tick(session.field, session.serial, std::nullopt, Millis{200});
  const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
  REQUIRE(corrections.size() == 1);
  CHECK(corrections.front().x == 550);
  CHECK(corrections.front().epoch == 2);
  session.field.tick(1.0F / 60.0F);
  CHECK(session.field.player(coop::GuestPlayerId)->position.x == doctest::Approx(550.0F));
  // States from before the correction are dropped from now on.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 15, 1, 560, 0),
                       Millis{250});
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->x == 550);
}

TEST_CASE("a map change of the host takes every guest along, with the host's arrival") {
  HostSession session;
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  session.field.enterMapAt(roomMap("next"), at(-300.0F, 0.0F));
  const auto out = session.host.tick(session.field, session.serial + 1, 2, Millis{100});
  const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
  REQUIRE(corrections.size() == 1);
  CHECK(corrections.front().mapId == "next");
  CHECK(corrections.front().exit == 2);
  CHECK(corrections.front().epoch == 2);
  const auto body = session.field.player(coop::GuestPlayerId);
  CHECK(corrections.front().x == static_cast<std::int32_t>(std::lround(body->position.x)));
  // The guest still on the old map: its states are refused, never applied to the new one (#356).
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 600, 0),
                       Millis{150});
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 2, 600, 0, "room"),
                       Millis{160});
  (void)session.host.tick(session.field, session.serial + 1, 2, Millis{200});
  CHECK(session.field.player(coop::GuestPlayerId)->position == body->position);
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->mapId == "next");
  CHECK(session.host.authority().playersOn("room").empty());
}

TEST_CASE("a guest that leaves goes from the session; the next one joins clean") {
  HostSession session;
  session.host.leave(coop::GuestPlayerId);
  CHECK(session.field.removePlayer(coop::GuestPlayerId));
  CHECK(session.host.authority().find(coop::GuestPlayerId) == nullptr);
  CHECK(session.host.authority().size() == 1);
  // Its states are nobody's now.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  CHECK(session.host.authority().find(coop::GuestPlayerId) == nullptr);
  CHECK(session.host.tick(session.field, session.serial, std::nullopt, Millis{60}).empty());
  // It comes back: the same id, a new record, placed again.
  REQUIRE(session.host.join("Guest", "gabumon", Millis{100}) == coop::GuestPlayerId);
  REQUIRE(session.field.addPlayer(coop::GuestPlayerId, at(500.0F, 0.0F)));
  const auto out = session.host.tick(session.field, session.serial, std::nullopt, Millis{120});
  CHECK(messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId).size() == 1);
  CHECK(messagesOf<coop::Roster>(out, coop::GuestPlayerId).size() == 1);
  CHECK(session.host.authority().size() == 2);
}

TEST_CASE("three guests are each placed, driven and listed by their own id") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopHostWorld host{"Host", ""};
  for (coop::PlayerId id = 1; id < coop::MaxPlayers; ++id) {
    REQUIRE(host.join("Guest", "", Millis{0}) == id);
    REQUIRE(field.addPlayer(id, at(600.0F * static_cast<float>(id), 0.0F)));
  }
  CHECK_FALSE(host.join("Fifth", "", Millis{0}));
  const auto out = host.tick(field, 1, std::nullopt, Millis{0});
  for (coop::PlayerId id = 1; id < coop::MaxPlayers; ++id) {
    const auto corrections = messagesOf<coop::PlayerCorrection>(out, id);
    REQUIRE(corrections.size() == 1);
    CHECK(corrections.front().player == id);
    CHECK(corrections.front().x == 600 * id);
    const auto rosters = messagesOf<coop::Roster>(out, id);
    REQUIRE(rosters.size() == 1);
    CHECK(rosters.front().players.size() == 4);
  }
  // Each one's states move its own body only; one guest cannot write another's.
  for (coop::PlayerId id = 1; id < coop::MaxPlayers; ++id) {
    host.receive(id, stateOf(id, 3, 1, (600 * id) + 40, 100), Millis{50});
  }
  host.receive(1, stateOf(2, 6, 1, 0, 0), Millis{60});
  (void)host.tick(field, 1, std::nullopt, Millis{5000});
  field.tick(1.0F / 60.0F);
  for (coop::PlayerId id = 1; id < coop::MaxPlayers; ++id) {
    CHECK(field.player(id)->position.x == doctest::Approx((600.0F * id) + 40.0F));
    CHECK(field.player(id)->position.z == doctest::Approx(100.0F));
  }
}

TEST_CASE("a guest follows the host's corrections and reports with their epoch") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  // Nothing to report before the host placed it.
  CHECK_FALSE(guest.report(field, false, 3));

  // Same map: a place at once, then the reports carry epoch 1.
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 400,
                                       .y = 0,
                                       .z = -200,
                                       .yaw = 0});
  // Another player's correction is not this guest's.
  guest.receive(coop::PlayerCorrection{.player = 2,
                                       .epoch = 9,
                                       .mapId = "far",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  const auto place = guest.apply(field, false);
  REQUIRE(place);
  CHECK(place->map == "room");
  CHECK(place->at.position == glm::vec3{400.0F, 0.0F, -200.0F});
  field.placeAt(field.playerEntity(), place->at.position, place->at.yaw);
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 6);
  REQUIRE(state);
  CHECK(state->epoch == 1);
  CHECK(state->x == 400);
  CHECK(state->mapId == "room");
  CHECK_FALSE(guest.report(field, false, 7));

  // Another map: a map change there, no reports on the way or from the old map (#356).
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 2,
                                       .mapId = "next",
                                       .exit = 1,
                                       .x = 100,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  // The zone notice comes first, and the move waits for its lead.
  for (std::uint32_t tick = 0; tick < CoopZoneLeadTicks; ++tick) {
    REQUIRE_FALSE(guest.apply(field, false));
    CHECK(guest.leadingToZone());
    CHECK_FALSE(guest.report(field, false, 9));
  }
  const auto zone = guest.takeZoneChange();
  REQUIRE(zone);
  CHECK(zone->map == "next");
  CHECK(zone->epoch == 2);
  CHECK_FALSE(guest.takeZoneChange());
  const auto change = guest.apply(field, false);
  REQUIRE(change);
  CHECK_FALSE(guest.leadingToZone());
  CHECK(change->map == "next");
  CHECK(change->exit == 1);
  CHECK_FALSE(guest.report(field, false, 9));
  CHECK_FALSE(guest.apply(field, true));
  CHECK_FALSE(guest.report(field, true, 12));
  field.enterMapAt(roomMap("next"), change->at);
  CHECK_FALSE(guest.apply(field, false));
  const auto arrived = guest.report(field, false, 15);
  REQUIRE(arrived);
  CHECK(arrived->mapId == "next");
  CHECK(arrived->epoch == 2);
}

TEST_CASE("a guest that asked «Go to» lands beside the other player, not on it (#450)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  const auto correction = [](std::uint16_t epoch, std::string map) {
    return coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                  .epoch = epoch,
                                  .mapId = std::move(map),
                                  .exit = std::nullopt,
                                  .x = 400,
                                  .y = 0,
                                  .z = -200,
                                  .yaw = 0};
  };
  guest.receive(correction(1, "room"));
  const auto first = guest.apply(field, false);
  REQUIRE(first);
  CHECK_FALSE(first->beside);
  field.placeAt(field.playerEntity(), first->at.position, first->at.yaw);
  CHECK_FALSE(guest.apply(field, false));

  // Asked for a player on "next": the host's correction there is that player's spot.
  guest.askedToGo("next");
  guest.receive(correction(2, "next"));
  for (std::uint32_t tick = 0; tick < CoopZoneLeadTicks; ++tick) {
    REQUIRE_FALSE(guest.apply(field, false));
  }
  const auto change = guest.apply(field, false);
  REQUIRE(change);
  CHECK(change->map == "next");
  CHECK(change->beside);
  field.enterMapAt(roomMap("next"), change->at);
  const dwe::assets::SpawnPoint spot = field.spotBeside(change->at);
  field.placePlayerWithPartner(spot);
  CHECK(glm::distance(field.player().position, change->at.position) >
        field.rules().player.radius * 2.0F);
  // Arrived beside it: no move back onto that player's spot, and the reports carry the epoch.
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 6);
  REQUIRE(state);
  CHECK(state->epoch == 2);
  CHECK(std::abs(static_cast<float>(state->x) - spot.position.x) <= 1.0F);

  // A correction to another map than the one asked for is a plain one.
  guest.askedToGo("far");
  guest.receive(correction(3, "next"));
  const auto plain = guest.apply(field, false);
  REQUIRE(plain);
  CHECK_FALSE(plain->beside);
}

TEST_CASE("a room the host's warp reset is loaded again by the guest, not kept as it was") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  const auto correction = [](std::uint16_t epoch, std::optional<std::int32_t> exit,
                             std::int32_t x) {
    return coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                  .epoch = epoch,
                                  .mapId = "room",
                                  .exit = exit,
                                  .x = x,
                                  .y = 0,
                                  .z = 0,
                                  .yaw = 0};
  };
  // Joining on the map it already shows: a place, no load.
  guest.receive(correction(1, 0, 300));
  const auto joined = guest.apply(field, false);
  REQUIRE(joined);
  CHECK_FALSE(joined->reload);
  field.placeAt(field.playerEntity(), joined->at.position, joined->at.yaw);
  CHECK_FALSE(guest.apply(field, false));

  // The host's script warps it back onto the same map (a room reset): this game loads it too.
  guest.receive(correction(2, 0, 100));
  const auto reset = guest.apply(field, false);
  REQUIRE(reset);
  CHECK(reset->reload);
  CHECK(reset->map == "room");
  CHECK_FALSE(guest.report(field, false, 3));
  CHECK_FALSE(guest.apply(field, true));
  field.enterMapAt(roomMap("room"), reset->at);
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 6);
  REQUIRE(state);
  CHECK(state->epoch == 2);

  // A correction of refused states (no exit) only puts the player back.
  guest.receive(correction(3, std::nullopt, 400));
  const auto back = guest.apply(field, false);
  REQUIRE(back);
  CHECK_FALSE(back->reload);
  // A room reset is no change of zone.
  CHECK_FALSE(guest.takeZoneChange());
}

TEST_CASE("only the host's lead to another map tells the guest the zone changed (#356)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  const auto correction = [](std::uint16_t epoch, std::string map,
                             std::optional<std::int32_t> exit) {
    return coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                  .epoch = epoch,
                                  .mapId = std::move(map),
                                  .exit = exit,
                                  .x = 0,
                                  .y = 0,
                                  .z = 0,
                                  .yaw = 0};
  };
  // Joining on another map than the one it shows: no notice, no wait.
  guest.receive(correction(1, "room2", 0));
  REQUIRE(guest.apply(field, false));
  CHECK_FALSE(guest.takeZoneChange());
  field.enterMapAt(roomMap("room2"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));

  // The guest's own story warp took it elsewhere: the host brings it back to the group's map
  // without a notice.
  field.enterMapAt(roomMap("elsewhere"), at(0.0F, 0.0F));
  guest.receive(correction(2, "room2", std::nullopt));
  REQUIRE(guest.apply(field, false));
  CHECK_FALSE(guest.takeZoneChange());
  CHECK_FALSE(guest.leadingToZone());
  field.enterMapAt(roomMap("room2"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));

  // The host leads on while the guest's own map change runs: the lead waits for it, then counts.
  guest.receive(correction(3, "room3", 1));
  CHECK_FALSE(guest.apply(field, true));
  CHECK_FALSE(guest.takeZoneChange());
  for (std::uint32_t tick = 0; tick < CoopZoneLeadTicks; ++tick) {
    REQUIRE_FALSE(guest.apply(field, false));
  }
  REQUIRE(guest.takeZoneChange());
  // A newer lead during the wait neither restarts it nor tells the change twice.
  guest.receive(correction(4, "room4", 2));
  const auto move = guest.apply(field, false);
  REQUIRE(move);
  CHECK(move->map == "room4");
  CHECK_FALSE(guest.takeZoneChange());
  field.enterMapAt(roomMap("room4"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));

  // The host comes back during the lead: this game loads the map again as the host did, and the
  // next lead counts from the start.
  guest.receive(correction(5, "room5", 0));
  CHECK_FALSE(guest.apply(field, false));
  REQUIRE(guest.takeZoneChange());
  guest.receive(correction(6, "room4", 0));
  const auto again = guest.apply(field, false);
  REQUIRE(again);
  CHECK(again->reload);
  CHECK_FALSE(guest.leadingToZone());
  field.enterMapAt(roomMap("room4"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));
  guest.receive(correction(7, "room6", 0));
  CHECK_FALSE(guest.apply(field, false));
  CHECK(guest.takeZoneChange());
}

TEST_CASE("a guest keeps the newest roster and knows who is in the session") {
  CoopGuestWorld guest{coop::GuestPlayerId};
  CHECK(guest.session().inSession(coop::HostPlayerId));
  guest.receive(coop::Roster{
      .revision = 3,
      .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}},
                  {.id = 1, .name = "Me", .partnerSpecies = "gabumon", .mapId = {}},
                  {.id = 2, .name = "Other", .partnerSpecies = "patamon", .mapId = {}}}});
  CHECK(guest.session().inSession(2));
  CHECK(guest.session().partnerOf(2) == "patamon");
  // An older roster arriving late changes nothing; a newer one drops the player that left.
  guest.receive(coop::Roster{
      .revision = 2,
      .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}}}});
  CHECK(guest.session().inSession(2));
  guest.receive(
      coop::Roster{.revision = 4,
                   .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}},
                               {.id = 1, .name = "Me", .partnerSpecies = "gabumon", .mapId = {}}}});
  CHECK_FALSE(guest.session().inSession(2));
  CHECK(guest.session().partnerOf(2).empty());
}

TEST_CASE("a guest keeps another guest's bodies that left while its partner still fights (#352)") {
  CoopGuestWorld guest{3};
  coop::BattleMirror mirror{3};
  mirror.receive(coop::BattleBegin{.battle = 5,
                                   .starter = 2,
                                   .ask = 9,
                                   .mapId = "forest",
                                   .enemyNpcs = {1},
                                   .species = {"patamon", "foe", "agumon", "gabumon"},
                                   .fixedFight = false,
                                   .allies = {coop::HostPlayerId, 3},
                                   .folder = false});
  CHECK(mirror.fighting() == std::vector<coop::PlayerId>{2, coop::HostPlayerId, 3});
  // Player 2 started the battle and left: the host's roster drops it, its partner fights on.
  guest.receive(
      coop::Roster{.revision = 1,
                   .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}},
                               {.id = 1, .name = "Other", .partnerSpecies = "elecmon", .mapId = {}},
                               {.id = 3, .name = "Me", .partnerSpecies = "gabumon", .mapId = {}}}});
  CHECK_FALSE(guest.session().inSession(2));
  CHECK(guest.session().keepsBodies(2, mirror.fighting()));
  CHECK(guest.session().keepsBodies(1, mirror.fighting()));
  // Once the battle ends nothing holds them.
  mirror.receive(coop::BattleEnd{.battle = 5,
                                 .outcome = coop::BattleOutcome::Victory,
                                 .leftMap = {},
                                 .bits = 0,
                                 .spoils = std::nullopt});
  CHECK(mirror.fighting().empty());
  CHECK_FALSE(guest.session().keepsBodies(2, mirror.fighting()));
}

TEST_CASE("shared battles see a player here only on this map and not between maps (#351)") {
  HostSession session;
  // The host: its authority puts the guest on the host's map.
  const auto here = session.host.authority().playersOn(session.field.mapId());
  CHECK(coopPlayerHere(session.field, here, coop::GuestPlayerId));
  CHECK(coopPlayerHere(session.field, here, coop::HostPlayerId));
  CHECK_FALSE(coopPlayerHere(session.field, here, 2));
  // A list for another map, or a field on its way to one, has nobody here.
  CHECK_FALSE(coopPlayerHere(session.field, session.host.authority().playersOn("next"),
                             coop::GuestPlayerId));
  session.field.startScriptedMapChange(
      {.map = "next", .exit = 0, .trigger = 0, .arrivalSection = std::nullopt}, true);
  CHECK_FALSE(coopPlayerHere(session.field, here, coop::GuestPlayerId));
}

TEST_CASE("a guest that walks to another map under a battle is no longer here for it, though the "
          "authority keeps its pose until it is put back") {
  HostSession session;
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 500, 0), Millis{50});
  CHECK(coopPlayerHere(session.field, session.host.playersOn("room"), coop::GuestPlayerId));
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 0, 0, "next"),
                       Millis{100});
  CHECK(std::ranges::contains(session.host.authority().playersOn("room"), coop::GuestPlayerId));
  CHECK_FALSE(coopPlayerHere(session.field, session.host.playersOn("room"), coop::GuestPlayerId));
  CHECK(coopPlayerHere(session.field, session.host.playersOn("room"), coop::HostPlayerId));
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 520, 0),
                       Millis{150});
  CHECK(coopPlayerHere(session.field, session.host.playersOn("room"), coop::GuestPlayerId));
}

TEST_CASE(
    "a guest's partner dies and is reborn on its wake map, then follows the host and fights") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK_FALSE(guest.apply(field, false));
  coop::BattleMirror mirror{coop::GuestPlayerId};
  coop::BattleReferee referee;
  referee.guestJoined(coop::GuestPlayerId);
  const std::array<coop::PlayerId, 1> here{coop::GuestPlayerId};
  const coop::BattleFighterProfile fighter{};
  const coop::BattleAsk ask = mirror.ask("room", {0}, false, false, fighter);
  const auto judged = [&] {
    return referee.judge(
        ask,
        {.map = "room", .guestHere = true, .battling = false, .held = referee.partnerDying(here)});
  };

  // The death's scene takes the guest to its own wake map; the host sends it back to the group's.
  bool held = dwe::app::deathHoldsWakeMap(false, true, true);
  referee.receive(coop::GuestPlayerId, *mirror.offer(false, fighter, true));
  field.enterMapAt(roomMap("wake"), at(0.0F, 0.0F));
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 2,
                                       .mapId = "room",
                                       .exit = 1,
                                       .x = 100,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK(referee.partnerDying(here));
  CHECK_FALSE(judged().starts());
  // The scene, then the egg box and the rebirth the story's script plays: the guest stays.
  for (const bool scene : {true, true, false, false}) {
    held = dwe::app::deathHoldsWakeMap(held, scene, true);
    REQUIRE(held);
    CHECK_FALSE(guest.apply(field, held));
    CHECK_FALSE(guest.report(field, held, 30));
    CHECK(field.mapId() == "wake");
  }

  // Reborn and the script over: it follows the host, its offer no longer holds the battles.
  held = dwe::app::deathHoldsWakeMap(held, false, false);
  CHECK_FALSE(held);
  referee.receive(coop::GuestPlayerId, *mirror.offer(true, fighter, false));
  CHECK_FALSE(referee.partnerDying(here));
  const auto back = guest.apply(field, held);
  REQUIRE(back);
  CHECK(back->map == "room");
  field.enterMapAt(roomMap("room"), back->at);
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 33);
  REQUIRE(state);
  CHECK(state->epoch == 2);
  CHECK(judged().starts());
}

TEST_CASE("a guest reports what its own scenes play on its player and partner (#456)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK_FALSE(guest.apply(field, false));
  // The partner eats (a scene's clip), the player holds a rod.
  const CoopSceneClips eating{.player = dwe::game::field::PlayedClip{.clip = 0x21, .starts = 2},
                              .partner = dwe::game::field::PlayedClip{.clip = 0x0B, .starts = 5}};
  const auto state = guest.report(field, false, 6, false, eating);
  REQUIRE(state);
  REQUIRE(state->action);
  CHECK(*state->action == coop::ActionClip{.clip = 0x21, .starts = 2});
  REQUIRE(state->partner);
  REQUIRE(state->partner->action);
  CHECK(*state->partner->action == coop::ActionClip{.clip = 0x0B, .starts = 5});
  // Without a scene's clip, none.
  const auto idle = guest.report(field, false, 12);
  REQUIRE(idle);
  CHECK_FALSE(idle->action);
  CHECK_FALSE(idle->partner->action);
}

TEST_CASE("the host's snapshot carries its own scenes' clips, a script's first (#456)") {
  HostSession session;
  const CoopSceneClips praised{.player = std::nullopt,
                               .partner = dwe::game::field::PlayedClip{.clip = 0x13, .starts = 1}};
  auto snapshot = makeCoopSnapshot(session.field, "room", 1, 0, {}, praised);
  REQUIRE(snapshot);
  const auto partner =
      std::ranges::find(snapshot->entities, std::uint16_t{2}, &coop::EntityState::networkId);
  REQUIRE(partner != snapshot->entities.end());
  CHECK(partner->action == coop::ActionClip{.clip = 0x13, .starts = 1});
  CHECK_FALSE(snapshot->entities.front().action);
  CHECK(coopActionOf(dwe::game::field::PlayedClip{.clip = 4, .starts = 1},
                     dwe::game::field::PlayedClip{.clip = 0x13, .starts = 1}) ==
        coop::ActionClip{.clip = 4, .starts = 1});
}

TEST_CASE(
    "in free roam the host's map change takes nobody, and a guest's own map is taken (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  CHECK(session.host.bodyWanted(coop::GuestPlayerId, "room"));
  session.field.enterMapAt(roomMap("next"), at(-300.0F, 0.0F));
  const auto out = session.host.tick(session.field, session.serial + 1, 2, Millis{100});
  CHECK(messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId).empty());
  CHECK_FALSE(session.host.bodyWanted(coop::GuestPlayerId, "next"));
  // The guest walks on where it was, then through an exit of its own.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 600, 0),
                       Millis{150});
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 0, 0, "cave"),
                       Millis{200});
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->mapId == "cave");
  CHECK(session.host.playersOn("cave") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  CHECK(session.host.away("next") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  // Coming to the host's map, it has a body there again, and is driven, not put back.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 12, 1, -200, 0, "next"),
                       Millis{250});
  CHECK(session.host.bodyWanted(coop::GuestPlayerId, "next"));
  const auto back = session.host.tick(session.field, session.serial + 1, 2, Millis{400});
  CHECK(messagesOf<coop::PlayerCorrection>(back, coop::GuestPlayerId).empty());
  const auto roster = messagesOf<coop::Roster>(back, coop::GuestPlayerId);
  REQUIRE_FALSE(roster.empty());
  CHECK(roster.back().players.back().mapId == "next");
}

TEST_CASE("in free roam a room reset still puts the guests on that map back at the host (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  session.field.enterMapAt(roomMap("room"), at(-300.0F, 0.0F));
  const auto reset = session.host.tick(session.field, session.serial + 1, 2, Millis{100});
  const auto corrections = messagesOf<coop::PlayerCorrection>(reset, coop::GuestPlayerId);
  REQUIRE(corrections.size() == 1);
  CHECK(corrections.front().mapId == "room");
  CHECK(corrections.front().exit == 2);

  HostSession elsewhere;
  elsewhere.host.setRoam(coop::CoopRoam::Free);
  elsewhere.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 0, 0, "cave"),
                         Millis{50});
  elsewhere.field.enterMapAt(roomMap("room"), at(-300.0F, 0.0F));
  const auto out = elsewhere.host.tick(elsewhere.field, elsewhere.serial + 1, 2, Millis{100});
  CHECK(messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId).empty());
}

TEST_CASE("in free roam two guests on a map the host is not on are told of each other (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  constexpr coop::PlayerId Second = 2;
  REQUIRE(session.host.join("Other", "patamon", Millis{0}) == Second);
  REQUIRE(session.field.addPlayer(Second, at(-500.0F, 0.0F)));
  const auto placed = session.host.tick(session.field, session.serial, std::nullopt, Millis{10});
  const auto second = messagesOf<coop::PlayerCorrection>(placed, Second);
  REQUIRE(second.size() == 1);
  const std::uint16_t secondEpoch = second.front().epoch;
  CHECK(session.host.mapPlayers(Millis{20}).empty());

  auto firstState = stateOf(coop::GuestPlayerId, 3, 1, 100, 0, "cave");
  session.host.receive(coop::GuestPlayerId, firstState, Millis{50});
  auto secondState = stateOf(Second, 3, secondEpoch, -100, 40, "cave");
  secondState.fighting = true;
  session.host.receive(Second, secondState, Millis{50});
  const auto relay = session.host.mapPlayers(Millis{60});
  const auto toFirst = messagesOf<coop::MapPlayers>(relay, coop::GuestPlayerId);
  REQUIRE(toFirst.size() == 1);
  CHECK(toFirst.front().mapId == "cave");
  REQUIRE(toFirst.front().players.size() == 1);
  CHECK(toFirst.front().players.front().player == Second);
  CHECK(toFirst.front().players.front().z == 40);
  const auto toSecond = messagesOf<coop::MapPlayers>(relay, Second);
  REQUIRE(toSecond.size() == 1);
  REQUIRE(toSecond.front().players.size() == 1);
  CHECK(toSecond.front().players.front().player == coop::GuestPlayerId);

  // The roster says who fights, for the island map's markers.
  const auto out = session.host.tick(session.field, session.serial, std::nullopt, Millis{100});
  const auto roster = messagesOf<coop::Roster>(out, coop::GuestPlayerId);
  REQUIRE_FALSE(roster.empty());
  const auto fighter = std::ranges::find(roster.back().players, Second, &coop::RosterEntry::id);
  REQUIRE(fighter != roster.back().players.end());
  CHECK(fighter->fighting);

  // The first walks to the host's map: both are told once that nobody is with them any more.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 0, 0, "room"),
                       Millis{150});
  const auto apart = session.host.mapPlayers(Millis{160});
  REQUIRE(messagesOf<coop::MapPlayers>(apart, coop::GuestPlayerId).size() == 1);
  CHECK(messagesOf<coop::MapPlayers>(apart, coop::GuestPlayerId).front().players.empty());
  REQUIRE(messagesOf<coop::MapPlayers>(apart, Second).size() == 1);
  CHECK(messagesOf<coop::MapPlayers>(apart, Second).front().players.empty());
  CHECK(session.host.mapPlayers(Millis{170}).empty());

  // Back together on the cave, then the second leaves the session: the first is alone again.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 100, 0, "cave"),
                       Millis{200});
  session.host.receive(Second, stateOf(Second, 6, secondEpoch, -100, 60, "cave"), Millis{200});
  CHECK(messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{210}), coop::GuestPlayerId)
            .front()
            .players.size() == 1);
  // A player whose link went quiet (its seat waits for it) is not shown frozen.
  const auto quiet = messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{1500}), Second);
  REQUIRE(quiet.size() == 1);
  CHECK(quiet.front().players.empty());
  session.host.receive(Second, stateOf(Second, 9, secondEpoch, -100, 80, "cave"), Millis{1600});
  CHECK(messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{1610}), coop::GuestPlayerId)
            .front()
            .players.size() == 1);
  session.host.leave(Second);
  const auto alone =
      messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{1620}), coop::GuestPlayerId);
  REQUIRE(alone.size() == 1);
  CHECK(alone.front().players.empty());

  // Together nothing is relayed.
  session.host.setRoam(coop::CoopRoam::Together);
  CHECK(session.host.mapPlayers(Millis{1630}).empty());
}

TEST_CASE("a guest that leads its map sends its NPCs while another player stands there (#450)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("cave"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  CHECK_FALSE(guest.leadNpcs(field, 3));
  const auto rosterWith = [](bool lead, std::string otherMap) {
    return coop::Roster{
        .revision = lead ? 7U : 6U,
        .players = {{.id = 0, .name = "Host", .partnerSpecies = {}, .mapId = "room"},
                    {.id = 1,
                     .name = "One",
                     .partnerSpecies = {},
                     .mapId = "cave",
                     .fighting = false,
                     .lead = lead},
                    {.id = 2, .name = "Two", .partnerSpecies = {}, .mapId = std::move(otherMap)}}};
  };
  guest.receive(rosterWith(false, "cave"));
  CHECK_FALSE(guest.session().leads("cave"));
  CHECK_FALSE(guest.leadNpcs(field, 3));
  guest.receive(rosterWith(true, "cave"));
  REQUIRE(guest.session().leads("cave"));
  const auto npcs = guest.leadNpcs(field, 3);
  REQUIRE(npcs);
  CHECK(npcs->mapId == "cave");
  CHECK(npcs->lead == coop::GuestPlayerId);
  CHECK(npcs->npcsWhole);
  CHECK_FALSE(guest.leadNpcs(field, 4));
  CHECK(guest.leadNpcs(field, 6)->tick == npcs->tick + 1);
  // Alone there: only now and then, for the host if it comes.
  guest.receive(coop::Roster{.revision = 8, .players = rosterWith(true, "plains").players});
  CHECK_FALSE(guest.leadNpcs(field, 9));
  CHECK(guest.leadNpcs(field, 30));
}

TEST_CASE("the host that comes to a map a guest led finds its NPCs where the lead's game had "
          "them, and the ones a battle took off stay off (#450)") {
  namespace field = dwe::game::field;
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 3, session.placed.epoch, 100, 0, "cave"),
                       Millis{50});
  static_cast<void>(session.host.mapPlayers(Millis{60}));
  REQUIRE(session.host.roamMaps().leadOf("cave") == coop::GuestPlayerId);
  const coop::EntityState moved{.networkId = coop::NpcNetworkBase + 1,
                                .owner = coop::HostPlayerId,
                                .role = coop::EntityRole::Npc,
                                .x = 1234,
                                .y = 0,
                                .z = -567,
                                .yaw = 16384,
                                .motion = coop::Motion::Walk};
  session.host.receive(coop::GuestPlayerId,
                       coop::LeadNpcs{.mapId = "cave",
                                      .lead = coop::GuestPlayerId,
                                      .tick = 1,
                                      .npcs = {moved},
                                      .npcsWhole = true},
                       Millis{70});
  session.host.receive(coop::GuestPlayerId, coop::NpcsGone{.mapId = "cave", .slots = {2}},
                       Millis{70});

  session.field.enterMapAt(roomMap("cave"), at(0.0F, 0.0F));
  std::vector<dwe::assets::MapNpc> records(3);
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    records[slot].typeId = 75;
    records[slot].scriptId = static_cast<std::int32_t>(slot) + 5;
    records[slot].position = {static_cast<std::int32_t>(slot) * 400, 0, 0};
  }
  field::FieldNpcs& npcs = session.field.npcs();
  npcs.enterMap(records);
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    REQUIRE(npcs.spawn(
        {.slot = slot, .species = 75, .autotalk = true, .model = "npc", .radius = 100.0F}));
  }
  static_cast<void>(session.host.tick(session.field, 2, std::nullopt, Millis{100}));
  const auto pose = [&npcs](std::size_t slot) -> std::optional<field::NpcPose> {
    const auto poses = npcs.poses();
    const auto found = std::ranges::find(poses, slot, &field::NpcPose::slot);
    return found != poses.end() ? std::optional{*found} : std::nullopt;
  };
  REQUIRE(pose(1));
  CHECK(pose(1)->position.x == doctest::Approx(1234.0F));
  CHECK(pose(1)->position.z == doctest::Approx(-567.0F));
  CHECK_FALSE(npcs.mirrored(1));
  REQUIRE(pose(0));
  CHECK(pose(0)->position.x == doctest::Approx(0.0F));
  CHECK_FALSE(pose(2));
}

TEST_CASE("in free roam a guest back in its seat is put back on its map, not a group map (#450)") {
  const auto rejoin = [](std::string_view leftOn, bool held, bool groupCave) {
    auto session = std::make_unique<HostSession>();
    session->host.setRoam(coop::CoopRoam::Free);
    if (groupCave) {
      session->host.freeRoam().setGroupMaps([](std::string_view map) { return map == "cave"; });
    }
    session->host.receive(
        coop::GuestPlayerId,
        stateOf(coop::GuestPlayerId, 3, session->placed.epoch, 120, 40, std::string{leftOn}),
        Millis{50});
    session->host.leave(coop::GuestPlayerId);
    const std::vector<coop::PlayerId> seats =
        held ? std::vector{coop::GuestPlayerId} : std::vector<coop::PlayerId>{};
    session->host.freeRoam().keepSeats(seats);
    REQUIRE(session->host.join("Guest", "gabumon", Millis{100}, coop::GuestPlayerId) ==
            coop::GuestPlayerId);
    const auto out = session->host.tick(session->field, session->serial, std::nullopt, Millis{120});
    const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
    REQUIRE(corrections.size() == 1);
    return std::pair{std::move(session), corrections.front()};
  };

  auto [session, back] = rejoin("cave", true, false);
  CHECK(back.mapId == "cave");
  CHECK(back.x == 120);
  CHECK(back.z == 40);
  CHECK_FALSE(back.exit);
  CHECK_FALSE(session->host.bodyWanted(coop::GuestPlayerId, "room"));
  // What it reports from the host's map before it gets there says nothing of where it is.
  session->host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 1, 0, 500, 0, "room"),
                        Millis{140});
  CHECK_FALSE(session->host.bodyWanted(coop::GuestPlayerId, "room"));
  session->host.receive(coop::GuestPlayerId,
                        stateOf(coop::GuestPlayerId, 4, back.epoch, 130, 40, "cave"), Millis{200});
  CHECK(session->host.playersOn("cave") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  session->host.receive(coop::GuestPlayerId,
                        stateOf(coop::GuestPlayerId, 7, back.epoch, 0, 0, "room"), Millis{250});
  CHECK(session->host.bodyWanted(coop::GuestPlayerId, "room"));

  CHECK(rejoin("room", true, false).second.mapId == "room");
  CHECK(rejoin("cave", false, false).second.mapId == "room");
  CHECK(rejoin("cave", true, true).second.mapId == "room");
}

TEST_CASE("in free roam «Go to» puts a guest where the other player stands, by the rules (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  constexpr coop::PlayerId Second = 2;
  REQUIRE(session.host.join("Other", "patamon", Millis{0}) == Second);
  REQUIRE(session.field.addPlayer(Second, at(-500.0F, 0.0F)));
  const auto placed = session.host.tick(session.field, session.serial, std::nullopt, Millis{10});
  const std::uint16_t secondEpoch =
      messagesOf<coop::PlayerCorrection>(placed, Second).front().epoch;
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 3, session.placed.epoch, 100, 0, "cave"),
                       Millis{50});
  session.host.receive(Second, stateOf(Second, 3, secondEpoch, -100, 40, "lake"), Millis{50});
  const auto ask = [&](coop::PlayerId from, coop::PlayerId to, Millis now) {
    session.host.receive(from, coop::TravelAsk{.to = to}, now);
    return messagesOf<coop::PlayerCorrection>(
        session.host.tick(session.field, session.serial, std::nullopt, now), from);
  };

  // Not to itself, nor to the map it is on, nor in a group map without the host.
  CHECK(ask(coop::GuestPlayerId, coop::GuestPlayerId, Millis{60}).empty());
  session.host.freeRoam().setGroupMaps([](std::string_view map) { return map == "lake"; });
  CHECK(ask(coop::GuestPlayerId, Second, Millis{70}).empty());
  session.host.freeRoam().setGroupMaps({});
  // Nor while it fights.
  auto fighting = stateOf(coop::GuestPlayerId, 4, session.placed.epoch, 100, 0, "cave");
  fighting.fighting = true;
  session.host.receive(coop::GuestPlayerId, fighting, Millis{80});
  CHECK(ask(coop::GuestPlayerId, Second, Millis{90}).empty());
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 5, session.placed.epoch, 100, 0, "cave"),
                       Millis{100});

  const auto there = ask(coop::GuestPlayerId, Second, Millis{110});
  REQUIRE(there.size() == 1);
  CHECK(there.front().mapId == "lake");
  CHECK(there.front().x == -100);
  CHECK(there.front().z == 40);
  CHECK(session.host.away("room") == std::vector<coop::PlayerId>{coop::GuestPlayerId, Second});
  // One move at a time: until it reports from there, another ask waits for nothing.
  CHECK(ask(coop::GuestPlayerId, coop::HostPlayerId, Millis{120}).empty());
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 8, there.front().epoch, -100, 40, "lake"),
                       Millis{150});
  CHECK(session.host.playersOn("lake") == std::vector<coop::PlayerId>{coop::GuestPlayerId, Second});

  // To the host: at the host's place, with a body in its field again.
  const auto home = ask(coop::GuestPlayerId, coop::HostPlayerId, Millis{200});
  REQUIRE(home.size() == 1);
  CHECK(home.front().mapId == "room");
  CHECK(home.front().x == 0);
  CHECK(session.host.bodyWanted(coop::GuestPlayerId, "room"));

  // Together nobody travels.
  session.host.setRoam(coop::CoopRoam::Together);
  CHECK(ask(Second, coop::HostPlayerId, Millis{300}).empty());
}
