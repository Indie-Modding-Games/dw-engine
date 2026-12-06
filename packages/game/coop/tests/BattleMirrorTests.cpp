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

TEST_CASE("the mirror follows the host's battle and keeps only the newest frame") {
  BattleMirror mirror;
  const BattleAsk ask = mirror.ask("forest", {2}, false, true, fighter());
  CHECK(ask.ask == 1);
  CHECK(ask.predefined);
  CHECK(mirror.pendingAsk() == 1U);
  CHECK_FALSE(mirror.action(BattleActionKind::Cheer));

  // The host's own battle began first: the guest watches it as its helper, and its ask is
  // refused afterwards.
  mirror.receive(BattleBegin{.battle = 3,
                             .starter = HostPlayerId,
                             .ask = 0,
                             .mapId = "forest",
                             .enemyNpcs = {4},
                             .species = {"gabumon", "kunemon"},
                             .fixedFight = false,
                             .allies = {}});
  REQUIRE(mirror.takeBegan());
  CHECK(mirror.pendingAsk() == 1U);
  CHECK(mirror.role() == BattleRole::Helper);
  CHECK(mirror.action(BattleActionKind::ThrowItem, 0, "meat"));
  CHECK_FALSE(mirror.action(BattleActionKind::Command, 2));
  mirror.receive(BattleRefused{.ask = 9, .reason = BattleRefusal::Busy});
  CHECK_FALSE(mirror.takeRefused());
  mirror.receive(BattleRefused{.ask = 1, .reason = BattleRefusal::Busy});
  const auto refused = mirror.takeRefused();
  REQUIRE(refused);
  CHECK(refused->reason == BattleRefusal::Busy);
  CHECK_FALSE(mirror.pendingAsk());

  mirror.receive(frame(3, 10));
  mirror.receive(frame(3, 8));
  mirror.receive(frame(2, 50));
  REQUIRE(mirror.frame());
  CHECK(mirror.frame()->frame == 10);
  mirror.receive(frame(3, 11));
  CHECK(mirror.frame()->frame == 11);

  // An end for another battle changes nothing; the host's battle's end brings no spoils.
  mirror.receive(ending(2, BattleOutcome::Victory, {}, 0));
  CHECK_FALSE(mirror.takeEnded());
  mirror.receive(ending(3, BattleOutcome::Victory, std::vector<std::int16_t>{4}, 0, spoils()));
  const auto ended = mirror.takeEnded();
  REQUIRE(ended);
  CHECK_FALSE(ended->spoils);
  CHECK(ended->leftMap == std::vector<std::int16_t>{4});
  CHECK_FALSE(mirror.running());
  CHECK_FALSE(mirror.frame());
}

TEST_CASE("the guest's own battle answers its ask and brings its spoils") {
  BattleMirror mirror;
  const BattleAsk ask = mirror.ask("forest", {2}, false, false, fighter());
  mirror.receive(BattleBegin{.battle = 5,
                             .starter = GuestPlayerId,
                             .ask = ask.ask,
                             .mapId = "forest",
                             .enemyNpcs = {2},
                             .species = {"agumon", "kunemon"},
                             .fixedFight = false,
                             .allies = {}});
  CHECK_FALSE(mirror.pendingAsk());
  CHECK(mirror.role() == BattleRole::Starter);
  const auto command = mirror.action(BattleActionKind::Command, 8);
  REQUIRE(command);
  CHECK(command->battle == 5);
  mirror.receive(ending(5, BattleOutcome::Victory, {}, 0, spoils()));
  const auto ended = mirror.takeEnded();
  REQUIRE(ended);
  REQUIRE(ended->spoils);
  CHECK(ended->spoils->learnedMoves == std::vector<std::string>{"heat_laser"});
}

TEST_CASE("the host leaving drops the guest's ask and battle") {
  BattleMirror mirror;
  const BattleAsk ask = mirror.ask("forest", {2}, false, false, fighter());
  const BattleMirror::Dropped asked = mirror.hostLeft();
  CHECK(asked.ask == ask.ask);
  CHECK_FALSE(asked.battle);

  mirror.receive(BattleBegin{.battle = 1,
                             .starter = HostPlayerId,
                             .mapId = "forest",
                             .enemyNpcs = {2},
                             .species = {"gabumon", "kunemon"},
                             .fixedFight = false,
                             .allies = {}});
  const BattleMirror::Dropped fighting = mirror.hostLeft();
  CHECK_FALSE(fighting.ask);
  CHECK(fighting.battle);
  CHECK_FALSE(mirror.running());
  CHECK_FALSE(mirror.takeBegan());
}

