#include <CoopBattle.hpp>
#include <CoopLink.hpp>
#include <CoopProtocol.hpp>
#include <NetLoopback.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "support/BattleFixtures.hpp"

using namespace dwe::game::coop;
using namespace dwe::game::coop::test;
namespace net = dwe::net;

TEST_CASE("cooperative battle messages round trip") {
  roundTrip(BattleAsk{.ask = 3,
                      .mapId = "native_forest",
                      .enemyNpcs = {4, 6},
                      .fixedFight = true,
                      .predefined = false,
                      .fighter = fighter()});
  roundTrip(BattleBegin{.battle = 9,
                        .starter = GuestPlayerId,
                        .ask = 3,
                        .mapId = "native_forest",
                        .enemyNpcs = {4, 6},
                        .species = {"agumon", "goburimon", "goburimon"},
                        .fixedFight = false,
                        .allies = {}});
  roundTrip(BattleBegin{.battle = 10,
                        .starter = HostPlayerId,
                        .ask = 0,
                        .mapId = "native_forest",
                        .enemyNpcs = {1},
                        .species = {"gabumon", "kunemon"},
                        .fixedFight = true,
                        .allies = {},
                        .folder = true});
  roundTrip(BattleRefused{.ask = 3, .reason = BattleRefusal::Busy});
  roundTrip(BattleRefused{.ask = 4, .reason = BattleRefusal::NotHere});
  roundTrip(BattleRefused{.ask = 5, .reason = BattleRefusal::PartnerDying});
  roundTrip(frame(9, 42));
  roundTrip(act(9, BattleActionKind::Command, 8));
  roundTrip(act(9, BattleActionKind::ThrowItem, 0, "medicine"));
  roundTrip(act(9, BattleActionKind::Cheer));
  roundTrip(act(9, BattleActionKind::CloseEnd));
  roundTrip(act(9, BattleActionKind::Order, battleOrderValue(2, 1)));
  roundTrip(act(9, BattleActionKind::Stance, 3));
  roundTrip(ending(9, BattleOutcome::Victory, std::vector<std::int16_t>{4, 6, 7}, 120, spoils()));
  roundTrip(ending(10, BattleOutcome::Fled, std::vector<std::int16_t>{}, 0));
}

TEST_CASE("cooperative battle messages reject what the battle cannot be") {
  const auto rejects = [](const Message& message) {
    const auto decoded = decode(encode(message));
    CHECK_FALSE(decoded);
  };
  // No ask number, no map, no enemy, more enemies than a battle has, a negative slot.
  rejects(BattleAsk{.ask = 0, .mapId = "m", .enemyNpcs = {1}, .fighter = fighter()});
  rejects(BattleAsk{.ask = 1, .mapId = "", .enemyNpcs = {1}, .fighter = fighter()});
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {}, .fighter = fighter()});
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1, 2, 3, 4}, .fighter = fighter()});
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {-2}, .fighter = fighter()});
  // A fighter without a species, with a move slot past its row, with an unknown charge mode or
  // starting stance.
  BattleFighterProfile broken = fighter();
  broken.species.clear();
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1}, .fighter = broken});
  broken = fighter();
  broken.equipped[0] = 16;
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1}, .fighter = broken});
  broken = fighter();
  broken.chargeMode = 3;
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1}, .fighter = broken});
  broken = fighter();
  broken.startStance = 4;
  rejects(BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1}, .fighter = broken});
  // A begin whose species do not match its fighters, or a guest's begin with no ask.
  rejects(BattleBegin{.battle = 1,
                      .starter = HostPlayerId,
                      .mapId = "m",
                      .enemyNpcs = {1},
                      .species = {"a"},
                      .fixedFight = false,
                      .allies = {}});
  rejects(BattleBegin{.battle = 1,
                      .starter = GuestPlayerId,
                      .ask = 0,
                      .mapId = "m",
                      .enemyNpcs = {1},
                      .species = {"a", "b"},
                      .fixedFight = false,
                      .allies = {}});
  rejects(BattleBegin{.battle = 1,
                      .starter = HostPlayerId,
                      .ask = 5,
                      .mapId = "m",
                      .enemyNpcs = {1},
                      .species = {"a", "b"},
                      .fixedFight = false,
                      .allies = {}});
  // A frame of no battle, a command past the strip's.
  rejects(frame(0, 1));
  BattleFrame strange = frame(1, 1);
  strange.command = LastBattleCommand + 1;
  rejects(strange);
  strange = frame(1, 1);
  strange.figures.resize(MaxBattleFigures + 1);
  rejects(strange);
  // A command that is none, an item with no id.
  rejects(act(1, BattleActionKind::Command, 0));
  rejects(act(1, BattleActionKind::ThrowItem));
  // A stance that is none, an order at a fighter past the battle's.
  rejects(act(1, BattleActionKind::Stance, LastStance + 1));
  rejects(act(1, BattleActionKind::Order,
              battleOrderValue(0, static_cast<std::int32_t>(MaxBattleFighters) + 1)));
  rejects(BattleRefused{.ask = 0});
  // A refusal past the reasons this protocol knows.
  auto refusal = encode(Message{BattleRefused{.ask = 1, .reason = BattleRefusal::PartnerDying}});
  ++refusal.back();
  CHECK_FALSE(decode(refusal));
  // An unknown action kind on the wire.
  auto bytes = encode(Message{act(1, BattleActionKind::Cheer)});
  bytes[5] = 9;
  CHECK_FALSE(decode(bytes));
}

