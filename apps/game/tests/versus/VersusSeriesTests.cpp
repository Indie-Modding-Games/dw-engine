// An online versus series end to end: from the menus to the result, a wrong code and a player who
// leaves.

#include <doctest/doctest.h>

#include "VersusFlowSupport.hpp"

using namespace dwe::app::test::versus_flow;

TEST_CASE("two machines play an online versus series from the menus to the result") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{40}, .jitter = Millis{30}, .lossPercent = 5}, 3};
  Player host{packs, network, 0, hostPartners()};
  Player guest{packs, network, 1, guestPartners()};
  CHECK(host.flow->room() == nullptr);
  connect(network, host, guest);
  // The room session keeps the phase: both in the room once linked.
  REQUIRE(host.flow->room() != nullptr);
  REQUIRE(guest.flow->room() != nullptr);
  CHECK(host.flow->room()->hosting());
  CHECK_FALSE(guest.flow->room()->hosting());
  CHECK(host.flow->room()->phase() == RoomPhase::Connected);
  CHECK(guest.flow->room()->phase() == RoomPhase::Connected);

  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {1, 0, 2});
  play(network, host, guest, 600,
       [&] { return host.flow->view() == View::Match && guest.flow->view() == View::Match; });
  REQUIRE(host.flow->view() == View::Match);
  REQUIRE(guest.flow->view() == View::Match);
  CHECK(host.flow->room()->phase() == RoomPhase::Playing);
  CHECK(guest.flow->room()->phase() == RoomPhase::Playing);
  CHECK(number(*host.flow, "versus.local") == 0);
  CHECK(number(*guest.flow, "versus.local") == 1);
  // vs_combat.c: VS__combatInit: each side's command icons, the hovered one starting on Auto, the
  // list's last.
  const double commands = number(*host.flow, "versus.f.0.menu");
  CHECK(commands > 1);
  CHECK(number(*host.flow, "versus.f.0.hover") == commands - 1);
  CHECK(number(*guest.flow, "versus.f.1.menu") > 1);
  CHECK_FALSE(text(*host.flow, "versus.f.0.menu.1.icon").empty());
  // vs_main.c: VS_COMMAND_NAMES: the hovered command goes by the versus' own name.
  CHECK(text(*host.flow, "versus.f.0.command_name").starts_with("versus.command."));

  play(network, host, guest, 60 * 60 * 20,
       [&] { return host.flow->view() == View::Result && guest.flow->view() == View::Result; });
  INFO("host error: " << text(*host.flow, "versus.error_key"));
  INFO("guest error: " << text(*guest.flow, "versus.error_key"));
  REQUIRE(host.flow->view() == View::Result);
  REQUIRE(guest.flow->view() == View::Result);
  // The series ended: its room closed, with no error.
  CHECK(host.flow->room()->phase() == RoomPhase::Closed);
  CHECK(host.flow->room()->closeReason().empty());
  CHECK(guest.flow->room()->phase() == RoomPhase::Closed);
  CHECK(number(*host.flow, "versus.results") == 3);
  CHECK(number(*host.flow, "versus.wins.0") == number(*guest.flow, "versus.wins.0"));
  CHECK(number(*host.flow, "versus.wins.1") == number(*guest.flow, "versus.wins.1"));
  const std::string hostSays = text(*host.flow, "versus.winner");
  const std::string guestSays = text(*guest.flow, "versus.winner");
  CHECK(hostSays == (guestSays == "you" ? "rival" : guestSays == "rival" ? "you" : "draw"));
  for (int round = 0; round < 3; ++round) {
    const std::string name = "versus.result." + std::to_string(round) + ".outcome";
    const std::string mine = text(*host.flow, name);
    const std::string theirs = text(*guest.flow, name);
    CHECK(mine == (theirs == "won" ? "lost" : theirs == "lost" ? "won" : "draw"));
  }

  host.flow->act("confirm");
  CHECK(host.flow->view() == View::Menu);
  CHECK(host.flow->series() == nullptr);
}

