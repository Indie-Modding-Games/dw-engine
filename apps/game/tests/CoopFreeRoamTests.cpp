// Co-op free roam end to end (#450, apps/docs/architecture/coop-free-roam.md): a host and two
// guests, each a windowless game, linked over a simulated network and ticked as the game loop does.

#include <CoopProtocol.hpp>
#include <PoopPiles.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "CoopFreeRoamRoom.hpp"
#include "coop/roam/CoopRoam.hpp"

using namespace dwe::app;
using dwe::app::test::CoopRoamGame;
using dwe::app::test::FreeRoamRoom;
namespace coop = dwe::game::coop;
using dwe::game::partner::Tile;
using EatState = FieldPileShare::Eat::State;

namespace {

constexpr coop::PlayerId First = 1;
constexpr coop::PlayerId Second = 2;
constexpr int Settle = 30;
// Past CoopLeadQuiet and its CoopLeadQuietPaces snapshot paces (one every third frame).
constexpr int LeadLost = static_cast<int>(CoopLeadQuiet / FreeRoamRoom::Frame) +
                         (static_cast<int>(CoopLeadQuietPaces) * 3) + Settle;

dwe::assets::SpawnPoint at(float x, float z) {
  return {.position = {x, 0.0F, z}, .yaw = 0.0F};
}

std::vector<coop::PlayerId> sorted(std::vector<coop::PlayerId> ids) {
  std::ranges::sort(ids);
  return ids;
}

coop::Roster rosterOf(const CoopGuestWorld& guest) {
  REQUIRE(guest.roster().has_value());
  return guest.roster().value_or(coop::Roster{});
}

std::string mapOf(const CoopGuestWorld& guest, coop::PlayerId id) {
  const std::vector<coop::RosterEntry> players = rosterOf(guest).players;
  const auto found = std::ranges::find(players, id, &coop::RosterEntry::id);
  REQUIRE(found != players.end());
  return found->mapId;
}

// Both guests on `mapId` (the first one first), the host elsewhere.
void bothOn(FreeRoamRoom& room, const std::string& mapId) {
  room.at(First).game().enter(mapId, at(300.0F, 0.0F));
  room.run(Settle);
  room.at(Second).game().enter(mapId, at(-300.0F, 0.0F));
  room.run(Settle);
}

} // namespace

TEST_CASE("free roam end to end: each player draws only the players on its own map") {
  FreeRoamRoom room;
  room.run(Settle);
  CHECK(sorted(room.at(First).drawn(room.now())) == std::vector{coop::HostPlayerId, Second});

  room.at(First).game().enter("cave", at(0.0F, 0.0F));
  room.run(Settle);
  CHECK(room.host().playersOn("cave") == std::vector{First});
  CHECK(room.host().away("room") == std::vector{First});
  CHECK_FALSE(room.host().bodyWanted(First, "room"));
  CHECK(room.at(First).drawn(room.now()).empty());
  CHECK(room.at(Second).drawn(room.now()) == std::vector{coop::HostPlayerId});
  CHECK(mapOf(room.at(Second).world(), First) == "cave");
  CoopWhereabouts whereabouts{[](std::string_view map) { return std::string{map}; }};
  const auto others = coopWhereOf(rosterOf(room.at(Second).world()), Second);
  CHECK(whereabouts.elsewhere(others, "room") ==
        std::vector{CoopElsewhere{.id = First, .zoneKey = "cave"}});

  room.at(Second).game().enter("cave", at(400.0F, 0.0F));
  room.run(Settle);
  CHECK(room.at(First).drawn(room.now()) == std::vector{Second});
  CHECK(room.at(Second).drawn(room.now()) == std::vector{First});
  const auto shown = room.at(First).shown(room.now());
  REQUIRE(shown.has_value());
  const PresentedCoopWorld seen = shown.value_or(PresentedCoopWorld{});
  const auto second = std::ranges::find(seen.entities, Second, &PresentedCoopEntity::owner);
  REQUIRE(second != seen.entities.end());
  CHECK(second->position.x == doctest::Approx(400.0F).epsilon(0.05));

  room.at(First).game().enter("room", at(0.0F, 0.0F));
  room.run(Settle);
  CHECK(sorted(room.at(First).drawn(room.now())) == std::vector{coop::HostPlayerId});
  CHECK(room.at(Second).drawn(room.now()).empty());
}

TEST_CASE("free roam end to end: the first guest on a host-less map leads it, and the lead "
          "passes on when it goes quiet, leaves or the host comes") {
  FreeRoamRoom room;
  room.run(Settle);
  bothOn(room, "cave");
  CHECK(room.host().roamMaps().leadOf("cave") == First);
  CHECK(room.at(First).world().session().leads("cave"));
  CHECK_FALSE(room.at(Second).world().session().leads("cave"));
  CHECK(room.at(Second).world().session().leadOf("cave") == First);

  room.at(First).stall(true);
  room.run(LeadLost);
  CHECK(room.host().roamMaps().leadOf("cave") == Second);
  CHECK(room.at(Second).world().session().leads("cave"));
  room.at(First).stall(false);
  room.run(Settle);
  CHECK(room.host().roamMaps().leadOf("cave") == Second);
  CHECK_FALSE(room.at(First).world().session().leads("cave"));

  room.at(Second).game().enter("room", at(0.0F, 0.0F));
  room.run(Settle);
  CHECK(room.host().roamMaps().leadOf("cave") == First);
  CHECK(room.at(First).world().session().leads("cave"));

  room.hostEnter("cave");
  room.run(Settle);
  CHECK_FALSE(room.host().roamMaps().leadOf("cave"));
  CHECK_FALSE(room.at(First).world().session().leads("cave"));
}