TEST_CASE("an end frame says how the battle ended") {
  BattleFrame end = frame(2, 9);
  end.phase = BattlePhase::End;
  for (const BattleOutcome outcome :
       {BattleOutcome::Victory, BattleOutcome::Fled, BattleOutcome::Defeat}) {
    end.outcome = outcome;
    roundTrip(end);
  }
  auto bytes = encode(Message{end});
  // The outcome comes before the frame's tick and its (empty) cues and sparks.
  bytes[bytes.size() - 7] = static_cast<std::uint8_t>(BattleOutcome::Defeat) + 1;
  CHECK_FALSE(decode(bytes));
}

TEST_CASE("a frame carries the battle's cues and sparks for the guests' effects") {
  const auto rejects = [](const BattleFrame& bad) { CHECK_FALSE(decode(encode(Message{bad}))); };
  BattleFrame cued = frame(1, 4);
  cued.tick = 120;
  cued.cues = {{.tick = 118, .kind = BattleCueKind::Attack, .fighter = 0, .other = 1, .move = 57},
               {.tick = 119, .kind = BattleCueKind::Attack, .fighter = 1, .move = 3},
               {.tick = 120, .kind = BattleCueKind::Landed, .fighter = 0, .other = 1, .move = 57},
               {.tick = 120, .kind = BattleCueKind::Struck, .fighter = 1}};
  cued.sparks = {{.tick = 120,
                  .spark = 1,
                  .kind = 3,
                  .fighter = 1,
                  .at = {-1200, -150, -3400},
                  .lifetime = 26}};
  roundTrip(cued);
  BattleFrame strange = cued;
  strange.cues[0].fighter = MaxBattleFighters;
  rejects(strange);
  strange = cued;
  strange.cues[0].other = static_cast<std::uint8_t>(MaxBattleFighters);
  rejects(strange);
  strange = cued;
  strange.cues.resize(MaxBattleCues + 1);
  rejects(strange);
  strange = cued;
  strange.sparks[0].spark = 3;
  rejects(strange);
  strange = cued;
  strange.sparks.resize(MaxBattleSparks + 1);
  rejects(strange);
}

TEST_CASE("a full battle frame fits one unreliable datagram") {
  BattleFrame full = fullFrame();
  full.outcome = BattleOutcome::Defeat;
  const auto bytes = encode(Message{full});
  CHECK(bytes.size() + 1 <= net::MaxDatagram);
  roundTrip(full);
}

TEST_CASE("each side sends only its own battle messages") {
  Linked linked;
  REQUIRE(linked.host.phase() == LinkPhase::Ready);
  REQUIRE(linked.guest.phase() == LinkPhase::Ready);
  // The guest asks and acts; it never tells the host about a battle.
  CHECK(linked.guest.send(
      Message{BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1}, .fighter = fighter()}}));
  CHECK(linked.guest.send(Message{act(1, BattleActionKind::Cheer)}));
  CHECK(linked.guest.send(Message{BattleOffer{.available = true, .fighter = fighter()}}));
  CHECK_FALSE(linked.guest.send(Message{frame(1, 1)}));
  CHECK_FALSE(linked.guest.send(Message{ending(1, BattleOutcome::Victory, {}, 0)}));
  // The host tells; it never asks.
  CHECK(linked.host.send(Message{frame(1, 1)}));
  CHECK(linked.host.send(Message{BattleRefused{.ask = 1}}));
  CHECK_FALSE(linked.host.send(
      Message{BattleAsk{.ask = 1, .mapId = "m", .enemyNpcs = {1}, .fighter = fighter()}}));
  CHECK_FALSE(linked.host.send(Message{act(1, BattleActionKind::Cheer)}));
  CHECK_FALSE(linked.host.send(Message{BattleOffer{.available = true, .fighter = fighter()}}));
}

TEST_CASE("a battle frame carries each partner's revive countdown, a foe's hidden HP bar, an "
          "ally that ran off and an item's target") {
  BattleFrame withCountdown = frame(3, 4);
  withCountdown.fighters.front().down = true;
  withCountdown.fighters.front().reviveSeconds = 7;
  withCountdown.fighters.back().hpBarShown = false;
  roundTrip(withCountdown);
  BattleFrame ranOff = frame(3, 5);
  ranOff.fighters.front().ranOff = true;
  roundTrip(ranOff);
  const auto rejects = [](const Message& message) {
    const auto decoded = decode(encode(message));
    CHECK_FALSE(decoded);
  };
  roundTrip(act(3, BattleActionKind::ThrowItem, 3, "meat"));
  rejects(act(3, BattleActionKind::ThrowItem, -1, "meat"));
  rejects(act(3, BattleActionKind::ThrowItem, static_cast<std::int32_t>(MaxBattleFighters) + 1,
              "meat"));
}

