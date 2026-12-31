#include <ContentPrints.hpp>
#include <CoopProtocol.hpp>
#include <CoopSpecies.hpp>
#include <ReliableChannel.hpp>

#include <doctest/doctest.h>

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace dwe::game::coop;
namespace net = dwe::net;

namespace {

const std::string Pebble = "sample.pebble";
const std::string Moss = "sample.moss";

net::ContentPrints installed(std::string print = "p1") {
  return {{Pebble, {.print = std::move(print), .name = "Pebble", .level = 3}}};
}

// A host and its guests, each with its own desk; what one tells reaches the others at once.
class Room {
public:
  explicit Room(std::map<PlayerId, net::ContentPrints> installed) {
    for (auto& [player, own] : installed) {
      desks_.emplace(player, SpeciesDesk{std::move(own)});
      desks_.at(player).open(player);
    }
    for (const auto& [player, desk] : desks_) {
      if (player != HostPlayerId) {
        enter(player);
      }
    }
  }

  SpeciesDesk& operator[](PlayerId player) { return desks_.at(player); }

  void enter(PlayerId guest) {
    desks_.at(HostPlayerId).join(guest);
    deliver();
  }

  void deliver() {
    for (int turn = 0; turn < 4; ++turn) {
      for (auto& [from, desk] : desks_) {
        for (const SpeciesMail& mail : desk.takeMail()) {
          hand(from, mail);
        }
      }
    }
  }

  void hand(PlayerId from, const SpeciesMail& mail) {
    const auto decoded = decode(encode(mail.message));
    REQUIRE(decoded);
    REQUIRE(*decoded);
    if (std::holds_alternative<SpeciesGaps>(**decoded)) {
      ++gapsSent;
    }
    desks_.at(mail.to).receive(from, **decoded);
  }

  void bring(PlayerId player, std::string_view species) {
    desks_.at(player).bring(species);
    deliver();
  }

  int gapsSent = 0;

private:
  std::map<PlayerId, SpeciesDesk> desks_;
};

} // namespace

TEST_CASE("installed species nobody uses never matter") {
  Room room{{{0, installed()}, {1, {}}}};
  room.bring(0, "agum");
  room.bring(1, "gabu");
  CHECK(room[0].gaps().empty());
  CHECK(room[1].gaps().empty());
  CHECK(room[1].takeNotices().empty());
}

TEST_CASE("a species that a guest lacks sets its owner apart for everybody, and says so once") {
  Room room{{{0, installed()}, {1, installed()}, {2, {}}}};
  room.bring(1, Pebble);
  for (const PlayerId player : {PlayerId{0}, PlayerId{1}, PlayerId{2}}) {
    CAPTURE(player);
    CHECK(room[player].apart(1));
    CHECK_FALSE(room[player].apart(0));
    CHECK_FALSE(room[player].apart(2));
    const auto notices = room[player].takeNotices();
    REQUIRE(notices.size() == 1);
    CHECK(notices[0].name == "Pebble");
    CHECK_FALSE(notices[0].differs);
    CHECK_FALSE(notices[0].wild);
  }
  CHECK(room[2].missingLevel(Pebble) == 3);
  CHECK_FALSE(room[0].missingLevel(Pebble));
  CHECK_FALSE(room[1].missingLevel(Pebble));

  // It evolves into a species everybody has, and back: no new notice.
  room.bring(1, "agum");
  CHECK_FALSE(room[0].apart(1));
  CHECK_FALSE(room[2].apart(1));
  room.bring(1, Pebble);
  CHECK(room[0].apart(1));
  CHECK(room[2].apart(1));
  CHECK(room[0].takeNotices().empty());
  CHECK(room[2].takeNotices().empty());
}

TEST_CASE("a species that the host lacks, or that it lacks in a guest") {
  Room room{{{0, {}}, {1, installed()}}};
  room.bring(1, Pebble);
  CHECK(room[0].apart(1));
  CHECK(room[1].apart(1));
  CHECK(room[0].missingLevel(Pebble) == 3);

  Room other{{{0, installed()}, {1, {}}}};
  other.bring(0, Pebble);
  CHECK(other[0].apart(0));
  CHECK(other[1].apart(0));
  CHECK(other[1].missingLevel(Pebble) == 3);
}

