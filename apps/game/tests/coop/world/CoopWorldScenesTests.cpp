// The shared world under battles and scenes: who is here for a battle, rebirth and the scenes'
// clips.

#include <doctest/doctest.h>

#include "CoopWorldSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world;

TEST_CASE("shared battles see a player here only on this map and not between maps (#351)") {
  HostSession session;
  // The host: its authority puts the guest on the host's map.
  const auto here = session.host.authority().playersOn(session.field.mapId());
  CHECK(coopPlayerHere(session.field, here, coop::GuestPlayerId));
  CHECK(coopPlayerHere(session.field, here, coop::HostPlayerId));
  CHECK_FALSE(coopPlayerHere(session.field, here, 2));
  // A list for another map, or a field on its way to one, has nobody here.
  CHECK_FALSE(coopPlayerHere(session.field, session.host.authority().playersOn("next"),
                             coop::GuestPlayerId));
  session.field.startScriptedMapChange(
      {.map = "next", .exit = 0, .trigger = 0, .arrivalSection = std::nullopt}, true);
  CHECK_FALSE(coopPlayerHere(session.field, here, coop::GuestPlayerId));
}

TEST_CASE("a guest that walks to another map under a battle is no longer here for it, though the "
          "authority keeps its pose until it is put back") {
  HostSession session;
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 500, 0), Millis{50});
  CHECK(coopPlayerHere(session.field, session.host.playersOn("room"), coop::GuestPlayerId));
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 0, 0, "next"),
                       Millis{100});
  CHECK(std::ranges::contains(session.host.authority().playersOn("room"), coop::GuestPlayerId));
  CHECK_FALSE(coopPlayerHere(session.field, session.host.playersOn("room"), coop::GuestPlayerId));
  CHECK(coopPlayerHere(session.field, session.host.playersOn("room"), coop::HostPlayerId));
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 520, 0),
                       Millis{150});
  CHECK(coopPlayerHere(session.field, session.host.playersOn("room"), coop::GuestPlayerId));
}

TEST_CASE(
    "a guest's partner dies and is reborn on its wake map, then follows the host and fights") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK_FALSE(guest.apply(field, false));
  coop::BattleMirror mirror{coop::GuestPlayerId};
  coop::BattleReferee referee;
  referee.guestJoined(coop::GuestPlayerId);
  const std::array<coop::PlayerId, 1> here{coop::GuestPlayerId};
  const coop::BattleFighterProfile fighter{};
  const coop::BattleAsk ask = mirror.ask("room", {0}, false, false, fighter);
  const auto judged = [&] {
    return referee.judge(
        ask,
        {.map = "room", .guestHere = true, .battling = false, .held = referee.partnerDying(here)});
  };

  // The death's scene takes the guest to its own wake map; the host sends it back to the group's.
  bool held = dwe::app::deathHoldsWakeMap(false, true, true);
  referee.receive(coop::GuestPlayerId, *mirror.offer(false, fighter, true));
  field.enterMapAt(roomMap("wake"), at(0.0F, 0.0F));
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 2,
                                       .mapId = "room",
                                       .exit = 1,
                                       .x = 100,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK(referee.partnerDying(here));
  CHECK_FALSE(judged().starts());
  // The scene, then the egg box and the rebirth the story's script plays: the guest stays.
  for (const bool scene : {true, true, false, false}) {
    held = dwe::app::deathHoldsWakeMap(held, scene, true);
    REQUIRE(held);
    CHECK_FALSE(guest.apply(field, held));
    CHECK_FALSE(guest.report(field, held, 30));
    CHECK(field.mapId() == "wake");
  }

  // Reborn and the script over: it follows the host, its offer no longer holds the battles.
  held = dwe::app::deathHoldsWakeMap(held, false, false);
  CHECK_FALSE(held);
  referee.receive(coop::GuestPlayerId, *mirror.offer(true, fighter, false));
  CHECK_FALSE(referee.partnerDying(here));
  const auto back = guest.apply(field, held);
  REQUIRE(back);
  CHECK(back->map == "room");
  field.enterMapAt(roomMap("room"), back->at);
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 33);
  REQUIRE(state);
  CHECK(state->epoch == 2);
  CHECK(judged().starts());
}

TEST_CASE("a guest reports what its own scenes play on its player and partner (#456)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  CHECK_FALSE(guest.apply(field, false));
  // The partner eats (a scene's clip), the player holds a rod.
  const CoopSceneClips eating{.player = dwe::game::field::PlayedClip{.clip = 0x21, .starts = 2},
                              .partner = dwe::game::field::PlayedClip{.clip = 0x0B, .starts = 5}};
  const auto state = guest.report(field, false, 6, false, eating);
  REQUIRE(state);
  REQUIRE(state->action);
  CHECK(*state->action == coop::ActionClip{.clip = 0x21, .starts = 2});
  REQUIRE(state->partner);
  REQUIRE(state->partner->action);
  CHECK(*state->partner->action == coop::ActionClip{.clip = 0x0B, .starts = 5});
  // Without a scene's clip, none.
  const auto idle = guest.report(field, false, 12);
  REQUIRE(idle);
  CHECK_FALSE(idle->action);
  CHECK_FALSE(idle->partner->action);
}

TEST_CASE("the host's snapshot carries its own scenes' clips, a script's first (#456)") {
  HostSession session;
  const CoopSceneClips praised{.player = std::nullopt,
                               .partner = dwe::game::field::PlayedClip{.clip = 0x13, .starts = 1}};
  auto snapshot = makeCoopSnapshot(session.field, "room", 1, 0, {}, praised);
  REQUIRE(snapshot);
  const auto partner =
      std::ranges::find(snapshot->entities, std::uint16_t{2}, &coop::EntityState::networkId);
  REQUIRE(partner != snapshot->entities.end());
  CHECK(partner->action == coop::ActionClip{.clip = 0x13, .starts = 1});
  CHECK_FALSE(snapshot->entities.front().action);
  CHECK(coopActionOf(dwe::game::field::PlayedClip{.clip = 4, .starts = 1},
                     dwe::game::field::PlayedClip{.clip = 0x13, .starts = 1}) ==
        coop::ActionClip{.clip = 4, .starts = 1});
}
