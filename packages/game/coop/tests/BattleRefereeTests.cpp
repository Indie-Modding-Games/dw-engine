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

TEST_CASE("the referee runs one battle at a time and pulls the second player in as helper") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleAsk ask{.ask = 4, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()};
  const HostMoment free{.map = "forest", .guestHere = true};
  CHECK(referee.judge(ask, free).starts());
  CHECK(referee.judge(ask, HostMoment{.map = "beach", .guestHere = true}).refusal ==
        BattleRefusal::NotHere);
  // The host's own battle started first: the guest's ask is refused and the guest helps in it.
  const BattleBegin hosts =
      referee.begin(HostPlayerId, 0, "forest", {3}, {"gabumon", "kunemon"}, false);
  CHECK(hosts.battle == 1);
  CHECK(hosts.ask == 0);
  CHECK(referee.judge(ask, free).refusal == BattleRefusal::Busy);
  CHECK(referee.roleOf(HostPlayerId) == BattleRole::Starter);
  CHECK(referee.roleOf(GuestPlayerId) == BattleRole::Helper);
  // A helper throws its own items and cheers; it neither commands nor closes the end box.
  CHECK(referee.allows(GuestPlayerId, act(1, BattleActionKind::ThrowItem, 0, "meat")));
  CHECK(referee.allows(GuestPlayerId, act(1, BattleActionKind::Cheer)));
  CHECK_FALSE(referee.allows(GuestPlayerId, act(1, BattleActionKind::Command, 2)));
  CHECK_FALSE(referee.allows(GuestPlayerId, act(1, BattleActionKind::Order, 1)));
  CHECK_FALSE(referee.allows(GuestPlayerId, act(1, BattleActionKind::Stance, 1)));
  CHECK_FALSE(referee.allows(GuestPlayerId, act(1, BattleActionKind::CloseEnd)));
  CHECK_FALSE(referee.allows(GuestPlayerId, act(2, BattleActionKind::Cheer)));
  // A guest the referee does not know (not joined) is not heard.
  CHECK_FALSE(referee.allows(2, act(1, BattleActionKind::Cheer)));
  // The host's battle gives the guest nothing back.
  const auto ends = referee.end(BattleOutcome::Victory, {3}, 50, spoilsOf(GuestPlayerId));
  REQUIRE(ends.size() == 1);
  const BattleEnd& end = ends.front().end;
  CHECK(ends.front().to == GuestPlayerId);
  CHECK(end.battle == 1);
  CHECK(end.bits == 50);
  CHECK_FALSE(end.spoils);
  CHECK_FALSE(referee.running());
  CHECK(referee.end(BattleOutcome::Victory, {}, 0, {}).empty());
}

TEST_CASE("an ask the host cannot take yet waits for it instead of being refused (#413)") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleAsk ask{.ask = 4, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()};
  for (const HostMoment& held :
       {HostMoment{.map = "", .guestHere = true}, HostMoment{.map = "forest", .guestHere = false},
        HostMoment{.map = "forest", .guestHere = true, .battling = true},
        HostMoment{.map = "forest", .guestHere = true, .held = true}}) {
    const BattleAskVerdict verdict = referee.judge(ask, held);
    CHECK(verdict.waits);
    CHECK_FALSE(verdict.refusal);
  }
  CHECK(referee.wait(GuestPlayerId, ask, 100));
  CHECK(referee.wait(GuestPlayerId, ask, 100 + BattleAskWaitTicks - 1));
  REQUIRE(referee.waiting().size() == 1);
  CHECK(referee.waiting().front().ask.ask == ask.ask);

  // Taken once the host is free: the begin forgets the waiting ask, so it never starts twice.
  CHECK(referee.judge(ask, HostMoment{.map = "forest", .guestHere = true}).starts());
  static_cast<void>(
      referee.begin(GuestPlayerId, ask.ask, "forest", {2}, {"agumon", "kunemon"}, false));
  CHECK(referee.waiting().empty());
}

