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

TEST_CASE("a co-op battle runs over the link from the guest's ask to its end") {
  Linked linked;
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  BattleMirror mirror;
  const auto deliverToHost = [&]() -> std::optional<Message> {
    linked.guest.poll(linked.network.now());
    linked.network.advance(net::Millis{1});
    linked.host.poll(linked.network.now());
    return linked.host.receive();
  };
  const auto deliverToGuest = [&]() -> std::optional<Message> {
    linked.host.poll(linked.network.now());
    linked.network.advance(net::Millis{1});
    linked.guest.poll(linked.network.now());
    return linked.guest.receive();
  };

  REQUIRE(linked.guest.send(Message{mirror.ask("forest", {2}, false, false, fighter())}));
  const auto asked = deliverToHost();
  REQUIRE(asked);
  const auto& ask = std::get<BattleAsk>(*asked);
  CHECK(ask.fighter == fighter());
  REQUIRE(referee.judge(ask, HostMoment{.map = "forest", .guestHere = true}).starts());
  const BattleBegin begin = referee.begin(GuestPlayerId, ask.ask, ask.mapId, ask.enemyNpcs,
                                          {ask.fighter.species, "kunemon"}, ask.fixedFight);
  REQUIRE(linked.host.send(Message{begin}));
  REQUIRE(linked.host.send(Message{frame(begin.battle, 1)}));
  for (int i = 0; i < 2; ++i) {
    const auto told = deliverToGuest();
    REQUIRE(told);
    std::visit(
        [&](const auto& body) {
          using T = std::decay_t<decltype(body)>;
          if constexpr (std::is_same_v<T, BattleBegin> || std::is_same_v<T, BattleFrame>) {
            mirror.receive(body);
          }
        },
        *told);
  }
  REQUIRE(mirror.takeBegan());
  REQUIRE(mirror.frame());

  const auto command = mirror.action(BattleActionKind::Command, 2);
  REQUIRE(command);
  REQUIRE(linked.guest.send(Message{*command}));
  const auto acted = deliverToHost();
  REQUIRE(acted);
  CHECK(referee.allows(GuestPlayerId, std::get<BattleAction>(*acted)));

  const auto ends = referee.end(BattleOutcome::Victory, {2}, 40, spoilsOf(GuestPlayerId));
  REQUIRE(ends.size() == 1);
  REQUIRE(linked.host.send(Message{ends.front().end}));
  const auto ended = deliverToGuest();
  REQUIRE(ended);
  mirror.receive(std::get<BattleEnd>(*ended));
  const auto taken = mirror.takeEnded();
  REQUIRE(taken);
  REQUIRE(taken->spoils);
  CHECK(*taken->spoils == spoils());
}

TEST_CASE("both partners fight: the begin names the allies and their figures travel") {
  roundTrip(BattleOffer{.available = true, .fighter = fighter()});
  roundTrip(BattleOffer{.available = false, .fighter = fighter()});
  roundTrip(BattleBegin{.battle = 11,
                        .starter = HostPlayerId,
                        .ask = 0,
                        .mapId = "native_forest",
                        .enemyNpcs = {4},
                        .species = {"agumon", "goburimon", "gabumon"},
                        .fixedFight = false,
                        .allies = {GuestPlayerId}});
  BattleFrame withAlly = frame(11, 3);
  withAlly.figures.push_back({.slot = allyFigureSlot(GuestPlayerId), .x = 10, .z = 20});
  roundTrip(withAlly);
  BattleSpoils ranOff = spoils();
  ranOff.departure = 1;
  roundTrip(ending(11, BattleOutcome::Victory, {}, 50, ranOff));

  const auto rejects = [](const Message& message) {
    const auto decoded = decode(encode(message));
    CHECK_FALSE(decoded);
  };
  // An ally that is the starter, or without its species.
  rejects(BattleBegin{.battle = 1,
                      .starter = HostPlayerId,
                      .mapId = "m",
                      .enemyNpcs = {1},
                      .species = {"a", "b", "c"},
                      .fixedFight = false,
                      .allies = {HostPlayerId}});
  rejects(BattleBegin{.battle = 1,
                      .starter = HostPlayerId,
                      .mapId = "m",
                      .enemyNpcs = {1},
                      .species = {"a", "b"},
                      .fixedFight = false,
                      .allies = {GuestPlayerId}});
  // A figure below the last player's ally slot, a departure past knocked out.
  BattleFrame low = frame(11, 4);
  low.figures.push_back({.slot = static_cast<std::int16_t>(LowestFigureSlot - 1)});
  rejects(low);
  BattleSpoils unknown = spoils();
  unknown.departure = 3;
  rejects(ending(11, BattleOutcome::Victory, {}, 0, unknown));
}

