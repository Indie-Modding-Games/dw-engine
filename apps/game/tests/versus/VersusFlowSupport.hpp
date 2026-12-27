#pragma once

// Two machines' versus flows over a loopback network: the players, their links and the views
// the tests in this folder read.

#include <BattleFlights.hpp>
#include <ContentPrints.hpp>
#include <NetLoopback.hpp>
#include <OnlineContent.hpp>
#include <PeerLink.hpp>
#include <SessionVersusMatch.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "versus/match/VersusFlow.hpp"
#include "versus/match/VersusLoopbackLinks.hpp"
#include "versus_fixture.hpp"

namespace dwe::app::test::versus_flow {

using dwe::app::VersusBattleView;
using dwe::app::VersusFlow;
using dwe::app::VersusFlowDesc;
using dwe::app::VersusSave;
using dwe::net::Bytes;
using dwe::net::Lane;
using dwe::net::LoopbackNetwork;
using dwe::net::Millis;
using dwe::net::PeerFailure;
using dwe::net::PeerLink;
using dwe::net::PeerState;
using dwe::net::RoomPhase;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using versus_test::Machine;
using versus_test::registered;
using View = dwe::app::VersusFlow::View;

// A game tick, as the flow is ticked: 60 a second.
constexpr Millis VersusTick{17};

inline std::vector<VersusSave> savesOf(std::vector<dwe::session::RegisteredPartner> partners) {
  std::vector<VersusSave> saves;
  saves.push_back({.player = "empty", .nickname = "none", .partners = {}});
  saves.push_back({.player = "player", .nickname = "pal", .partners = std::move(partners)});
  return saves;
}

// One player's machine with its versus flow on one side of the network.
struct VersusPlayer {
  VersusPlayer(const TestPacks& packs, LoopbackNetwork& network, std::size_t side,
               std::vector<dwe::session::RegisteredPartner> partners,
               VersusBattleView* view = nullptr, dwe::net::ContentPrints installed = {})
      : machine{packs} {
    auto content =
        dwe::session::onlineContentOf(machine.session->rules().store().current(), packs.files());
    REQUIRE_MESSAGE(content, errorOf(content));
    PeerLink* peer = &network.link(side);
    flow = std::make_unique<VersusFlow>(
        VersusFlowDesc{.battles = machine.battle,
                       .identity = dwe::session::versusIdentity("0.1.0", *content),
                       .species = std::move(installed),
                       .saves = [partners = std::move(partners)] { return savesOf(partners); },
                       .host = [peer]() -> std::unique_ptr<PeerLink> {
                         return std::make_unique<BorrowedLink>(*peer);
                       },
                       // Only the loopback room's code has a room.
                       .join = [peer](std::string_view code) -> std::unique_ptr<PeerLink> {
                         if (code != peer->roomCode()) {
                           return std::make_unique<NoRoomLink>();
                         }
                         return std::make_unique<BorrowedLink>(*peer);
                       },
                       .seed = [] { return std::uint64_t{4321}; },
                       .boostedMoves = [] { return true; },
                       .view = view,
                       .placement = {}});
    flow->open();
  }

