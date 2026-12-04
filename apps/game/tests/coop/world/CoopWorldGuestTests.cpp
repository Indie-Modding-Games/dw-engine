// A guest's side of the shared world: the host's corrections, «Go to», resets, zones and the
// roster.

#include <doctest/doctest.h>

#include "CoopWorldSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world;

TEST_CASE("a guest follows the host's corrections and reports with their epoch") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  // Nothing to report before the host placed it.
  CHECK_FALSE(guest.report(field, false, 3));

  // Same map: a place at once, then the reports carry epoch 1.
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 1,
                                       .mapId = "room",
                                       .exit = std::nullopt,
                                       .x = 400,
                                       .y = 0,
                                       .z = -200,
                                       .yaw = 0});
  // Another player's correction is not this guest's.
  guest.receive(coop::PlayerCorrection{.player = 2,
                                       .epoch = 9,
                                       .mapId = "far",
                                       .exit = std::nullopt,
                                       .x = 0,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  const auto place = guest.apply(field, false);
  REQUIRE(place);
  CHECK(place->map == "room");
  CHECK(place->at.position == glm::vec3{400.0F, 0.0F, -200.0F});
  field.placeAt(field.playerEntity(), place->at.position, place->at.yaw);
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 6);
  REQUIRE(state);
  CHECK(state->epoch == 1);
  CHECK(state->x == 400);
  CHECK(state->mapId == "room");
  CHECK_FALSE(guest.report(field, false, 7));

  // Another map: a map change there, no reports on the way or from the old map (#356).
  guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                       .epoch = 2,
                                       .mapId = "next",
                                       .exit = 1,
                                       .x = 100,
                                       .y = 0,
                                       .z = 0,
                                       .yaw = 0});
  // The zone notice comes first, and the move waits for its lead.
  for (std::uint32_t tick = 0; tick < CoopZoneLeadTicks; ++tick) {
    REQUIRE_FALSE(guest.apply(field, false));
    CHECK(guest.leadingToZone());
    CHECK_FALSE(guest.report(field, false, 9));
  }
  const auto zone = guest.takeZoneChange();
  REQUIRE(zone);
  CHECK(zone->map == "next");
  CHECK(zone->epoch == 2);
  CHECK_FALSE(guest.takeZoneChange());
  const auto change = guest.apply(field, false);
  REQUIRE(change);
  CHECK_FALSE(guest.leadingToZone());
  CHECK(change->map == "next");
  CHECK(change->exit == 1);
  CHECK_FALSE(guest.report(field, false, 9));
  CHECK_FALSE(guest.apply(field, true));
  CHECK_FALSE(guest.report(field, true, 12));
  field.enterMapAt(roomMap("next"), change->at);
  CHECK_FALSE(guest.apply(field, false));
  const auto arrived = guest.report(field, false, 15);
  REQUIRE(arrived);
  CHECK(arrived->mapId == "next");
  CHECK(arrived->epoch == 2);
}

TEST_CASE("a guest that asked «Go to» lands beside the other player, not on it (#450)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  const auto correction = [](std::uint16_t epoch, std::string map) {
    return coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                  .epoch = epoch,
                                  .mapId = std::move(map),
                                  .exit = std::nullopt,
                                  .x = 400,
                                  .y = 0,
                                  .z = -200,
                                  .yaw = 0};
  };
  guest.receive(correction(1, "room"));
  const auto first = guest.apply(field, false);
  REQUIRE(first);
  CHECK_FALSE(first->beside);
  field.placeAt(field.playerEntity(), first->at.position, first->at.yaw);
  CHECK_FALSE(guest.apply(field, false));

  // Asked for a player on "next": the host's correction there is that player's spot.
  guest.askedToGo("next");
  guest.receive(correction(2, "next"));
  for (std::uint32_t tick = 0; tick < CoopZoneLeadTicks; ++tick) {
    REQUIRE_FALSE(guest.apply(field, false));
  }
  const auto change = guest.apply(field, false);
  REQUIRE(change);
  CHECK(change->map == "next");
  CHECK(change->beside);
  field.enterMapAt(roomMap("next"), change->at);
  const dwe::assets::SpawnPoint spot = field.spotBeside(change->at);
  field.placePlayerWithPartner(spot);
  CHECK(glm::distance(field.player().position, change->at.position) >
        field.rules().player.radius * 2.0F);
  // Arrived beside it: no move back onto that player's spot, and the reports carry the epoch.
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 6);
  REQUIRE(state);
  CHECK(state->epoch == 2);
  CHECK(std::abs(static_cast<float>(state->x) - spot.position.x) <= 1.0F);

  // A correction to another map than the one asked for is a plain one.
  guest.askedToGo("far");
  guest.receive(correction(3, "next"));
  const auto plain = guest.apply(field, false);
  REQUIRE(plain);
  CHECK_FALSE(plain->beside);
}