TEST_CASE("free roam end to end: a group map opens to a guest only with the host there, and "
          "«Go to» takes a guest beside the player it asked for") {
  FreeRoamRoom room;
  room.host().freeRoam().setGroupMaps([](std::string_view map) { return map == "lake"; });
  room.run(Settle);
  const auto open = [&room](coop::PlayerId id, std::string_view to) {
    const auto& roster = room.at(id).world().roster();
    return coopMapOpenToGuest(true, roster ? &*roster : nullptr, to);
  };
  CHECK_FALSE(open(First, "lake"));

  room.hostEnter("lake");
  room.run(Settle);
  CHECK(open(First, "lake"));
  CHECK(room.at(First).game().field.terrain().mapId() == "room");

  room.at(Second).world().askedToGo("lake");
  REQUIRE(room.at(Second).side().send(coop::TravelAsk{.to = coop::HostPlayerId}));
  room.run(static_cast<int>(CoopZoneLeadTicks) + Settle);
  CHECK(room.at(Second).game().field.terrain().mapId() == "lake");
  CHECK(room.host().playersOn("lake") == std::vector{coop::HostPlayerId, Second});
  CHECK(room.at(Second).drawn(room.now()) == std::vector{coop::HostPlayerId});

  room.hostEnter("room");
  room.run(Settle);
  CHECK_FALSE(open(First, "lake"));
  REQUIRE(room.at(First).side().send(coop::TravelAsk{.to = Second}));
  room.run(static_cast<int>(CoopZoneLeadTicks) + Settle);
  CHECK(room.at(First).game().field.terrain().mapId() == "room");
}

TEST_CASE("free roam end to end: a guest's NPCs follow the host's on its map, and the lead's "
          "on a map the host is not on") {
  FreeRoamRoom room;
  room.run(Settle * 4);
  const auto close = [](const CoopRoamGame& shown, const CoopRoamGame& source, std::size_t slot) {
    const auto mirrored = shown.npc(slot);
    const auto simulated = source.npc(slot);
    REQUIRE(mirrored);
    REQUIRE(simulated);
    CHECK(shown.field.npcs().mirrors().mirrored(slot));
    CHECK(glm::distance(mirrored->position, simulated->position) < 400.0F);
  };
  close(room.at(First).game(), room.hostGame(), 0);
  close(room.at(Second).game(), room.hostGame(), 1);

  bothOn(room, "cave");
  room.run(Settle * 4);
  REQUIRE(room.at(First).world().session().leads("cave"));
  CHECK_FALSE(room.at(First).game().field.npcs().mirrors().mirrored(0));
  close(room.at(Second).game(), room.at(First).game(), 0);
  close(room.at(Second).game(), room.at(First).game(), 1);
}

TEST_CASE("free roam end to end: a pile left on any map shows in every game and is scooped once") {
  FreeRoamRoom room;
  room.run(Settle);
  room.at(First).game().enter("cave", at(0.0F, 0.0F));
  room.run(Settle);

  CoopRoamGame& first = room.at(First).game();
  const Tile tile{.x = 4, .y = 4};
  const Tile placed = first.piles.placeAt("cave", tile, 10, first.random);
  first.pileShare.left.push_back({.map = "cave", .tile = placed, .size = 10});
  room.run(Settle);
  CHECK(room.hostGame().piles.at("cave", placed).has_value());
  CHECK(room.at(Second).game().piles.at("cave", placed).has_value());

  room.at(Second).game().enter("cave", at(500.0F, 0.0F));
  room.run(Settle);
  CoopRoamGame& second = room.at(Second).game();
  REQUIRE(second.piles.at("cave", placed).has_value());
  second.pileShare.scoop = {
      .state = EatState::Asked, .mapId = "cave", .tile = placed, .number = 0, .size = 0};
  first.pileShare.scoop = {
      .state = EatState::Asked, .mapId = "cave", .tile = placed, .number = 0, .size = 0};
  room.run(Settle);
  const bool secondGot = second.pileShare.scoop.state == EatState::Granted;
  const bool firstGot = first.pileShare.scoop.state == EatState::Granted;
  CHECK(secondGot != firstGot);
  CHECK_FALSE(room.hostGame().piles.at("cave", placed).has_value());
  CHECK_FALSE(first.piles.at("cave", placed).has_value());
  CHECK_FALSE(second.piles.at("cave", placed).has_value());
}
