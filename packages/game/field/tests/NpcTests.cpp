#include <dwe/game/field/field.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

dwe::game::field::FieldRules chasingRules() {
  using dwe::game::field::NpcReaction;
  using dwe::game::field::NpcSpot;
  dwe::game::field::FieldRules rules = originalRules();
  rules.npc.tracking = dwe::game::field::NpcTrackingRules{
      .radiusTenths = 6,
      .chaseWaitFrames = 40,
      .followWaitFrames = 80,
      .modes = {{.followModes = {3}, .spot = NpcSpot::Rect, .reaction = NpcReaction::Chase},
                {.followModes = {8}, .spot = NpcSpot::Rect, .reaction = NpcReaction::Follow}}};
  return rules;
}

} // namespace

TEST_CASE("a script id names the spawned NPC's record when the map has several with it") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  // A shop's keepers: two records with script id 5, the second of another species.
  addNpc(map, 300.0F, 0.0F, 5);
  const std::size_t keeper = addNpc(map, 600.0F, 0.0F, 5);
  map.npcs[keeper].typeId = 2;
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  CHECK(field.npcs().recordOf(5) == nullptr);
  REQUIRE(field.npcs().spawn(
      {.slot = keeper, .species = 2, .autotalk = false, .model = "npc", .radius = 100.0F}));
  REQUIRE(field.npcs().recordOf(5) != nullptr);
  CHECK(field.npcs().recordOf(5)->typeId == 2);
}

TEST_CASE("NPCs that share a script id are told apart by slot") {
  // gcan08_1's three wild NPCs of one species share script id 5; the battle fights each from where
  // it stands (btl.c: handleBattleStart fills COMBAT_DATA.player.entityIds with entities).
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t first = addNpc(map, 300.0F, 0.0F, 5);
  const std::size_t second = addNpc(map, 600.0F, 300.0F, 5);
  const std::size_t third = addNpc(map, 900.0F, -300.0F, 5);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, first));
  REQUIRE(spawnNpc(field, second));
  REQUIRE(spawnNpc(field, third));
  const glm::vec3 home = *field.npcs().positionAt(second);
  CHECK(home != *field.npcs().positionAt(first));
  CHECK(home != *field.npcs().positionAt(third));
  // By script id the first by slot answers (script_value.c: scriptIdToEntityId).
  CHECK(*field.npcs().positionOf(5) == *field.npcs().positionAt(first));
  CHECK(*field.npcs().instanceOf(5) == dwe::game::field::FirstNpcInstance + first);
  const auto entity = field.npcs().entityAt(second);
  REQUIRE(entity.has_value());
  CHECK(field.npcs().slotOf(*entity) == second);
  CHECK(field.npcs().unloadAt(second));
  CHECK_FALSE(field.npcs().positionAt(second).has_value());
  CHECK_FALSE(field.npcs().unloadAt(second));
  CHECK(field.npcs().positionAt(first).has_value());
  CHECK(field.npcs().positionAt(third).has_value());
  CHECK(field.npcs().restartPathAt(third));
  CHECK_FALSE(field.npcs().restartPathAt(second));
}

TEST_CASE("an NPC put on the player stays where it was put; the player walks off it") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 30.0F, 0.0F, 7);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  run(field, 0.2F);
  REQUIRE(spawnNpc(field, slot));
  field.tick(Tick);
  // The original moves nobody: the NPC and the player stand in each other.
  CHECK(*field.npcs().positionOf(7) == glm::vec3{30.0F, 0.0F, 0.0F});
  CHECK(field.player().position == glm::vec3{0.0F});
  CHECK_FALSE(Field::overlaps(squareAt(field.partner().position, 120.0F),
                              squareAt(*field.npcs().positionOf(7), 100.0F)));
  // Away from the NPC the player is free.
  field.setInput({.stick = {-1.0F, 0.0F}, .run = true});
  run(field, 1.0F);
  CHECK(groundDistance(field.player().position, *field.npcs().positionOf(7)) > 300.0F);
  CHECK(*field.npcs().positionOf(7) == glm::vec3{30.0F, 0.0F, 0.0F});
}

TEST_CASE(
    "co-op: a wild enemy goes after the nearest player on its map, not only the host (#434)") {
  for (const std::int32_t followMode : {3, 8}) {
    CAPTURE(followMode);
    dwe::scene::World world;
    Field field{world, chasingRules()};
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 400.0F, 0.0F, 7);
    map.npcs[slot].followMode = followMode;
    map.npcs[slot].trackingRange = 1500;
    field.enterMapAt(map, at(-700.0F, 0.0F), at(-700.0F, 900.0F));
    REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(1100.0F, 0.0F, Pi)));
    REQUIRE(spawnNpc(field, slot));
    run(field, 1.0F);
    const glm::vec3 enemy = *field.npcs().positionOf(7);
    CHECK(enemy.x > 600.0F);
    CHECK(groundDistance(enemy, field.player(dwe::game::field::GuestPlayerId)->position) <
          groundDistance(enemy, field.player().position));
  }
}

TEST_CASE("co-op: an enemy only the guest's spot reaches goes after the guest (#434)") {
  dwe::scene::World world;
  Field field{world, chasingRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 400.0F, 0.0F, 7);
  map.npcs[slot].followMode = 3;
  map.npcs[slot].trackingRange = 600;
  field.enterMapAt(map, at(-1500.0F, 0.0F), at(-1500.0F, 900.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(900.0F, 0.0F, Pi)));
  REQUIRE(spawnNpc(field, slot));
  run(field, 1.0F);
  CHECK(field.npcs().positionOf(7)->x > 600.0F);
}

