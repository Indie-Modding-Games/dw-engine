// The co-op room's seats: guests seated with their own ids, late joiners and guests back in their
// seats.

#include <doctest/doctest.h>

#include "CoopConnectionSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_connection;

TEST_CASE("a host seats three guests in one room, each with its own player id (#352)") {
  FourSeats room;
  room.host->open();
  REQUIRE(room.host->host());
  CHECK(room.host->seating().seats() == 4);
  for (auto& guest : room.guests) {
    guest->open();
    REQUIRE(guest->join("TEST"));
  }
  room.run(30);
  CHECK(room.host->view() == CoopConnection::View::Connected);
  const auto in = room.host->seating().guests();
  REQUIRE(in.size() == 3);
  for (std::size_t index = 0; index < in.size(); ++index) {
    CHECK(in[index].id == index + 1);
  }
  std::set<dwe::game::coop::PlayerId> given;
  for (auto& guest : room.guests) {
    REQUIRE(guest->connected());
    given.insert(guest->link()->localPlayer());
  }
  CHECK(given == std::set<dwe::game::coop::PlayerId>{1, 2, 3});
  // The host asked the server for its next seats with the room's code and token, and keeps one
  // waiting once full: the server forgets a room with no host socket.
  REQUIRE(room.seatsAsked.size() == 3);
  CHECK(room.seatsAsked.front().starts_with("TEST/token/"));
  CHECK(room.seatsAsked.back() == "TEST/token/3");

  // The second guest leaves the lobby: the others stay, the room goes on and offers its seat again.
  const dwe::game::coop::PlayerId leaving = room.guests[1]->link()->localPlayer();
  room.notices.clear();
  room.guests[1]->close();
  room.run(5);
  CHECK(room.host->view() == CoopConnection::View::Connected);
  const auto left = room.host->seating().guests();
  REQUIRE(left.size() == 2);
  CHECK(std::ranges::none_of(
      left, [&](const CoopConnection::Guest& guest) { return guest.id == leaving; }));
  CHECK(room.guests[0]->connected());
  CHECK(room.guests[2]->connected());
  CHECK(room.seatsAsked.size() == 3);
  REQUIRE_FALSE(room.notices.empty());
  CHECK(room.notices.back().taken == 2);
  room.host->close();
}

TEST_CASE("a started room of four waits for players once its last guest went (#356)") {
  FourSeats room;
  room.host->open();
  REQUIRE(room.host->host());
  room.guests[0]->open();
  REQUIRE(room.guests[0]->join("TEST"));
  room.guests[1]->open();
  REQUIRE(room.guests[1]->join("TEST"));
  room.run(30);
  REQUIRE(room.host->seating().guests().size() == 2);
  room.host->phase().markRoomPlaying();
  room.host->handover().handLinkToPlay();
  for (const CoopConnection::Guest& guest : room.host->seating().guests()) {
    CHECK(room.host->handover().linkInPlay(guest.generation));
  }
  room.guests[0]->close();
  room.run(5);
  // One guest still plays: the host's game goes on with it.
  CHECK(room.host->view() == CoopConnection::View::Connected);
  REQUIRE(room.host->seating().guests().size() == 1);
  room.guests[1]->close();
  room.run(5);
  // Nobody is left, but the game takes players: the room waits for them, both seats held.
  CHECK(room.host->view() == CoopConnection::View::Hosting);
  CHECK(room.host->seating().held() == std::vector<dwe::game::coop::PlayerId>{1, 2});
  room.host->close();
}

TEST_CASE("a game under way takes a late joiner through its waiting seat (#356)") {
  PlayRoom room{1};
  room.start();
  CHECK(room.host->seating().playing());
  CoopConnection& late = room.add("Leo");
  REQUIRE(late.join("TEST"));
  room.run(20);
  REQUIRE(late.connected());
  CHECK(late.link()->localPlayer() == 2);
  CHECK(late.link()->remoteName() == "Mika");
  const auto in = room.host->seating().guests();
  REQUIRE(in.size() == 2);
  CHECK(in.back().id == 2);
  CHECK(in.back().link->remoteName() == "Leo");
  // The first guest's link still belongs to the game; the late one's waits for its start.
  CHECK(room.host->handover().linkInPlay(in.front().generation));
  CHECK_FALSE(room.host->handover().linkInPlay(in.back().generation));
}

TEST_CASE("a guest that drops out of the game comes back to its own seat and id (#356)") {
  PlayRoom room{2};
  room.start();
  CoopConnection& ana = *room.guests[0];
  const auto key = ana.link()->seatKey();
  CHECK(key != 0);
  ana.close();
  room.run(5);
  // Its seat waits for it: the other guest plays on, and a new player gets the next free id.
  CHECK(room.host->view() == CoopConnection::View::Connected);
  CHECK(room.host->seating().held() == std::vector<dwe::game::coop::PlayerId>{1});
  CoopConnection& leo = room.add("Leo");
  REQUIRE(leo.join("TEST"));
  room.run(20);
  REQUIRE(leo.connected());
  CHECK(leo.link()->localPlayer() == 3);
  // Back with the same code: its seat key asks for its seat, and it gets player 1 again.
  REQUIRE(ana.join("TEST"));
  CHECK(ana.seating().returning());
  room.run(20);
  REQUIRE(ana.connected());
  CHECK(ana.link()->localPlayer() == 1);
  CHECK(ana.link()->seatKey() == key);
  CHECK(room.host->seating().held().empty());
  CHECK(room.host->seating().guests().size() == 3);
}

TEST_CASE("a player coming back without its seat key (another machine) joins as a new player") {
  PlayRoom room{2};
  room.start();
  room.guests[1]->close();
  room.run(5);
  CHECK(room.host->seating().held() == std::vector<dwe::game::coop::PlayerId>{2});
  // A new connection (no seat key) with the same profile name: the name alone gives no seat back,
  // so another player called the same cannot take it.
  CoopConnection& again = room.add("Guest2");
  REQUIRE(again.join("TEST"));
  CHECK_FALSE(again.seating().returning());
  room.run(20);
  REQUIRE(again.connected());
  CHECK(again.link()->localPlayer() == 3);
  CHECK(room.host->seating().held() == std::vector<dwe::game::coop::PlayerId>{2});
}