TEST_CASE("a room the host's warp reset is loaded again by the guest, not kept as it was") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  const auto correction = [](std::uint16_t epoch, std::optional<std::int32_t> exit,
                             std::int32_t x) {
    return coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                  .epoch = epoch,
                                  .mapId = "room",
                                  .exit = exit,
                                  .x = x,
                                  .y = 0,
                                  .z = 0,
                                  .yaw = 0};
  };
  // Joining on the map it already shows: a place, no load.
  guest.receive(correction(1, 0, 300));
  const auto joined = guest.apply(field, false);
  REQUIRE(joined);
  CHECK_FALSE(joined->reload);
  field.placeAt(field.playerEntity(), joined->at.position, joined->at.yaw);
  CHECK_FALSE(guest.apply(field, false));

  // The host's script warps it back onto the same map (a room reset): this game loads it too.
  guest.receive(correction(2, 0, 100));
  const auto reset = guest.apply(field, false);
  REQUIRE(reset);
  CHECK(reset->reload);
  CHECK(reset->map == "room");
  CHECK_FALSE(guest.report(field, false, 3));
  CHECK_FALSE(guest.apply(field, true));
  field.enterMapAt(roomMap("room"), reset->at);
  CHECK_FALSE(guest.apply(field, false));
  const auto state = guest.report(field, false, 6);
  REQUIRE(state);
  CHECK(state->epoch == 2);

  // A correction of refused states (no exit) only puts the player back.
  guest.receive(correction(3, std::nullopt, 400));
  const auto back = guest.apply(field, false);
  REQUIRE(back);
  CHECK_FALSE(back->reload);
  // A room reset is no change of zone.
  CHECK_FALSE(guest.takeZoneChange());
}

TEST_CASE("only the host's lead to another map tells the guest the zone changed (#356)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  const auto correction = [](std::uint16_t epoch, std::string map,
                             std::optional<std::int32_t> exit) {
    return coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                  .epoch = epoch,
                                  .mapId = std::move(map),
                                  .exit = exit,
                                  .x = 0,
                                  .y = 0,
                                  .z = 0,
                                  .yaw = 0};
  };
  // Joining on another map than the one it shows: no notice, no wait.
  guest.receive(correction(1, "room2", 0));
  REQUIRE(guest.apply(field, false));
  CHECK_FALSE(guest.takeZoneChange());
  field.enterMapAt(roomMap("room2"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));

  // The guest's own story warp took it elsewhere: the host brings it back to the group's map
  // without a notice.
  field.enterMapAt(roomMap("elsewhere"), at(0.0F, 0.0F));
  guest.receive(correction(2, "room2", std::nullopt));
  REQUIRE(guest.apply(field, false));
  CHECK_FALSE(guest.takeZoneChange());
  CHECK_FALSE(guest.leadingToZone());
  field.enterMapAt(roomMap("room2"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));

  // The host leads on while the guest's own map change runs: the lead waits for it, then counts.
  guest.receive(correction(3, "room3", 1));
  CHECK_FALSE(guest.apply(field, true));
  CHECK_FALSE(guest.takeZoneChange());
  for (std::uint32_t tick = 0; tick < CoopZoneLeadTicks; ++tick) {
    REQUIRE_FALSE(guest.apply(field, false));
  }
  REQUIRE(guest.takeZoneChange());
  // A newer lead during the wait neither restarts it nor tells the change twice.
  guest.receive(correction(4, "room4", 2));
  const auto move = guest.apply(field, false);
  REQUIRE(move);
  CHECK(move->map == "room4");
  CHECK_FALSE(guest.takeZoneChange());
  field.enterMapAt(roomMap("room4"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));

  // The host comes back during the lead: this game loads the map again as the host did, and the
  // next lead counts from the start.
  guest.receive(correction(5, "room5", 0));
  CHECK_FALSE(guest.apply(field, false));
  REQUIRE(guest.takeZoneChange());
  guest.receive(correction(6, "room4", 0));
  const auto again = guest.apply(field, false);
  REQUIRE(again);
  CHECK(again->reload);
  CHECK_FALSE(guest.leadingToZone());
  field.enterMapAt(roomMap("room4"), at(0.0F, 0.0F));
  CHECK_FALSE(guest.apply(field, false));
  guest.receive(correction(7, "room6", 0));
  CHECK_FALSE(guest.apply(field, false));
  CHECK(guest.takeZoneChange());
}