TEST_CASE("co-op: a player still stops at an NPC with another player beside it (#438)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 700.0F, 0.0F, 7);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F), at(-300.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(150.0F, 0.0F, Pi)));
  run(field, 0.2F);
  REQUIRE(spawnNpc(field, slot));
  field.setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 1.0F);
  CHECK(field.player().position.x > 250.0F);
  CHECK(field.player().position.x < field.npcs().positionOf(7)->x);
  CHECK_FALSE(Field::overlaps(squareAt(field.player().position, field.rules().player.radius),
                              squareAt(*field.npcs().positionOf(7), 100.0F)));
}

TEST_CASE("after a load the player steps off an enemy the map spawns on him, until he plays") {
  // dwe saves anywhere (the original only at save points, where no enemy stands): a wild enemy
  // the loaded map spawns where the player was saved must not start a battle by itself.
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t loadSpawn = addNpc(map, 30.0F, 0.0F, 7);
  const std::size_t laterSpawn = addNpc(map, 830.0F, 800.0F, 8);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  field.yieldPlayerToNpcsOnLoad();
  REQUIRE(spawnNpc(field, loadSpawn));
  field.tick(Tick);
  const glm::vec3 enemy = *field.npcs().positionOf(7);
  CHECK(enemy == glm::vec3{30.0F, 0.0F, 0.0F});
  CHECK_FALSE(Field::overlaps(squareAt(field.player().position, field.rules().player.radius),
                              squareAt(enemy, 100.0F)));
  CHECK(groundDistance(field.player().position, enemy) < 600.0F);
  // Standing still he keeps the rule (the map's script may spawn its NPCs a few ticks later); the
  // first step ends it.
  run(field, 0.5F);
  CHECK(field.playerYieldsToNpcs());
  field.setInput({.stick = {-1.0F, 0.0F}});
  field.tick(Tick);
  field.setInput({});
  CHECK_FALSE(field.playerYieldsToNpcs());

  // Once he plays, the original's rule again: an NPC put on him leaves him where he stands.
  placeAt(world, field.playerEntity(), 800.0F, 800.0F);
  placeAt(world, field.partnerEntity(), 300.0F, 800.0F);
  const glm::vec3 stands = field.player().position;
  REQUIRE(spawnNpc(field, laterSpawn));
  field.tick(Tick);
  CHECK(field.player().position == stands);
}

TEST_CASE("the player's load rule ends with a map change") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  field.yieldPlayerToNpcsOnLoad();
  run(field, 0.2F);
  CHECK(field.playerYieldsToNpcs());
  field.enterMapAt(roomMap("next"), at(0.0F, 0.0F, 0.0F));
  CHECK_FALSE(field.playerYieldsToNpcs());
}

TEST_CASE("an NPC a battle took off stays off through a save until the map loads again") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t beaten = addNpc(map, 600.0F, 0.0F, 5);
  const std::size_t other = addNpc(map, -600.0F, 0.0F, 6);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, beaten));
  REQUIRE(spawnNpc(field, other));
  // btl.c: the battle's end takes the beaten enemy off until the map loads again.
  CHECK(field.npcs().takeOffUntilReload(beaten));
  CHECK_FALSE(field.npcs().takeOffUntilReload(beaten));
  CHECK(std::ranges::equal(field.npcs().goneUntilReload(), std::vector<std::size_t>{beaten}));
  CHECK_FALSE(field.npcs().positionAt(beaten).has_value());

  // The save's list on a fresh load of the same map: the map's script spawns it in vain.
  dwe::scene::World loadedWorld;
  Field loaded{loadedWorld, originalRules()};
  loaded.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  const std::vector<std::size_t> saved{beaten, 99};
  loaded.npcs().keepOffUntilReload(saved);
  CHECK_FALSE(spawnNpc(loaded, beaten));
  REQUIRE(spawnNpc(loaded, other));
  CHECK(std::ranges::equal(loaded.npcs().goneUntilReload(), std::vector<std::size_t>{beaten}));

  // Leaving and coming back loads the map whole, as the original's MAPHEAD.
  loaded.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  CHECK(loaded.npcs().goneUntilReload().empty());
  REQUIRE(spawnNpc(loaded, beaten));
}

TEST_CASE("an NPC another game's field places stands as told instead of walking its path") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 1000.0F, 0.0F, 7);
  map.npcs[slot].aiSections = {0, 0, 1, -1, -1, -1, -1, -1};
  map.npcs[slot].waypoints = {{1, 0, 0}};
  field.enterMapAt(map, at(-1500.0F, 0.0F, 1500.0F));
  REQUIRE(spawnNpc(field, slot));
  const dwe::game::field::NpcPose told{
      .slot = slot, .position = {400.0F, 0.0F, -300.0F}, .yaw = 1.0F, .motion = Motion::Walk};
  CHECK_FALSE(field.npcs().mirror({.slot = slot + 1}));
  REQUIRE(field.npcs().mirror(told));
  run(field, 3.0F);
  const auto poses = field.npcs().poses();
  REQUIRE(poses.size() == 1);
  CHECK(poses.front() == told);

  REQUIRE(field.npcs().hold(7, true));
  CHECK(field.npcs().mirror({.slot = slot, .position = {0.0F, 0.0F, 900.0F}}));
  CHECK(field.npcs().poses().front().position == told.position);
  REQUIRE(field.npcs().hold(7, false));

  CHECK(field.npcs().releaseMirror(slot));
  CHECK_FALSE(field.npcs().mirrored(slot));
  run(field, 3.0F);
  CHECK(groundDistance(*field.npcs().positionOf(7), told.position) > 100.0F);
}

} // namespace dwe::game::field::testing
