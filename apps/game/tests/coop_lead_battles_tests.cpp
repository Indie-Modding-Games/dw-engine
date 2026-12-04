// Free roam's map leads run the battles of a map the host is not on (#450, coop-free-roam.md §13):
// over loopback links, a lead's battle reaches the other guest there through the host and its
// commands come back; a follower drops a battle whose lead went.

#include <dwe/game/field/field.hpp>
#include <dwe/net/loopback.hpp>
#include <dwe/scene/world.hpp>

#include <doctest/doctest.h>

#include <variant>
#include <vector>

#include "coop/battle_view/CoopLeadBattles.hpp"
#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/world/CoopWorld.hpp"
#include "packages/game/field/tests/fixture.hpp"

using namespace dwe::app;
namespace coop = dwe::game::coop;
using dwe::net::Millis;
using Part = CoopLeadBattles::Part;

namespace {

coop::Identity testIdentity() {
  return {.protocol = coop::ProtocolVersion, .gameVersion = "test", .contentHash = "content"};
}

// The host with two guests, each over its own loopback link.
struct ThreeGames {
  dwe::net::LoopbackNetwork toFirst{{}};
  dwe::net::LoopbackNetwork toSecond{{}};
  coop::CoopLink hostFirst = coop::CoopLink::host(toFirst.link(0), testIdentity());
  coop::CoopLink first = coop::CoopLink::guest(toFirst.link(1), testIdentity(), "One");
  coop::CoopLink hostSecond = coop::CoopLink::host(toSecond.link(0), testIdentity());
  coop::CoopLink second = coop::CoopLink::guest(toSecond.link(1), testIdentity(), "Two");
  NetworkFieldController controllers[4];
  CoopGameplayBridge hostToFirst{hostFirst, controllers[0]};
  CoopGameplayBridge firstBridge{first, controllers[1]};
  CoopGameplayBridge hostToSecond{hostSecond, controllers[2]};
  CoopGameplayBridge secondBridge{second, controllers[3]};
  CoopHostWorld host{"Host", "agumon"};
  CoopGuestWorld firstWorld{1};
  CoopGuestWorld secondWorld{2};
  dwe::scene::World world;
  dwe::game::field::Field field{world, dwe::game::field::testing::originalRules()};
  Millis now{0};

  ThreeGames() {
    pump();
    REQUIRE(first.phase() == coop::LinkPhase::Ready);
    REQUIRE(second.phase() == coop::LinkPhase::Ready);
    host.setRoam(coop::CoopRoam::Free);
    REQUIRE(host.join("One", "gabumon", now) == 1);
    REQUIRE(host.join("Two", "patamon", now) == 2);
    field.enterMapAt(dwe::game::field::testing::roomMap("room"),
                     {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F});
  }

  void pump() {
    for (int i = 0; i < 8; ++i) {
      toFirst.advance(Millis{1});
      toSecond.advance(Millis{1});
      now += Millis{1};
      hostToFirst.poll(toFirst.now());
      firstBridge.poll(toFirst.now());
      hostToSecond.poll(toSecond.now());
      secondBridge.poll(toSecond.now());
    }
  }

  // The host takes what reached it and sends its relays on; each guest takes the host's.
  void relay() {
    pump();
    for (const coop::Message& message : hostToFirst.drain(coop::MessageFeature::World)) {
      host.receive(1, message, now);
    }
    for (const coop::Message& message : hostToSecond.drain(coop::MessageFeature::World)) {
      host.receive(2, message, now);
    }
    for (const CoopOutgoing& out : host.tick(field, 1, std::nullopt, now)) {
      if (std::holds_alternative<coop::LeadBattle>(out.message)) {
        REQUIRE((out.to == 1 ? hostToFirst : hostToSecond).send(out.message));
      }
    }
    pump();
    for (const coop::Message& message : firstBridge.drain(coop::MessageFeature::World)) {
      firstWorld.receive(message);
    }
    for (const coop::Message& message : secondBridge.drain(coop::MessageFeature::World)) {
      secondWorld.receive(message);
    }
  }
};

CoopLeadBattles::Moment onCave(coop::PlayerId self, std::vector<coop::PlayerId> guests,
                               bool busy = false) {
  return {.self = self,
          .roamsFree = true,
          .map = "cave",
          .lead = 1,
          .hostHere = false,
          .shared = true,
          .guests = std::move(guests),
          .busy = busy,
          .waiting = busy};
}

} // namespace