  Machine machine;
  std::unique_ptr<VersusFlow> flow;
};

inline const dwe::ui::UiValue* valueOf(const dwe::screens::ScreenSettings& settings,
                                       std::string_view name) {
  for (const dwe::screens::ScreenSetting& setting : settings) {
    if (setting.name == name) {
      return &setting.value;
    }
  }
  return nullptr;
}

inline std::string text(const VersusFlow& flow, std::string_view name) {
  const dwe::screens::ScreenSettings settings = flow.settings();
  const dwe::ui::UiValue* value = valueOf(settings, name);
  const auto* string = value != nullptr ? std::get_if<std::string>(value) : nullptr;
  return string != nullptr ? *string : std::string{};
}

inline double number(const VersusFlow& flow, std::string_view name) {
  const dwe::screens::ScreenSettings settings = flow.settings();
  const dwe::ui::UiValue* value = valueOf(settings, name);
  const auto* real = value != nullptr ? std::get_if<double>(value) : nullptr;
  return real != nullptr ? *real : -1.0;
}

// Both machines tick together until `done` or the ticks run out; each player now and then
// presses one of its commands.
template <typename Done>
void play(LoopbackNetwork& network, VersusPlayer& host, VersusPlayer& guest, int ticks, Done done) {
  for (int tick = 0; tick < ticks && !done(); ++tick) {
    host.flow->tick(network.now());
    guest.flow->tick(network.now());
    network.advance(VersusTick);
    if (tick % 41 == 0) {
      for (VersusPlayer* player : {&host, &guest}) {
        if (player->flow->view() == View::Match) {
          player->flow->act(tick % 82 == 0 ? "right" : "confirm");
        }
      }
    }
  }
}

// Both players get from the menu to their save pick: the host hosts a series of `battles`, the
// guest types its join code and joins.
// The host may also step left through the arenas on the setup's second row.
inline void connect(LoopbackNetwork& network, VersusPlayer& host, VersusPlayer& guest,
                    int arenaStepsLeft = 0) {
  host.flow->act("confirm");
  REQUIRE(host.flow->view() == View::HostSetup);
  host.flow->act("right");
  CHECK(number(*host.flow, "versus.battles") == 3);
  if (arenaStepsLeft > 0) {
    host.flow->act("down");
    CHECK(number(*host.flow, "versus.cursor") == 1);
    for (int step = 0; step < arenaStepsLeft; ++step) {
      host.flow->act("left");
    }
    // The row does not change the battles.
    CHECK(number(*host.flow, "versus.battles") == 3);
  }
  host.flow->act("confirm");
  REQUIRE(host.flow->view() == View::Hosting);

  guest.flow->act("down");
  guest.flow->act("confirm");
  REQUIRE(guest.flow->view() == View::JoinEntry);
  CHECK(guest.flow->takesText());
  // The guest types the host's room code, as it reads it.
  const std::string code = text(*host.flow, "versus.code");
  REQUIRE(code == "TEST");
  guest.flow->type("te", false);
  guest.flow->type("st", true);
  REQUIRE(guest.flow->view() == View::Joining);

  play(network, host, guest, 600,
       [&] { return host.flow->view() == View::SavePick && guest.flow->view() == View::SavePick; });
  REQUIRE(host.flow->view() == View::SavePick);
  REQUIRE(guest.flow->view() == View::SavePick);
  // The guest's series length comes from the host.
  CHECK(number(*guest.flow, "versus.battles") == 3);
}

// A player picks its second save (the first has no partners) and three partners.
inline void pickLineup(VersusPlayer& player, std::array<int, 3> rows) {
  player.flow->act("pick:0");
  CHECK(player.flow->view() == View::SavePick);
  player.flow->act("pick:1");
  REQUIRE(player.flow->view() == View::Lineup);
  for (const int row : rows) {
    player.flow->act("pick:" + std::to_string(row));
  }
  CHECK(player.flow->view() == View::WaitingLineup);
}

// Plays until both machines show `view`, for `ticks` at most.
inline void playTo(LoopbackNetwork& network, VersusPlayer& host, VersusPlayer& guest, View view,
                   int ticks) {
  play(network, host, guest, ticks,
       [&] { return host.flow->view() == view && guest.flow->view() == view; });
}

// Both pick their lineups, the host its first three partners, and play to the first battle.
inline void pickAndPlayToMatch(LoopbackNetwork& network, VersusPlayer& host, VersusPlayer& guest) {
  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {1, 0, 2});
  playTo(network, host, guest, View::Match, 600);
}

inline void connectAndPlayToMatch(LoopbackNetwork& network, VersusPlayer& host,
                                  VersusPlayer& guest) {
  connect(network, host, guest);
  pickAndPlayToMatch(network, host, guest);
}

