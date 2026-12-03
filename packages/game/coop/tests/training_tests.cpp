#include <dwe/game/coop/link.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/net/loopback.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>

// apps/docs/architecture/coop-training.md: the world's clock and who trains, over the wire.
using namespace dwe::game::coop;

TEST_CASE("coop training: the world clock and the training status round trip, damaged ones "
          "are refused") {
  const auto roundTrip = [](const Message& message) {
    const auto decoded = decode(encode(message));
    REQUIRE(decoded);
    REQUIRE(decoded->has_value());
    CHECK(**decoded == message);
  };
  roundTrip(WorldClock{.elapsedFrames = 9'600, .running = true, .speedThousandths = 1000});
  roundTrip(WorldClock{.elapsedFrames = 9'600,
                       .running = true,
                       .speedThousandths = 1000,
                       .weatherSeed = 0xFEDC'BA98'7654'3210ULL,
                       .seasonalWeather = true});
  roundTrip(
      WorldClock{.elapsedFrames = 86'400'000LL * 30, .running = false, .speedThousandths = 0});
  roundTrip(TrainingStatus{.player = 2, .course = "trn_hp"});
  roundTrip(TrainingStatus{.player = HostPlayerId, .course = ""});

  CHECK_FALSE(decode(encode(WorldClock{.elapsedFrames = -1})));
  CHECK_FALSE(decode(encode(TrainingStatus{.player = MaxPlayers, .course = "trn_hp"})));
  roundTrip(EventStatus{.player = 3, .mapId = "town_01", .npc = 12});
  roundTrip(EventStatus{.player = HostPlayerId, .mapId = "", .npc = 0});
  CHECK_FALSE(decode(encode(EventStatus{.player = MaxPlayers, .mapId = "town_01", .npc = 1})));
  CHECK_FALSE(decode(
      encode(EventStatus{.player = 1, .mapId = std::string(MaxEventMapText + 1, 'a'), .npc = 1})));
  CHECK_FALSE(
      decode(encode(TrainingStatus{.player = 1, .course = std::string(MaxCourseText + 1, 'a')})));
  roundTrip(TrainingAsk{.player = 2, .session = 9, .course = "trn_hp", .leadMinutes = 59});
  roundTrip(TrainingAnswer{.player = 1,
                           .session = 9,
                           .refusal = TrainingRefusal::Exhausted,
                           .spot = 0,
                           .waitMinutes = 12});
  roundTrip(TrainingReport{.player = 3,
                           .session = 4,
                           .phase = TrainingPhase::Awarding,
                           .leadMinutes = 3,
                           .asleep = true});
  TrainingTable table{.revision = 42};
  table.seats.at(2) = {.phase = TrainingPhase::Running,
                       .session = 5,
                       .course = "trn_mp",
                       .spot = 1,
                       .leadMinutes = 20,
                       .asleep = false,
                       .ended = TrainingEnd::Watchdog};
  roundTrip(table);
  CHECK_FALSE(
      decode(encode(TrainingAsk{.player = 1, .session = 1, .course = "", .leadMinutes = -1})));
  CHECK_FALSE(decode(encode(TrainingAnswer{.player = 1, .session = 1, .spot = MaxPlayers})));
  auto phase = encode(TrainingReport{.player = 1, .session = 1});
  phase.at(6) = 0x7F;
  CHECK_FALSE(decode(phase));
  // A clock cut short is damaged, and so is one whose weather's seasons flag is not 0 or 1.
  auto bytes = encode(WorldClock{.elapsedFrames = 9'600, .running = true});
  auto flag = bytes;
  bytes.pop_back();
  CHECK_FALSE(decode(bytes));
  flag.back() = 2;
  CHECK_FALSE(decode(flag));
}

TEST_CASE("coop training: the clock goes only from the host, a training status both ways, over a "
          "real link") {
  // link.cpp (directionAllowed): a kind with no rule is refused by a live game.
  dwe::net::LoopbackNetwork network({});
  const Identity identity{.protocol = ProtocolVersion, .gameVersion = "1", .contentHash = "h"};
  CoopLink host = CoopLink::host(network.link(0), identity);
  CoopLink guest = CoopLink::guest(network.link(1), identity, "Guest");
  const auto pump = [&] {
    for (int i = 0; i < 8; ++i) {
      network.advance(dwe::net::Millis{1});
      host.poll(network.now());
      guest.poll(network.now());
    }
  };
  pump();
  REQUIRE(guest.phase() == LinkPhase::Ready);
  while (host.receive() || guest.receive()) {
  }
  const Message clock{WorldClock{.elapsedFrames = 12'000, .running = true}};
  CHECK_FALSE(guest.send(clock));
  CHECK(host.send(clock));
  const std::array<Message, 2> statuses{Message{TrainingStatus{.player = 0, .course = "trn_mp"}},
                                        Message{TrainingStatus{.player = 2, .course = ""}}};
  for (const Message& status : statuses) {
    CHECK(host.send(status));
  }
  const Message own{TrainingStatus{.player = GuestPlayerId, .course = "trn_speed"}};
  CHECK(guest.send(own));
  pump();
  std::size_t atGuest = 0;
  while (auto message = guest.receive()) {
    if (atGuest == 0) {
      CHECK(*message == clock);
    } else {
      CHECK(*message == statuses.at(atGuest - 1));
    }
    ++atGuest;
  }
  CHECK(atGuest == 3);
  const auto atHost = host.receive();
  REQUIRE(atHost);
  CHECK(*atHost == own);
  // Robust sessions (#460): a guest asks and reports, the host answers and keeps the table.
  CHECK(guest.send(TrainingAsk{.player = 1, .session = 1, .course = "trn_hp"}));
  CHECK(guest.send(TrainingReport{.player = 1, .session = 1, .phase = TrainingPhase::Running}));
  CHECK_FALSE(guest.send(TrainingAnswer{.player = 1, .session = 1}));
  CHECK_FALSE(guest.send(TrainingTable{}));
  CHECK(host.send(TrainingAnswer{.player = 1, .session = 1}));
  CHECK(host.send(TrainingTable{.revision = 1}));
  CHECK_FALSE(host.send(TrainingAsk{.player = 0, .session = 1, .course = "trn_hp"}));
}