TEST_CASE("an ask that waits too long is refused as busy, and a guest leaving drops it (#413)") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleAsk ask{.ask = 4, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()};
  CHECK(referee.wait(GuestPlayerId, ask, 0));
  CHECK_FALSE(referee.wait(GuestPlayerId, ask, BattleAskWaitTicks));
  CHECK(referee.waiting().empty());

  // A newer ask replaces the older one and starts its own wait.
  CHECK(referee.wait(GuestPlayerId, ask, 0));
  const BattleAsk newer{.ask = 5, .mapId = "forest", .enemyNpcs = {3}, .fighter = fighter()};
  CHECK(referee.wait(GuestPlayerId, newer, BattleAskWaitTicks));
  REQUIRE(referee.waiting().size() == 1);
  CHECK(referee.waiting().front().ask.ask == newer.ask);

  referee.guestLeft(GuestPlayerId);
  CHECK(referee.waiting().empty());
}

TEST_CASE("an ask held by a dying partner waits and is refused for that reason") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleAsk ask{.ask = 4, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()};
  const BattleAskVerdict dying =
      referee.judge(ask, HostMoment{.map = "forest", .guestHere = true, .partnerDying = true});
  CHECK(dying.waits);
  CHECK_FALSE(dying.refusal);
  CHECK(dying.waitRefusal == BattleRefusal::PartnerDying);
  const BattleAskVerdict held =
      referee.judge(ask, HostMoment{.map = "forest", .guestHere = true, .held = true});
  CHECK(held.waitRefusal == BattleRefusal::Busy);
}

TEST_CASE("host and guest touching the same wild enemy on the host's map start one battle (#435)") {
  const BattleAsk ask{.ask = 4, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()};
  const HostMoment free{.map = "forest", .guestHere = true};
  {
    // The host touched it first: the guest's ask waits on the battle starting, then is refused
    // and the guest helps in the host's.
    BattleReferee referee;
    referee.guestJoined(GuestPlayerId);
    const HostMoment starting{.map = "forest", .guestHere = true, .battling = true};
    CHECK(referee.judge(ask, starting).waits);
    REQUIRE(referee.wait(GuestPlayerId, ask, 10));
    static_cast<void>(referee.begin(HostPlayerId, 0, "forest", {2}, {"agumon", "kunemon"}, false));
    REQUIRE(referee.waiting().size() == 1);
    CHECK(referee.judge(referee.waiting().front().ask, free).refusal == BattleRefusal::Busy);
    CHECK(referee.running()->starter == HostPlayerId);
    CHECK(referee.roleOf(GuestPlayerId) == BattleRole::Helper);
  }
  {
    // The guest's ask came first: that is the battle, and nothing else starts against the enemy.
    BattleReferee referee;
    referee.guestJoined(GuestPlayerId);
    referee.guestJoined(2);
    REQUIRE(referee.judge(ask, free).starts());
    static_cast<void>(
        referee.begin(GuestPlayerId, ask.ask, "forest", {2}, {"agumon", "kunemon"}, false));
    CHECK(referee.judge(ask, free).refusal == BattleRefusal::Busy);
    CHECK(referee
              .judge(BattleAsk{.ask = 9, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()},
                     free)
              .refusal == BattleRefusal::Busy);
    CHECK(referee.running()->starter == GuestPlayerId);
    CHECK(referee.roleOf(HostPlayerId) == BattleRole::Helper);
  }
}

TEST_CASE("a guest keeps its partner offered while its own ask waits on the host (#411)") {
  BattleMirror mirror;
  CHECK(mirror.partnerFree(true));
  CHECK_FALSE(mirror.partnerFree(false));
  const BattleAsk ask = mirror.ask("forest", {2}, false, false, fighter());
  CHECK(mirror.partnerFree(false));
  mirror.receive(forestBattle(2));
  CHECK(mirror.role() == BattleRole::Ally);
  CHECK_FALSE(mirror.partnerFree(true));
  static_cast<void>(ask);
}

