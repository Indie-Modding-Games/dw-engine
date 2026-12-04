// A guest back after a restart or a drop (#444): its seat ticket, a closed game and the held seat's
// grace.

#include <doctest/doctest.h>

#include "CoopConnectionSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_connection;

TEST_CASE("a restarted guest gets into a full room at once: the held seat is never full (#444)") {
  PlayRoom room{3};
  room.start();
  room.guests[0]->close();
  room.run(5);
  REQUIRE(room.host->seating().held() == std::vector<dwe::game::coop::PlayerId>{1});
  CoopConnection& again = room.add("Guest1");
  REQUIRE(again.join("TEST"));
  checkBackOnFirstSeat(room, again);
  CHECK(room.host->seating().guests().size() == 3);
}

TEST_CASE("a guest's seat ticket survives a restart and takes it back to its seat (#444)") {
  PlayRoom room{2};
  room.start();
  CoopConnection& ana = *room.guests[0];
  REQUIRE(ana.player().seatTicket().has_value());
  const std::string kept = seatTicketText(ana.player().seatTicket().value_or(CoopSeatTicket{}));
  ana.close();
  room.run(5);
  CoopConnection& again = room.add("Guest1");
  const auto ticket = parseSeatTicket(kept);
  REQUIRE(ticket.has_value());
  CHECK(ticket == ana.player().seatTicket());
  again.player().restoreSeatTicket(ticket.value_or(CoopSeatTicket{}));
  REQUIRE(again.join("TEST"));
  CHECK(again.seating().returning());
  checkBackOnFirstSeat(room, again);
  CHECK_FALSE(parseSeatTicket("TEST").has_value());
  CHECK_FALSE(parseSeatTicket("TEST:zz").has_value());
  CHECK_FALSE(parseSeatTicket(":12").has_value());
}

TEST_CASE("a guest back with its seat key before the host saw it drop takes its seat over") {
  PlayRoom room{2};
  room.start();
  CoopConnection& ana = *room.guests[0];
  const auto key = ana.link()->seatKey();
  REQUIRE(key != 0);
  // Its old link still looks alive to the host when the new one says hello with the key.
  auto back =
      dwe::game::coop::CoopLink::guest(room.freeSeat(), coopTestIdentity(), "Guest1", {}, key);
  for (int tick = 0; tick < 20; ++tick) {
    room.run(1);
    back.poll(room.seats.now);
  }
  REQUIRE(back.phase() == dwe::game::coop::LinkPhase::Ready);
  CHECK(back.localPlayer() == 1);
  CHECK(back.seatKey() == key);
  // The old link was told to go, and the seat is not held for anyone else.
  CHECK(ana.link()->phase() != dwe::game::coop::LinkPhase::Ready);
  CHECK(room.host->seating().held().empty());
  const auto in = room.host->seating().guests();
  REQUIRE(in.size() == 2);
  CHECK(std::ranges::count(in, dwe::game::coop::PlayerId{1}, &CoopConnection::Guest::id) == 1);
}

TEST_CASE("a game closed to new players turns them away and still lets its own come back") {
  PlayRoom room{1, true};
  CoopConnection& stranger = strangerAtClosedGame(room);
  room.run(20);
  CHECK(stranger.view() == CoopConnection::View::Error);
  CHECK(stranger.error() == "room_closed");
  CoopConnection& ana = *room.guests[0];
  ana.close();
  room.run(5);
  REQUIRE(ana.join("TEST"));
  room.run(20);
  REQUIRE(ana.connected());
  CHECK(ana.link()->localPlayer() == 1);
}

TEST_CASE("a host tells the server its guests again once a seat ends without a guest getting in") {
  PlayRoom room{1, true};
  CoopConnection& stranger = strangerAtClosedGame(room);
  // The host's next seat opens while the stranger's link still connects (the server counts that
  // pair as a guest once both said done).
  const std::size_t seats = room.seats.networks.size();
  for (int tick = 0; tick < 20 && room.seats.networks.size() == seats; ++tick) {
    room.run(1);
  }
  REQUIRE(room.seats.networks.size() == seats + 1);
  REQUIRE(stranger.view() != CoopConnection::View::Error);
  const std::size_t told = room.seats.notices.size();
  room.run(20);
  REQUIRE(stranger.view() == CoopConnection::View::Error);
  REQUIRE(room.seats.notices.size() > told);
  CHECK(room.seats.notices.back().taken == 1);
  CHECK(room.seats.notices.back().playing);
}

TEST_CASE("a seat held past the grace is free again, and a room of two still closes its seats") {
  PlayRoom room{1};
  room.start();
  room.guests[0]->close();
  room.run(5);
  CHECK(room.host->seating().held().size() == 1);
  room.run(static_cast<std::uint32_t>(CoopRejoinGrace.count() / 1000) + 2, dwe::net::Millis{1000});
  CHECK(room.host->seating().held().empty());
  CHECK(room.host->view() == CoopConnection::View::Hosting);

  // A room of two (no seats to open) still ends once its game started and its guest went.
  dwe::net::LoopbackNetwork network{{}};
  CoopConnection two{roomDesc(
      [&](const std::optional<dwe::net::PublicHost>&) {
        return std::make_unique<BorrowedPeer>(network.link(0));
      },
      {})};
  CoopConnection guest{roomDesc(
      {}, [&](std::string_view) { return std::make_unique<BorrowedPeer>(network.link(1)); })};
  two.open();
  REQUIRE(two.host());
  REQUIRE(guest.join("TEST"));
  for (int tick = 0; tick < 20; ++tick) {
    network.advance(dwe::net::Millis{10});
    two.tick(network.now());
    guest.tick(network.now());
  }
  REQUIRE(two.connected());
  two.phase().markRoomPlaying();
  guest.close();
  for (int tick = 0; tick < 5; ++tick) {
    network.advance(dwe::net::Millis{10});
    two.tick(network.now());
  }
  CHECK(two.view() == CoopConnection::View::Error);
  CHECK(two.seating().held().empty());
}
