// An online versus series end to end: from the menus to the result, a wrong code and a player who
// leaves.

#include <ContentPrints.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "VersusFlowSupport.hpp"

using namespace dwe::app::test::versus_flow;

TEST_CASE("two machines play an online versus series from the menus to the result") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{40}, .jitter = Millis{30}, .lossPercent = 5}, 3};
  VersusPlayer host{packs, network, 0, hostPartners()};
  VersusPlayer guest{packs, network, 1, guestPartners()};
  CHECK(host.flow->room() == nullptr);
  connect(network, host, guest);
  // The room session keeps the phase: both in the room once linked.
  REQUIRE(host.flow->room() != nullptr);
  REQUIRE(guest.flow->room() != nullptr);
  CHECK(host.flow->room()->hosting());
  CHECK_FALSE(guest.flow->room()->hosting());
  CHECK(host.flow->room()->phase() == RoomPhase::Connected);
  CHECK(guest.flow->room()->phase() == RoomPhase::Connected);

  pickAndPlayToMatch(network, host, guest);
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

  playToResult(network, host, guest, 60 * 60 * 20);
  // The series ended: its room closed, with no error.
  CHECK(host.flow->room()->phase() == RoomPhase::Closed);
  CHECK(host.flow->room()->closeReason().empty());
  CHECK(guest.flow->room()->phase() == RoomPhase::Closed);
  CHECK(number(*host.flow, "versus.results") == 3);
  checkSameWins(host, guest);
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
  VersusPlayer guest{packs, network, 1, guestPartners()};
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
    network.advance(VersusTick);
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
  VersusPlayer host{packs, network, 0, hostPartners()};
  VersusPlayer guest{packs, network, 1, guestPartners()};
  connectAndPlayToMatch(network, host, guest);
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

TEST_CASE("a lineup with a species that the other game lacks stops the series and names it") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{20}}, 5};
  const auto three = [](const std::string& species) {
    return std::vector{registered("a", species, 300, 90), registered("b", species, 150, 40),
                       registered("c", species, 600, 70)};
  };
  const dwe::net::ContentPrints installed{
      {"first_kind", {.print = "p", .name = "First", .level = 3}}};
  VersusPlayer host{packs, network, 0, three("first_kind"), nullptr, installed};
  VersusPlayer guest{packs, network, 1, three("second_kind")};
  connect(network, host, guest);
  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {0, 1, 2});
  playTo(network, host, guest, View::Error, 600);
  REQUIRE(host.flow->view() == View::Error);
  REQUIRE(guest.flow->view() == View::Error);
  CHECK(text(*host.flow, "versus.error_key") == "versus.error.species_missing_there");
  CHECK(text(*guest.flow, "versus.error_key") == "versus.error.species_missing_here");
  CHECK(text(*host.flow, "versus.error_species") == "First");
  CHECK(text(*guest.flow, "versus.error_species") == "First");
}

TEST_CASE("two players with other species installed play a series without them") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{20}}, 5};
  VersusPlayer host{packs,   network,
                    0,       hostPartners(),
                    nullptr, {{"sample:one", {.print = "p", .name = "One", .level = 3}}}};
  VersusPlayer guest{packs,   network,
                     1,       guestPartners(),
                     nullptr, {{"sample:one", {.print = "q", .name = "One", .level = 3}}}};
  connectAndPlayToMatch(network, host, guest);
  CHECK(host.flow->view() == View::Match);
  CHECK(guest.flow->view() == View::Match);
}