TEST_CASE("the guest's partner joins the host's battle when it offers it, and commands it") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  CHECK_FALSE(referee.offered(GuestPlayerId));
  referee.receive(GuestPlayerId, BattleOffer{.available = true, .fighter = fighter()});
  REQUIRE(referee.offered(GuestPlayerId));
  CHECK(referee.offered(GuestPlayerId)->species == "agumon");
  referee.receive(GuestPlayerId, BattleOffer{.available = false, .fighter = fighter()});
  CHECK_FALSE(referee.offered(GuestPlayerId));

  const BattleBegin begin = referee.begin(HostPlayerId, 0, "forest", {2},
                                          {"gabumon", "a", "agumon"}, false, {GuestPlayerId});
  CHECK(begin.allies == std::vector<PlayerId>{GuestPlayerId});
  CHECK(referee.roleOf(GuestPlayerId) == BattleRole::Ally);
  CHECK(referee.roleOf(HostPlayerId) == BattleRole::Starter);
  // An ally commands its own partner and helps; the end box is the starter's.
  CHECK(referee.allows(GuestPlayerId, act(begin.battle, BattleActionKind::Command, 8)));
  CHECK(referee.allows(GuestPlayerId, act(begin.battle, BattleActionKind::Cheer)));
  CHECK_FALSE(referee.allows(GuestPlayerId, act(begin.battle, BattleActionKind::CloseEnd)));
  const auto ends = referee.end(BattleOutcome::Victory, {2}, 40, spoilsOf(GuestPlayerId));
  REQUIRE(ends.size() == 1);
  REQUIRE(ends.front().end.spoils);

  // A guest that leaves takes its offer with it.
  referee.receive(GuestPlayerId, BattleOffer{.available = true, .fighter = fighter()});
  referee.guestLeft(GuestPlayerId);
  CHECK_FALSE(referee.offered(GuestPlayerId));
}

// apps/docs/architecture/coop-combat.md §4.1: every guest there and free fights as an ally.
TEST_CASE("every guest there joins as an ally and gets only its own spoils") {
  BattleReferee referee;
  for (PlayerId guest = GuestPlayerId; validPlayer(guest); ++guest) {
    referee.guestJoined(guest);
    BattleFighterProfile offered = fighter();
    offered.species = "guest_" + std::to_string(guest);
    referee.receive(guest, BattleOffer{.available = true, .fighter = offered});
  }
  CHECK(referee.guests() == std::vector<PlayerId>{1, 2, 3});
  REQUIRE(referee.offered(3));
  CHECK(referee.offered(3)->species == "guest_3");
  // Player 2 started it; the host's partner and the other guests' fight beside its own.
  const BattleBegin begin =
      referee.begin(2, 9, "forest", {4}, {"a", "foe", "b", "c", "d"}, false, {HostPlayerId, 1, 3});
  CHECK(begin.starter == 2);
  CHECK(begin.ask == 9);
  CHECK(referee.roleOf(2) == BattleRole::Starter);
  CHECK(referee.roleOf(1) == BattleRole::Ally);
  CHECK(referee.roleOf(3) == BattleRole::Ally);
  CHECK(referee.roleOf(HostPlayerId) == BattleRole::Ally);
  for (PlayerId guest = GuestPlayerId; validPlayer(guest); ++guest) {
    CHECK(referee.allows(guest, act(begin.battle, BattleActionKind::Command, 2)));
  }
  CHECK(referee.allows(2, act(begin.battle, BattleActionKind::CloseEnd)));
  CHECK_FALSE(referee.allows(3, act(begin.battle, BattleActionKind::CloseEnd)));
  // Player 3 drops mid-battle: its partner fights on, it hears nothing more.
  referee.guestLeft(3);
  CHECK_FALSE(referee.allows(3, act(begin.battle, BattleActionKind::Cheer)));
  CHECK_FALSE(referee.offered(3));
  std::vector<std::pair<PlayerId, BattleSpoils>> spoiled;
  for (PlayerId guest = GuestPlayerId; validPlayer(guest); ++guest) {
    BattleSpoils own = spoils();
    own.hp = 100 * guest;
    spoiled.emplace_back(guest, own);
  }
  const auto ends = referee.end(BattleOutcome::Victory, {4}, 40, spoiled);
  REQUIRE(ends.size() == 2);
  CHECK(ends[0].to == 1);
  CHECK(ends[1].to == 2);
  REQUIRE(ends[0].end.spoils);
  REQUIRE(ends[1].end.spoils);
  CHECK(ends[0].end.spoils->hp == 100);
  CHECK(ends[1].end.spoils->hp == 200);
  CHECK(ends[0].end.bits == 40);
}