TEST_CASE("the guest's battle takes its commands and gives its partner the spoils") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleBegin begin =
      referee.begin(GuestPlayerId, 7, "forest", {2, 5}, {"agumon", "a", "b"}, false);
  CHECK(begin.starter == GuestPlayerId);
  CHECK(begin.ask == 7);
  CHECK(referee.roleOf(GuestPlayerId) == BattleRole::Starter);
  CHECK(referee.roleOf(HostPlayerId) == BattleRole::Helper);
  CHECK(referee.allows(GuestPlayerId, act(begin.battle, BattleActionKind::Command, 8)));
  CHECK(referee.allows(GuestPlayerId, act(begin.battle, BattleActionKind::CloseEnd)));
  CHECK(referee.starterPresent());
  const auto ends = referee.end(BattleOutcome::Defeat, {}, 0, spoilsOf(GuestPlayerId));
  REQUIRE(ends.size() == 1);
  REQUIRE(ends.front().end.spoils);
  CHECK(ends.front().end.spoils->hp == 900);
}

TEST_CASE("a guest that drops mid-battle leaves its partner fighting on its own") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleBegin begin = referee.begin(GuestPlayerId, 1, "forest", {2}, {"agumon", "a"}, false);
  referee.guestLeft(GuestPlayerId);
  CHECK_FALSE(referee.starterPresent());
  // Nothing more of the guest counts, and nothing is sent to it.
  CHECK_FALSE(referee.allows(GuestPlayerId, act(begin.battle, BattleActionKind::Command, 2)));
  CHECK(referee.end(BattleOutcome::Victory, {2}, 30, spoilsOf(GuestPlayerId)).empty());
  // A host battle while the guest is away goes on with its starter there.
  referee.begin(HostPlayerId, 0, "forest", {2}, {"gabumon", "a"}, false);
  CHECK(referee.starterPresent());
  referee.guestJoined(GuestPlayerId);
  CHECK(referee.present(GuestPlayerId));
}

TEST_CASE("a duel's rival commands its own partner and ends with nothing at stake (#458)") {
  BattleReferee referee;
  referee.guestJoined(1);
  referee.guestJoined(2);
  referee.guestJoined(3);
  referee.receive(2, BattleOffer{.available = false, .fighter = fighter()});
  REQUIRE(referee.lastProfile(2));
  CHECK(referee.lastProfile(2)->species == "agumon");
  CHECK_FALSE(referee.offered(2));
  CHECK_FALSE(referee.lastProfile(3));

  const BattleBegin begin = referee.beginDuel(1, 2, 9, "forest", {"gabumon", "agumon"});
  CHECK(begin.starter == 1);
  CHECK(begin.ask == 9);
  CHECK(begin.duelRival == PlayerId{2});
  CHECK(begin.fixedFight);
  CHECK(begin.allies.empty());
  CHECK(begin.enemyNpcs == std::vector<std::int16_t>{allyFigureSlot(2)});
  REQUIRE(referee.running());
  CHECK(referee.running()->duelRival == PlayerId{2});
  CHECK(referee.roleOf(1) == BattleRole::Starter);
  CHECK(referee.roleOf(2) == BattleRole::Ally);
  CHECK(referee.roleOf(3) == BattleRole::Helper);
  CHECK(referee.allows(2, act(begin.battle, BattleActionKind::Command, 8)));

  BattleMirror rival{2};
  rival.receive(begin);
  CHECK(rival.role() == BattleRole::Ally);
  CHECK(rival.fighting() == std::vector<PlayerId>{1, 2});
  BattleMirror other{3};
  other.receive(begin);
  CHECK(other.role() == BattleRole::Helper);

  const auto ends = referee.end(BattleOutcome::Victory, {}, 0, {});
  CHECK(ends.size() == 3);
  for (const auto& addressed : ends) {
    CHECK_FALSE(addressed.end.spoils);
  }
  CHECK_FALSE(referee.running());
}

TEST_CASE("the host's own duel has no ask to answer") {
  BattleReferee referee;
  referee.guestJoined(1);
  const BattleBegin begin = referee.beginDuel(HostPlayerId, 1, 4, "forest", {"gabumon", "agumon"});
  CHECK(begin.starter == HostPlayerId);
  CHECK(begin.ask == 0);
  CHECK(begin.duelRival == PlayerId{1});
  CHECK(referee.roleOf(1) == BattleRole::Ally);
}