// Plays the series to its result on both machines, naming the error that stopped either.
inline void playToResult(LoopbackNetwork& network, VersusPlayer& host, VersusPlayer& guest,
                         int ticks) {
  playTo(network, host, guest, View::Result, ticks);
  INFO("host error: " << text(*host.flow, "versus.error_key"));
  INFO("guest error: " << text(*guest.flow, "versus.error_key"));
  REQUIRE(host.flow->view() == View::Result);
  REQUIRE(guest.flow->view() == View::Result);
}

inline void checkSameWins(const VersusPlayer& host, const VersusPlayer& guest) {
  CHECK(number(*host.flow, "versus.wins.0") == number(*guest.flow, "versus.wins.0"));
  CHECK(number(*host.flow, "versus.wins.1") == number(*guest.flow, "versus.wins.1"));
}

inline std::vector<dwe::session::RegisteredPartner> hostPartners() {
  return {registered("a", "first_kind", 300, 90), registered("b", "second_kind", 150, 40),
          registered("c", "first_kind", 600, 70)};
}

inline std::vector<dwe::session::RegisteredPartner> guestPartners() {
  return {registered("x", "second_kind", 500, 60), registered("y", "first_kind", 250, 100),
          registered("z", "second_kind", 50, 10)};
}

// Every technique lands a fixed number of frames after it starts, as a model's effect script
// would time it.
class SlowFlights final : public dwe::game::battle::AttackFlights {
public:
  [[nodiscard]] std::optional<dwe::game::battle::EffectLanding>
  landing(std::string_view /*move*/, dwe::game::battle::FighterId /*attacker*/,
          dwe::game::battle::FighterId /*defender*/,
          std::optional<std::int32_t> /*clip*/) const override {
    return dwe::game::battle::EffectLanding{.frame = 37,
                                            .at = {},
                                            .touch = {},
                                            .facingTarget = {},
                                            .laterContacts = {},
                                            .committed = std::nullopt};
  }
};

// What the arena sees of a series (versus_arena.hpp): it readies each battle with its flights, as
// the arena does with the models' clips and the effect scripts' flights.
class RecordingView final : public VersusBattleView {
public:
  void battleStarted(dwe::game::battle::Battle& battle) override {
    startFrames.push_back(battle.state().frame);
    battle.setFlights(&flights);
    shown = &battle;
  }
  void battleFrame(const dwe::game::battle::Battle& battle,
                   std::span<const dwe::game::battle::BattleEvents> /*ticks*/) override {
    framesWhilePresenting += presentLeft > 0 ? 1 : 0;
    if (&battle == shown && battle.state().frame != lastFrame) {
      lastFrame = battle.state().frame;
      ++frames;
    }
    framesOfOthers += &battle == shown ? 0 : 1;
  }
  void battlesOver() override {
    ++overs;
    shown = nullptr;
  }
  void useArena(std::int32_t arena) override { arenas.push_back(arena); }
  // A view may hold each battle for its entrance (vs_intro.c: VS__runIntro) and its end.
  [[nodiscard]] bool presenting() const override { return presentLeft > 0; }
  void presentFrame(bool /*confirm*/) override { --presentLeft; }
  void showScore(bool shownNow, bool /*last*/, std::optional<std::size_t> /*winner*/) override {
    scores += shownNow ? 1 : 0;
    presentLeft = shownNow ? 0 : presentFor;
  }

  SlowFlights flights;
  std::vector<std::int64_t> startFrames;
  const dwe::game::battle::Battle* shown = nullptr;
  std::int64_t lastFrame = -1;
  int frames = 0;
  int framesOfOthers = 0;
  int overs = 0;
  std::vector<std::int32_t> arenas;
  int presentFor = 0;
  int presentLeft = 0;
  int framesWhilePresenting = 0;
  int scores = 0;
};

} // namespace dwe::app::test::versus_flow