TEST_CASE("a guest keeps the newest roster and knows who is in the session") {
  CoopGuestWorld guest{coop::GuestPlayerId};
  CHECK(guest.session().inSession(coop::HostPlayerId));
  guest.receive(coop::Roster{
      .revision = 3,
      .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}},
                  {.id = 1, .name = "Me", .partnerSpecies = "gabumon", .mapId = {}},
                  {.id = 2, .name = "Other", .partnerSpecies = "patamon", .mapId = {}}}});
  CHECK(guest.session().inSession(2));
  CHECK(guest.session().partnerOf(2) == "patamon");
  // An older roster arriving late changes nothing; a newer one drops the player that left.
  guest.receive(coop::Roster{
      .revision = 2,
      .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}}}});
  CHECK(guest.session().inSession(2));
  guest.receive(
      coop::Roster{.revision = 4,
                   .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}},
                               {.id = 1, .name = "Me", .partnerSpecies = "gabumon", .mapId = {}}}});
  CHECK_FALSE(guest.session().inSession(2));
  CHECK(guest.session().partnerOf(2).empty());
}

TEST_CASE("a guest keeps another guest's bodies that left while its partner still fights (#352)") {
  CoopGuestWorld guest{3};
  coop::BattleMirror mirror{3};
  mirror.receive(coop::BattleBegin{.battle = 5,
                                   .starter = 2,
                                   .ask = 9,
                                   .mapId = "forest",
                                   .enemyNpcs = {1},
                                   .species = {"patamon", "foe", "agumon", "gabumon"},
                                   .fixedFight = false,
                                   .allies = {coop::HostPlayerId, 3},
                                   .folder = false});
  CHECK(mirror.fighting() == std::vector<coop::PlayerId>{2, coop::HostPlayerId, 3});
  // Player 2 started the battle and left: the host's roster drops it, its partner fights on.
  guest.receive(
      coop::Roster{.revision = 1,
                   .players = {{.id = 0, .name = "Host", .partnerSpecies = "agumon", .mapId = {}},
                               {.id = 1, .name = "Other", .partnerSpecies = "elecmon", .mapId = {}},
                               {.id = 3, .name = "Me", .partnerSpecies = "gabumon", .mapId = {}}}});
  CHECK_FALSE(guest.session().inSession(2));
  CHECK(guest.session().keepsBodies(2, mirror.fighting()));
  CHECK(guest.session().keepsBodies(1, mirror.fighting()));
  // Once the battle ends nothing holds them.
  mirror.receive(coop::BattleEnd{.battle = 5,
                                 .outcome = coop::BattleOutcome::Victory,
                                 .leftMap = {},
                                 .bits = 0,
                                 .spoils = std::nullopt});
  CHECK(mirror.fighting().empty());
  CHECK_FALSE(guest.session().keepsBodies(2, mirror.fighting()));
}