TEST_CASE("a map lead's battle reaches the other guest there through the host, the lead's "
          "partner shown as the lead's, and its commands come back (#450)") {
  ThreeGames games;
  CoopLeadBattles lead;
  CoopLeadBattles follower;
  const CoopLeadBattles::Send toHostFromFirst = [&](const coop::Message& message) {
    return games.firstBridge.send(message);
  };
  const CoopLeadBattles::Send toHostFromSecond = [&](const coop::Message& message) {
    return games.secondBridge.send(message);
  };
  REQUIRE(lead.update(onCave(1, {2}), {}, games.now, toHostFromFirst) == Part::Lead);
  REQUIRE(follower.update(onCave(2, {1}), {}, games.now, toHostFromSecond) == Part::Follower);
  CHECK(follower.runner() == 1);
  const auto leadPeers = lead.peers();
  REQUIRE(leadPeers.size() == 1);
  CHECK(leadPeers.front().id == 2);

  // The lead's own battle, as the host's game would begin it: its partner first, the other's
  // beside it.
  REQUIRE(leadPeers.front().bridge->sendBattle(
      coop::BattleBegin{.battle = 1,
                        .starter = coop::HostPlayerId,
                        .mapId = "cave",
                        .enemyNpcs = {3},
                        .species = {"Agumon", "Kunemon", "Patamon"},
                        .allies = {2}}));
  games.relay();
  REQUIRE(follower.update(onCave(2, {1}), games.secondWorld.takeLeadBattles(), games.now,
                          toHostFromSecond) == Part::Follower);
  const auto followerPeers = follower.peers();
  REQUIRE(followerPeers.size() == 1);
  CHECK(followerPeers.front().id == 1);
  const auto shown = followerPeers.front().bridge->receiveBattle();
  REQUIRE(shown);
  const auto* begin = std::get_if<coop::BattleBegin>(&*shown);
  REQUIRE(begin != nullptr);
  CHECK(begin->starter == 1);
  CHECK(begin->allies == std::vector<coop::PlayerId>{2});

  REQUIRE(followerPeers.front().bridge->sendBattle(coop::BattleAction{
      .battle = 1, .kind = coop::BattleActionKind::ThrowItem, .value = 2, .item = "Meat"}));
  games.relay();
  REQUIRE(lead.update(onCave(1, {2}, true), games.firstWorld.takeLeadBattles(), games.now,
                      toHostFromFirst) == Part::Lead);
  const auto command = lead.peers().front().bridge->receiveBattle();
  REQUIRE(command);
  REQUIRE(std::holds_alternative<coop::BattleAction>(*command));
  CHECK(std::get<coop::BattleAction>(*command).value == 2);

  // The host relays a lead's battle only between two guests of a free-roam session.
  games.host.setRoam(coop::CoopRoam::Together);
  REQUIRE(followerPeers.front().bridge->sendBattle(coop::BattleAction{
      .battle = 1, .kind = coop::BattleActionKind::ThrowItem, .value = 3, .item = "Meat"}));
  games.relay();
  CHECK(games.firstWorld.takeLeadBattles().empty());
}

TEST_CASE("a follower drops the battle of a lead that went, and a game that runs no battles "
          "refuses an ask (#450)") {
  std::vector<coop::Message> sent;
  const CoopLeadBattles::Send send = [&](const coop::Message& message) -> dwe::core::Result<void> {
    sent.push_back(message);
    return {};
  };
  CoopLeadBattles follower;
  REQUIRE(follower.update(onCave(2, {1, 3}), {}, Millis{0}, send) == Part::Follower);
  // Waiting on its lead, it keeps following it whoever leads the map, while the lead answers.
  auto moment = onCave(2, {1, 3}, true);
  moment.lead = 3;
  CHECK(follower.update(moment, {}, Millis{500}, send) == Part::Follower);
  CHECK(follower.runner() == 1);
  CHECK_FALSE(follower.takeRunnerLost());
  // Word that waited behind a hitch of this game counts before the quiet does.
  CHECK(follower.update(moment,
                        {coop::LeadBattle{
                            .peer = 1,
                            .message = coop::BattleAction{.battle = 1,
                                                          .kind = coop::BattleActionKind::ThrowItem,
                                                          .value = 1,
                                                          .item = "Meat"}}},
                        Millis{1400}, send) == Part::Follower);
  CHECK_FALSE(follower.takeRunnerLost());
  // Quiet past LeadQuiet while another leads: the lead's game went.
  CHECK(follower.update(moment, {}, Millis{2500}, send) == Part::Follower);
  CHECK(follower.takeRunnerLost());
  CHECK(follower.runner() == 3);

  // A lead that left the session is lost at once; quiet past RunnerQuiet is too.
  CoopLeadBattles other;
  REQUIRE(other.update(onCave(2, {1}), {}, Millis{0}, send) == Part::Follower);
  CHECK(other.update(onCave(2, {1}, true), {}, Millis{9000}, send) == Part::Follower);
  CHECK_FALSE(other.takeRunnerLost());
  CHECK(other.update(onCave(2, {1}, true), {}, Millis{10500}, send) == Part::Follower);
  CHECK(other.takeRunnerLost());
  REQUIRE(other.update(onCave(2, {1}), {}, Millis{11000}, send) == Part::Follower);
  CHECK(other.update(onCave(2, {}, true), {}, Millis{11100}, send) == Part::None);
  CHECK(other.takeRunnerLost());

  // An ask reaching a game that is no lead (any more) is refused as not here: it runs where asked.
  CoopLeadBattles none;
  auto alone = onCave(1, {2});
  alone.shared = false;
  REQUIRE(none.update(alone,
                      {coop::LeadBattle{
                          .peer = 2,
                          .message = coop::BattleAsk{.ask = 4,
                                                     .mapId = "cave",
                                                     .enemyNpcs = {3},
                                                     .fighter = {.species = "Agumon",
                                                                 .hp = 400,
                                                                 .knownMoves = {"spit_fire"}}}}},
                      Millis{0}, send) == Part::None);
  REQUIRE(sent.size() == 1);
  const auto* refused = std::get_if<coop::LeadBattle>(&sent.front());
  REQUIRE(refused != nullptr);
  CHECK(refused->peer == 2);
  CHECK(std::get<coop::BattleRefused>(refused->message) ==
        coop::BattleRefused{.ask = 4, .reason = coop::BattleRefusal::NotHere});

  // A lead tells which guests left the session, for its battles to go on without them.
  CoopLeadBattles lead;
  REQUIRE(lead.update(onCave(1, {2, 3}), {}, Millis{0}, send) == Part::Lead);
  CHECK(lead.peers().size() == 2);
  CHECK(lead.update(onCave(1, {2}, true), {}, Millis{10}, send) == Part::Lead);
  CHECK(lead.takeGone() == std::vector<coop::PlayerId>{3});
  CHECK(lead.peers().size() == 1);
}