TEST_CASE("in free roam an ask from another map is the guest's own even while the host fights") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  static_cast<void>(referee.begin(HostPlayerId, 0, "forest", {3}, {"gabumon", "kunemon"}, false));
  const BattleAsk ask{.ask = 5, .mapId = "beach", .enemyNpcs = {2}, .fighter = fighter()};
  CHECK(referee.judge(ask, HostMoment{.map = "forest", .battling = true}).refusal ==
        BattleRefusal::Busy);
  CHECK(referee.judge(ask, HostMoment{.map = "forest", .battling = true, .roamsFree = true})
            .refusal == BattleRefusal::NotHere);
  // Another guest there already fights that enemy: no second battle with it.
  CHECK(referee.judge(ask, HostMoment{.map = "forest", .roamsFree = true, .enemiesTaken = true})
            .refusal == BattleRefusal::Busy);
  // On the host's own map the running battle still comes first.
  const BattleAsk here{.ask = 6, .mapId = "forest", .enemyNpcs = {4}, .fighter = fighter()};
  CHECK(referee.judge(here, HostMoment{.map = "forest", .guestHere = true, .roamsFree = true})
            .refusal == BattleRefusal::Busy);
}

TEST_CASE("a guest whose species is not alike in every game fights on its own") {
  BattleReferee referee;
  referee.guestJoined(GuestPlayerId);
  const BattleAsk ask{.ask = 4, .mapId = "forest", .enemyNpcs = {2}, .fighter = fighter()};
  HostMoment moment{.map = "forest", .guestHere = true, .apart = true};
  const BattleAskVerdict verdict = referee.judge(ask, moment);
  CHECK(verdict.refusal == BattleRefusal::Apart);
  CHECK_FALSE(verdict.waits);
  // The host busy does not matter to a battle that is not its own.
  moment.battling = true;
  CHECK(referee.judge(ask, moment).refusal == BattleRefusal::Apart);
  // An enemy that another player fights is not fought twice.
  moment.enemiesTaken = true;
  CHECK(referee.judge(ask, moment).refusal == BattleRefusal::Busy);
  // Alike again: the host runs it.
  CHECK(referee.judge(ask, HostMoment{.map = "forest", .guestHere = true}).starts());
}

TEST_CASE("a map lead's battle shows its partner as that lead's to the others") {
  constexpr PlayerId lead = 2;
  LeadBattleMessage begin = BattleBegin{.battle = 1,
                                        .starter = HostPlayerId,
                                        .mapId = "cave",
                                        .enemyNpcs = {4},
                                        .species = {"Kunemon"},
                                        .allies = {3, HostPlayerId}};
  swapBattlePlayers(begin, HostPlayerId, lead);
  CHECK(std::get<BattleBegin>(begin).starter == lead);
  CHECK(std::get<BattleBegin>(begin).allies == std::vector<PlayerId>{3, lead});
  LeadBattleMessage frame = BattleFrame{
      .battle = 1,
      .menu = {1, 2, 8},
      .fighters = {{.hp = 400, .maxHp = 400}},
      .figures = {{.slot = PartnerFigureSlot}, {.slot = allyFigureSlot(HostPlayerId)}, {.slot = 4}},
      .throws = {{.serial = 1, .thrower = HostPlayerId, .item = "Meat"},
                 {.serial = 2, .thrower = 3, .item = "Meat"}}};
  swapBattlePlayers(frame, HostPlayerId, lead);
  const auto& swapped = std::get<BattleFrame>(frame);
  CHECK(swapped.figures[0].slot == PartnerFigureSlot);
  CHECK(swapped.figures[1].slot == allyFigureSlot(lead));
  CHECK(swapped.figures[2].slot == 4);
  CHECK(swapped.throws[0].thrower == lead);
  CHECK(swapped.throws[1].thrower == 3);
  swapBattlePlayers(frame, HostPlayerId, lead);
  CHECK(std::get<BattleFrame>(frame).figures[1].slot == allyFigureSlot(HostPlayerId));
}