TEST_CASE("a battle frame carries the items thrown, and the guest gets them over the link") {
  BattleFrame thrown = frame(5, 9);
  thrown.throws = {{.serial = 3,
                    .thrower = 2,
                    .item = "meat",
                    .stage = BattleThrowStage::Flight,
                    .x = -300,
                    .z = 1200,
                    .height = 250,
                    .target = 4},
                   {.serial = 2,
                    .thrower = HostPlayerId,
                    .item = "medicine",
                    .stage = BattleThrowStage::Landed,
                    .x = 0,
                    .z = 0,
                    .height = 0,
                    .target = 0}};
  roundTrip(thrown);
  const auto rejects = [](BattleFrame bad) {
    const auto decoded = decode(encode(Message{std::move(bad)}));
    CHECK_FALSE(decoded);
  };
  BattleFrame bad = thrown;
  bad.throws.front().thrower = MaxPlayers;
  rejects(bad);
  bad = thrown;
  bad.throws.front().item.clear();
  rejects(bad);
  bad = thrown;
  bad.throws.front().target = MaxBattleFighters;
  rejects(bad);
  bad = thrown;
  bad.throws.assign(MaxBattleThrows + 1, thrown.throws.front());
  rejects(bad);
  auto bytes = encode(Message{frame(5, 9)});
  bytes.back() = 1;
  CHECK_FALSE(decode(bytes));
  BattleFrame full = fullFrame();
  full.finisherProgress = 0xFFFF;
  full.finisherGoal = 0xFFFF;
  full.throws.assign(MaxBattleThrows, {.serial = 0xFFFF,
                                       .thrower = 3,
                                       .item = std::string(64, 'i'),
                                       .stage = BattleThrowStage::Hand,
                                       .x = -999'999,
                                       .z = 999'999,
                                       .height = 999'999,
                                       .target = 6});
  CHECK(encode(Message{full}).size() + 1 <= net::MaxDatagram);
  roundTrip(full);
  Linked linked;
  REQUIRE(linked.host.send(Message{thrown}));
  linked.pump();
  CHECK(linked.guest.receive() == std::optional<Message>{Message{thrown}});
}

TEST_CASE("at the end box the allies and helpers wait on the starter, who alone closes it") {
  const BattleBegin begin{.battle = 6,
                          .starter = HostPlayerId,
                          .ask = 0,
                          .mapId = "forest",
                          .enemyNpcs = {2},
                          .species = {"gabumon", "kunemon", "agumon"},
                          .fixedFight = false,
                          .allies = {GuestPlayerId}};
  BattleMirror ally;
  BattleMirror helper{3};
  for (BattleMirror* mirror : {&ally, &helper}) {
    mirror->receive(begin);
    CHECK_FALSE(mirror->waitingFor());
    BattleFrame fight = frame(6, 1);
    mirror->receive(fight);
    CHECK_FALSE(mirror->waitingFor());
    BattleFrame end = frame(6, 2);
    end.phase = BattlePhase::End;
    mirror->receive(end);
    CHECK(mirror->waitingFor() == HostPlayerId);
    CHECK_FALSE(mirror->action(BattleActionKind::CloseEnd));
    mirror->receive(ending(6));
    CHECK_FALSE(mirror->waitingFor());
  }

  BattleMirror starter;
  const BattleAsk ask = starter.ask("forest", {2}, false, false, fighter());
  starter.receive(BattleBegin{.battle = 7,
                              .starter = GuestPlayerId,
                              .ask = ask.ask,
                              .mapId = "forest",
                              .enemyNpcs = {2},
                              .species = {"agumon", "kunemon"},
                              .fixedFight = false,
                              .allies = {}});
  BattleFrame end = frame(7, 1);
  end.phase = BattlePhase::End;
  starter.receive(end);
  CHECK_FALSE(starter.waitingFor());
  CHECK(starter.action(BattleActionKind::CloseEnd));
}