TEST_CASE("a battle's begin and frames carry the guests' HUD: moves, orders, gauge and plate") {
  BattleBegin begin{.battle = 4,
                    .starter = GuestPlayerId,
                    .ask = 2,
                    .mapId = "native_forest",
                    .enemyNpcs = {4},
                    .species = {"agumon", "kunemon", "gabumon"},
                    .fixedFight = false,
                    .allies = {HostPlayerId},
                    .folder = true,
                    .moves = {{"spit_fire", "", "sticky_net", "pepper_breath"},
                              {},
                              {"blue_blaster", "", "", ""}}};
  roundTrip(begin);
  BattleFrame hud = frame(4, 8);
  hud.fighters.front().order = 4;
  hud.fighters.front().stance = 2;
  hud.fighters.front().status = LastBattleStatus;
  hud.finisherProgress = 150;
  hud.finisherGoal = 200;
  hud.folder = fullPlate();
  roundTrip(hud);
  hud.folder = BattleFolderPlate{};
  roundTrip(hud);

  const auto rejects = [](const Message& message) {
    const auto decoded = decode(encode(message));
    CHECK_FALSE(decoded);
  };
  BattleBegin badBegin = begin;
  badBegin.moves.pop_back();
  rejects(badBegin);
  badBegin = begin;
  badBegin.moves.front().front() = std::string(65, 'm');
  rejects(badBegin);
  const auto withFighter = [&](auto change) {
    BattleFrame bad = frame(4, 8);
    change(bad.fighters.front());
    return Message{bad};
  };
  rejects(withFighter([](BattleFighterState& fighter) { fighter.order = LastBattleCommand + 1; }));
  rejects(withFighter([](BattleFighterState& fighter) { fighter.stance = LastStance + 1; }));
  rejects(withFighter([](BattleFighterState& fighter) { fighter.status = LastBattleStatus + 1; }));
  const auto withPlate = [](auto change) {
    BattleFrame bad = frame(4, 8);
    bad.folder = fullPlate();
    change(*bad.folder);
    return Message{bad};
  };
  rejects(withPlate([](BattleFolderPlate& plate) { plate.phase = LastOrderPhase + 1; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.phasePercent = 101; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.stance = LastStance + 1; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.active->slot = OrderSlots; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.target = MaxBattleFighters; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.queue.push_back({.slot = 1}); }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.queue.back().target = 9; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.notice->end = LastOrderEnd + 1; }));
  rejects(
      withPlate([](BattleFolderPlate& plate) { plate.notice->problem = LastOrderProblem + 1; }));
  rejects(withPlate([](BattleFolderPlate& plate) { plate.notice->by = OrderSlots; }));
  // A frame cut inside its plate, and a plate flag that is no flag.
  hud.folder = fullPlate();
  auto bytes = encode(Message{hud});
  bytes.pop_back();
  CHECK_FALSE(decode(bytes));
  bytes = encode(Message{frame(4, 8)});
  bytes.back() = 2;
  CHECK_FALSE(decode(bytes));
}

TEST_CASE("a guest takes a battle's spoils only when a battle could leave them") {
  BattleSpoils spoils;
  spoils.hp = 640;
  spoils.mp = 300;
  spoils.statGains = {12, 8, 3, 2, 1, 4};
  spoils.care = {2, -1, 5, 1};
  spoils.food = -10;
  spoils.livesLost = 1;
  spoils.elapsedMinutes = 3;
  spoils.counters = {4, 1, 0, 2};
  spoils.frames = 1800;
  CHECK(spoilsInRange(spoils));
  CHECK(spoilsInRange(BattleSpoils{}));

  const auto refused = [&](auto change) {
    BattleSpoils bad = spoils;
    change(bad);
    return !spoilsInRange(bad);
  };
  CHECK(refused([](BattleSpoils& bad) { bad.hp = 10'000; }));
  CHECK(refused([](BattleSpoils& bad) { bad.mp = -1; }));
  CHECK(refused([](BattleSpoils& bad) { bad.statGains[2] = 1'000'000; }));
  CHECK(refused([](BattleSpoils& bad) { bad.statGains[0] = -5; }));
  CHECK(refused([](BattleSpoils& bad) { bad.care[0] = 500; }));
  CHECK(refused([](BattleSpoils& bad) { bad.livesLost = -1; }));
  CHECK(refused([](BattleSpoils& bad) { bad.elapsedMinutes = 100'000; }));
  CHECK(refused([](BattleSpoils& bad) { bad.counters[1] = -3; }));
  CHECK(refused([](BattleSpoils& bad) { bad.frames = -1; }));
}