TEST_CASE("another version of a species is drawn as each game has it, and fights with the others") {
  Room room{{{0, installed("p1")}, {1, installed("p2")}, {2, installed("p3")}}};
  room.bring(0, Pebble);
  room.bring(1, Pebble);
  for (const PlayerId player : {PlayerId{0}, PlayerId{1}, PlayerId{2}}) {
    CAPTURE(player);
    CHECK(room[player].gaps().empty());
    CHECK(room[player].takeNotices().empty());
    CHECK_FALSE(room[player].apart(0));
    CHECK_FALSE(room[player].apart(1));
    CHECK_FALSE(room[player].missingLevel(Pebble));
  }
}

TEST_CASE("a guest that comes back is told what is in play, and takes its gaps with it") {
  Room room{{{0, installed()}, {1, installed()}, {2, {}}}};
  room.bring(0, Pebble);
  room.bring(1, Pebble);
  CHECK(room[1].gaps().size() == 2);

  room[0].leave(2);
  room.deliver();
  CHECK(room[0].gaps().empty());
  CHECK(room[1].gaps().empty());

  room.enter(2);
  CHECK(room[0].gaps().size() == 2);
  CHECK(room[2].gaps() == room[0].gaps());

  // Its own partner is told again on the new link, though it did not change.
  room.bring(1, Pebble);
  room[0].leave(1);
  room.enter(1);
  CHECK_FALSE(room[0].apart(1));
  room[1].bring(Pebble, true);
  room.deliver();
  CHECK(room[0].apart(1));
  CHECK(room[2].apart(1));
}

TEST_CASE("a wild species that a guest lacks is told, and sets nobody apart") {
  Room room{{{0, {{Moss, {.print = "m", .name = "Moss", .level = 4}}}}, {1, {}}}};
  room[0].meetWild("agum");
  room[0].meetWild(Moss);
  room[0].meetWild(Moss);
  room.deliver();
  REQUIRE(room[1].gaps().size() == 1);
  CHECK(room[1].gaps()[0].wild);
  CHECK_FALSE(room[1].apart(0));
  CHECK(room[1].missingLevel(Moss) == 4);
  const auto notices = room[1].takeNotices();
  REQUIRE(notices.size() == 1);
  CHECK(notices[0].wild);
}

TEST_CASE("a guest speaks only for its own partner") {
  Room room{{{0, {}}, {1, {}}}};
  room[0].receive(1, Message{SpeciesBrought{.player = 0,
                                            .species = Pebble,
                                            .name = "Pebble",
                                            .print = "p1",
                                            .level = 3,
                                            .wild = true}});
  CHECK(room[0].apart(1));
  CHECK_FALSE(room[0].apart(0));
  // Nobody that is not in the room.
  room[0].receive(3, Message{SpeciesBrought{.player = 3, .species = Moss, .print = "m"}});
  CHECK_FALSE(room[0].apart(3));
}

TEST_CASE("the same news is not sent twice") {
  Room room{{{0, installed()}, {1, {}}}};
  room.bring(0, Pebble);
  const int sent = room.gapsSent;
  room.bring(0, Pebble);
  room.bring(1, "agum");
  room.bring(1, "gabu");
  CHECK(room.gapsSent == sent);
}

TEST_CASE("a new room forgets the last one's species and keeps what is installed") {
  Room room{{{0, installed()}, {1, {}}}};
  room.bring(0, Pebble);
  room[0].open(0);
  CHECK(room[0].gaps().empty());
  CHECK(room[0].own() == installed());
}

TEST_CASE("the most gaps of the longest names fit a reliable message") {
  SpeciesGaps gaps;
  for (std::size_t index = 0; index < MaxSpeciesGaps; ++index) {
    gaps.gaps.push_back({.owner = 1, .lacking = 2, .species = std::string(MaxRosterText, 'x')});
  }
  CHECK(encode(Message{gaps}).size() <= net::ReliableChannel::MaxMessage);
}
