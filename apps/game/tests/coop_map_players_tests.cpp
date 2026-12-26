// Co-op free roam (#450): a guest draws the other players on its host-less map from the host's
// relay of their own states.
#include <doctest/doctest.h>

#include <vector>

#include "coop/roam/CoopMapPlayers.hpp"

using namespace dwe::app;
namespace coop = dwe::game::coop;
using dwe::net::Millis;

namespace {

coop::PlayerState stateOf(coop::PlayerId id, std::uint32_t sequence, std::int32_t x,
                          std::string mapId = "CAVE") {
  return {.player = id,
          .sequence = sequence,
          .epoch = 1,
          .mapId = std::move(mapId),
          .x = x,
          .y = 0,
          .z = 100,
          .yaw = 0,
          .motion = coop::Motion::Walk,
          .action = coop::ActionClip{.clip = 7, .starts = 2},
          .partner = coop::HeldPartner{.x = x + 50, .y = 0, .z = 100, .yaw = 0},
          .away = false};
}

const PresentedCoopEntity* find(const PresentedCoopWorld& world, coop::PlayerId id,
                                coop::EntityRole role) {
  for (const PresentedCoopEntity& entity : world.entities) {
    if (entity.owner == id && entity.role == role) {
      return &entity;
    }
  }
  return nullptr;
}

} // namespace

TEST_CASE("a guest draws the players the host relays on its map, with their partners and clips") {
  CoopMapPlayers players;
  CHECK_FALSE(players.present(Millis{0}));
  Millis now{1000};
  for (std::uint32_t sequence = 3; sequence <= 60; sequence += 3) {
    const std::vector<coop::PlayerState> states{
        stateOf(2, sequence, static_cast<std::int32_t>(10 * sequence))};
    players.receive("CAVE", states, now);
    now += Millis{50};
  }
  const auto world = players.present(now);
  REQUIRE(world);
  CHECK(world->mapId == "CAVE");
  const PresentedCoopEntity* player = find(*world, 2, coop::EntityRole::Player);
  const PresentedCoopEntity* partner = find(*world, 2, coop::EntityRole::Partner);
  REQUIRE(player != nullptr);
  REQUIRE(partner != nullptr);
  CHECK(player->position.x > 300.0F);
  CHECK(partner->position.x > player->position.x);
  REQUIRE(player->action);
  CHECK(player->action->clip == 7);
  // Without word for a while the players are no longer drawn.
  CHECK_FALSE(players.present(now + CoopMapPlayers::Quiet + Millis{1}));
}

TEST_CASE("a player that leaves the relay, goes into a scene of its own or another map is gone") {
  CoopMapPlayers players;
  const Millis now{1000};
  players.receive("CAVE", std::vector{stateOf(2, 3, 0), stateOf(3, 3, 0)}, now);
  REQUIRE(players.present(now));
  CHECK(players.present(now)->entities.size() == 4);
  coop::PlayerState away = stateOf(3, 6, 0);
  away.away = true;
  players.receive("CAVE", std::vector{away}, now + Millis{50});
  CHECK(players.present(now + Millis{50})->entities.empty());
  players.receive("CAVE", std::vector{stateOf(3, 9, 0)}, now + Millis{100});
  CHECK(players.present(now + Millis{100})->entities.size() == 2);
  // A new map starts over; the relay's word for nobody empties it.
  players.receive("TOWN", std::vector<coop::PlayerState>{}, now + Millis{150});
  REQUIRE(players.present(now + Millis{150}));
  CHECK(players.present(now + Millis{150})->mapId == "TOWN");
  CHECK(players.present(now + Millis{150})->entities.empty());
}

TEST_CASE("a player put far away after a long loss jumps there with its partner (#439)") {
  CoopMapPlayers players;
  Millis now{1000};
  for (std::uint32_t sequence = 3; sequence <= 60; sequence += 3) {
    players.receive("CAVE", std::vector{stateOf(2, sequence, 0)}, now);
    now += Millis{50};
  }
  now += Millis{3000};
  coop::PlayerState moved = stateOf(2, 240, 1500);
  moved.motion = coop::Motion::Idle;
  moved.teleports = 1;
  players.receive("CAVE", std::vector{moved}, now);
  for (Millis at = now; at <= now + Millis{200}; at += Millis{20}) {
    const auto world = players.present(at);
    REQUIRE(world);
    const PresentedCoopEntity* player = find(*world, 2, coop::EntityRole::Player);
    const PresentedCoopEntity* partner = find(*world, 2, coop::EntityRole::Partner);
    REQUIRE(player != nullptr);
    REQUIRE(partner != nullptr);
    CHECK(partner->position.x - player->position.x == doctest::Approx(50.0F));
  }
  const auto after = players.present(now + Millis{200});
  REQUIRE(after);
  CHECK(find(*after, 2, coop::EntityRole::Player)->position.x == doctest::Approx(1500.0F));
}

TEST_CASE("a guest hears who rides on its map from the relay, and when he gets off") {
  CoopMapPlayers players;
  std::vector<coop::PlayerState> states{stateOf(2, 3, 0), stateOf(3, 3, 500)};
  states.front().riding = 77;
  players.receive("CAVE", states, Millis{1000});
  const auto mounted = players.present(Millis{1010});
  REQUIRE(mounted);
  CHECK(mounted->riders == std::vector<coop::FigureSeat>{{.player = 2, .figure = 77}});
  states = {stateOf(2, 6, 0), stateOf(3, 6, 500)};
  players.receive("CAVE", states, Millis{1050});
  const auto afoot = players.present(Millis{1060});
  REQUIRE(afoot);
  CHECK(afoot->riders.empty());
}
