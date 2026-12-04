// The host's side of the shared world: guests joining, driven, put back, taken along and leaving.

#include <doctest/doctest.h>

#include "CoopWorldSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world;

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