TEST_CASE("the mirror sends its offer only when it changes, and knows it is an ally") {
  BattleMirror mirror;
  REQUIRE(mirror.offer(true, fighter()));
  CHECK_FALSE(mirror.offer(true, fighter()));
  BattleFighterProfile hurt = fighter();
  hurt.hp = 10;
  REQUIRE(mirror.offer(true, hurt));
  REQUIRE(mirror.offer(false, hurt));
  CHECK_FALSE(mirror.offer(false, hurt));

  mirror.receive(forestBattle(4));
  CHECK(mirror.role() == BattleRole::Ally);
  CHECK(mirror.action(BattleActionKind::Command, 2));
  CHECK_FALSE(mirror.action(BattleActionKind::CloseEnd));
  mirror.receive(ending(4, BattleOutcome::Victory, {}, 0, spoils()));
  const auto ended = mirror.takeEnded();
  REQUIRE(ended);
  // Its partner fought: the spoils are its own.
  CHECK(ended->spoils);
  // The host gone, the offer is sent again on the next link.
  static_cast<void>(mirror.hostLeft());
  CHECK(mirror.offer(false, hurt));
}

TEST_CASE("a guest's offer says while its partner dies, and the host holds the battles meanwhile") {
  BattleMirror mirror;
  REQUIRE(mirror.offer(false, fighter()));
  const auto dying = mirror.offer(false, fighter(), true);
  REQUIRE(dying);
  CHECK(dying->partnerDying);
  CHECK_FALSE(mirror.offer(false, fighter(), true));
  roundTrip(*dying);
  auto bytes = encode(Message{*dying});
  bytes.back() = 2;
  CHECK_FALSE(decode(bytes));

  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  referee.guestJoined(GuestPlayerId + 1);
  const std::array<PlayerId, 2> both{GuestPlayerId, GuestPlayerId + 1};
  referee.receive(GuestPlayerId + 1, BattleOffer{.available = true, .fighter = fighter()});
  CHECK_FALSE(referee.partnerDying(both));
  referee.receive(GuestPlayerId, *dying);
  CHECK(referee.partnerDying(both));
  CHECK_FALSE(referee.partnerDying(std::array<PlayerId, 1>{GuestPlayerId + 1}));
  // Reborn, or gone: it holds nothing any more.
  referee.receive(GuestPlayerId, *mirror.offer(true, fighter()));
  CHECK_FALSE(referee.partnerDying(both));
  referee.receive(GuestPlayerId, *dying);
  referee.guestLeft(GuestPlayerId);
  CHECK_FALSE(referee.partnerDying(both));
}

TEST_CASE("a guest that is not in the battle helps; its mirror knows its own id") {
  BattleMirror mirror{3};
  CHECK(mirror.self() == 3);
  mirror.receive(forestBattle(2));
  CHECK(mirror.role() == BattleRole::Helper);
  CHECK_FALSE(mirror.action(BattleActionKind::Command, 2));
  CHECK(mirror.action(BattleActionKind::ThrowItem, 0, "meat"));
  mirror.receive(ending(2, BattleOutcome::Victory, {}, 0, spoils()));
  const auto ended = mirror.takeEnded();
  REQUIRE(ended);
  CHECK_FALSE(ended->spoils);
  // Its own ask's begin makes it the starter.
  const BattleAsk ask = mirror.ask("forest", {2}, false, false, fighter());
  mirror.receive(BattleBegin{.battle = 3,
                             .starter = 3,
                             .ask = ask.ask,
                             .mapId = "forest",
                             .enemyNpcs = {2},
                             .species = {"agumon", "kunemon"},
                             .fixedFight = false,
                             .allies = {}});
  CHECK(mirror.role() == BattleRole::Starter);
  CHECK_FALSE(mirror.pendingAsk());
}