TEST_CASE(
    "a code that cannot be one stays on the entry; a wrong one or a silent host ends the join") {
  const TestPacks packs;
  LoopbackNetwork network{{}, 1};
  Player guest{packs, network, 1, guestPartners()};
  guest.flow->act("pick:1");
  REQUIRE(guest.flow->view() == View::JoinEntry);
  // Three characters, and a fourth that no code has (0 looks like O).
  guest.flow->type("k7q", true);
  CHECK(guest.flow->view() == View::JoinEntry);
  const dwe::screens::ScreenSettings settings = guest.flow->settings();
  const dwe::ui::UiValue* bad = valueOf(settings, "versus.bad_entry");
  REQUIRE(bad != nullptr);
  CHECK(std::get<bool>(*bad));
  guest.flow->type("0", true);
  CHECK(guest.flow->view() == View::JoinEntry);
  guest.flow->act("cancel");
  CHECK(text(*guest.flow, "versus.typed") == "k7q");
  // A well-formed code no room has: the server says so.
  guest.flow->type("2", false);
  guest.flow->act("confirm");
  guest.flow->tick(network.now());
  REQUIRE(guest.flow->view() == View::Error);
  CHECK(text(*guest.flow, "versus.error_key") == "versus.error.wrong_code");
  REQUIRE(guest.flow->room() != nullptr);
  CHECK(guest.flow->room()->phase() == RoomPhase::Closed);
  CHECK(guest.flow->room()->failure() == dwe::net::PeerFailure::WrongCode);
  guest.flow->act("confirm");
  REQUIRE(guest.flow->view() == View::Menu);

  // The room's code, but nobody answers in it.
  guest.flow->act("pick:1");
  guest.flow->type("TEST", true);
  REQUIRE(guest.flow->view() == View::Joining);
  CHECK(text(*guest.flow, "versus.stage") == "connecting");
  // The loopback's link is open at once: the room counts as connected, never as open.
  CHECK(guest.flow->room()->phase() != RoomPhase::Closed);
  CHECK(guest.flow->room()->phase() != RoomPhase::Open);
  CHECK(guest.flow->room()->code() == "TEST");
  for (int tick = 0; tick < 60 * 30 && guest.flow->view() == View::Joining; ++tick) {
    guest.flow->tick(network.now());
    network.advance(Tick);
  }
  REQUIRE(guest.flow->view() == View::Error);
  CHECK(text(*guest.flow, "versus.error_key") == "versus.error.no_answer");
  CHECK(guest.flow->room()->phase() == RoomPhase::Closed);
  CHECK(guest.flow->room()->closeReason() == "versus.error.no_answer");
  guest.flow->act("confirm");
  CHECK(guest.flow->view() == View::Menu);
  guest.flow->act("cancel");
  CHECK(guest.flow->closed());
}

TEST_CASE("a player who leaves a battle ends the series for the other one") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{20}}, 5};
  Player host{packs, network, 0, hostPartners()};
  Player guest{packs, network, 1, guestPartners()};
  connect(network, host, guest);
  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {1, 0, 2});
  play(network, host, guest, 600,
       [&] { return host.flow->view() == View::Match && guest.flow->view() == View::Match; });
  REQUIRE(guest.flow->view() == View::Match);

  // A first cancel only asks; a second one leaves.
  guest.flow->act("cancel");
  CHECK(guest.flow->view() == View::Match);
  guest.flow->act("cancel");
  CHECK(guest.flow->view() == View::Menu);
  play(network, host, guest, 600, [&] { return host.flow->view() == View::Error; });
  REQUIRE(host.flow->view() == View::Error);
  CHECK(text(*host.flow, "versus.error_key") == "versus.error.left");
  // Leaving closed the guest's room; the host's closed with the error.
  CHECK(guest.flow->room()->phase() == RoomPhase::Closed);
  CHECK(host.flow->room()->phase() == RoomPhase::Closed);
  CHECK(host.flow->room()->closeReason() == "versus.error.left");
}
