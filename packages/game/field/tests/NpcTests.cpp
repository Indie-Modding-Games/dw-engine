#include <ActorSpacing.hpp>
#include <Field.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

FieldRules chasingRules() {
  FieldRules rules = originalRules();
  rules.npc.tracking = NpcTrackingRules{
      .radiusTenths = 6,
      .chaseWaitFrames = 40,
      .followWaitFrames = 80,
      .modes = {{.followModes = {3}, .spot = NpcSpot::Rect, .reaction = NpcReaction::Chase},
                {.followModes = {8}, .spot = NpcSpot::Rect, .reaction = NpcReaction::Follow}}};
  return rules;
}

// A room whose first NPC, script id 7 at (x, 0), chases what it sees within `range`.
MapDocument chaserMap(float x, std::int32_t range) {
  MapDocument map = roomMap("gate");
  const std::size_t slot = addNpc(map, x, 0.0F, 7);
  map.npcs[slot].followMode = 3;
  map.npcs[slot].trackingRange = range;
  return map;
}

bool spawnChaser(Field& field, bool enemy = true) {
  return field.npcs().spawn(
      {.slot = 0, .species = 1, .autotalk = enemy, .model = "npc", .radius = 100.0F});
}

FieldRules graceRules(float seconds) {
  FieldRules rules = chasingRules();
  rules.npc.tracking->arrivalGraceSeconds = seconds;
  return rules;
}

// The host at the far wall, out of the chaser's sight, and the guest within it.
void enterWithGuestInSight(Field& field) {
  field.enterMapAt(chaserMap(400.0F, 600), at(-1500.0F, 0.0F), at(-1500.0F, 900.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(900.0F, 0.0F, Pi)));
}

} // namespace

TEST_CASE("a script id names the spawned NPC's record when the map has several with it") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  // A shop's keepers: two records with script id 5, the second of another species.
  addNpc(map, 300.0F, 0.0F, 5);
  const std::size_t keeper = addNpc(map, 600.0F, 0.0F, 5);
  map.npcs[keeper].typeId = 2;
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  CHECK(field.npcs().roster().recordOf(5) == nullptr);
  REQUIRE(field.npcs().spawn(
      {.slot = keeper, .species = 2, .autotalk = false, .model = "npc", .radius = 100.0F}));
  REQUIRE(field.npcs().roster().recordOf(5) != nullptr);
  CHECK(field.npcs().roster().recordOf(5)->typeId == 2);
}

TEST_CASE("NPCs that share a script id are told apart by slot") {
  // gcan08_1's three wild NPCs of one species share script id 5; the battle fights each from where
  // it stands (btl.c: handleBattleStart fills COMBAT_DATA.player.entityIds with entities).
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t first = addNpc(map, 300.0F, 0.0F, 5);
  const std::size_t second = addNpc(map, 600.0F, 300.0F, 5);
  const std::size_t third = addNpc(map, 900.0F, -300.0F, 5);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, first));
  REQUIRE(spawnNpc(field, second));
  REQUIRE(spawnNpc(field, third));
  const glm::vec3 home = *field.npcs().roster().positionAt(second);
  CHECK(home != *field.npcs().roster().positionAt(first));
  CHECK(home != *field.npcs().roster().positionAt(third));
  // By script id the first by slot answers (script_value.c: scriptIdToEntityId).
  CHECK(*field.npcs().roster().positionOf(5) == *field.npcs().roster().positionAt(first));
  CHECK(*field.npcs().roster().instanceOf(5) == FirstNpcInstance + first);
  const auto entity = field.npcs().roster().entityAt(second);
  REQUIRE(entity.has_value());
  CHECK(field.npcs().roster().slotOf(*entity) == second);
  CHECK(field.npcs().roster().unloadAt(second));
  CHECK_FALSE(field.npcs().roster().positionAt(second).has_value());
  CHECK_FALSE(field.npcs().roster().unloadAt(second));
  CHECK(field.npcs().roster().positionAt(first).has_value());
  CHECK(field.npcs().roster().positionAt(third).has_value());
  CHECK(field.npcs().scripts().restartPathAt(third));
  CHECK_FALSE(field.npcs().scripts().restartPathAt(second));
}

TEST_CASE("an NPC put on the player stays where it was put; the player walks off it") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 30.0F, 0.0F, 7);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  run(field, 0.2F);
  REQUIRE(spawnNpc(field, slot));
  field.tick(Tick);
  // The original moves nobody: the NPC and the player stand in each other.
  CHECK(*field.npcs().roster().positionOf(7) == glm::vec3{30.0F, 0.0F, 0.0F});
  CHECK(field.actors().host().state().position == glm::vec3{0.0F});
  CHECK_FALSE(bodiesOverlap(squareAt(field.actors().partner().state().position, 120.0F),
                            squareAt(*field.npcs().roster().positionOf(7), 100.0F)));
  // Away from the NPC the player is free.
  field.actors().host().setInput({.stick = {-1.0F, 0.0F}, .run = true});
  run(field, 1.0F);
  CHECK(groundDistance(field.actors().host().state().position,
                       *field.npcs().roster().positionOf(7)) > 300.0F);
  CHECK(*field.npcs().roster().positionOf(7) == glm::vec3{30.0F, 0.0F, 0.0F});
}

TEST_CASE(
    "co-op: a wild enemy goes after the nearest player on its map, not only the host (#434)") {
  for (const std::int32_t followMode : {3, 8}) {
    CAPTURE(followMode);
    scene::World world;
    Field field{world, chasingRules()};
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 400.0F, 0.0F, 7);
    map.npcs[slot].followMode = followMode;
    map.npcs[slot].trackingRange = 1500;
    field.enterMapAt(map, at(-700.0F, 0.0F), at(-700.0F, 900.0F));
    REQUIRE(field.actors().guests().add(GuestPlayerId, at(1100.0F, 0.0F, Pi)));
    REQUIRE(spawnNpc(field, slot));
    run(field, 1.0F);
    const glm::vec3 enemy = *field.npcs().roster().positionOf(7);
    CHECK(enemy.x > 600.0F);
    CHECK(groundDistance(enemy, field.actors().guests().player(GuestPlayerId)->position) <
          groundDistance(enemy, field.actors().host().state().position));
  }
}

TEST_CASE("co-op: an enemy only the guest's spot reaches goes after the guest (#434)") {
  scene::World world;
  Field field{world, chasingRules()};
  enterWithGuestInSight(field);
  REQUIRE(spawnNpc(field, 0));
  run(field, 1.0F);
  CHECK(field.npcs().roster().positionOf(7)->x > 600.0F);
}

TEST_CASE("an enemy notices an arriving player only after the arrival's grace (#579)") {
  // Overdell's gate: the original's enemies run through the fade in and reach the player the moment
  // he can move. Only what fights on touch waits: a character that comes to talk does not.
  for (const bool enemy : {true, false}) {
    CAPTURE(enemy);
    scene::World world;
    const FieldRules rules = graceRules(0.5F);
    Field field{world, rules};
    const MapDocument map = chaserMap(640.0F, 800);
    // Each arrival has its own, from the fade in's end: after a script's map change the player
    // moves before he sees the map.
    for (const bool held : {true, false}) {
      CAPTURE(held);
      REQUIRE(field.enterMap(map, 0));
      field.transition().fade().start(rules.transition.fadeInFrames, held);
      REQUIRE(spawnChaser(field, enemy));
      const auto enemyAt = [&field] { return field.npcs().roster().positionOf(7)->x; };
      run(field, 0.5F);
      CHECK(field.actors().timing().playerFree() != held);
      for (int ticks = 0; field.transition().fade().coming() && ticks < 120; ++ticks) {
        field.tick(Tick);
      }
      REQUIRE(field.actors().timing().playerFree());
      run(field, 0.4F);
      CHECK((enemyAt() == 640.0F) == enemy);
      run(field, 0.4F);
      CHECK(enemyAt() < 640.0F);
    }
  }
}

TEST_CASE("touching an enemy during the arrival's grace still starts its fight (#579)") {
  scene::World world;
  Field field{world, graceRules(60.0F)};
  field.enterMapAt(chaserMap(500.0F, 800), at(0.0F, 0.0F), at(-300.0F, 0.0F));
  REQUIRE(spawnChaser(field));
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  bool touched = false;
  for (int tick = 0; tick < 120 && !touched; ++tick) {
    field.tick(Tick);
    touched = !field.npcs().talk().contacts().empty();
  }
  CHECK(touched);
  CHECK(field.npcs().roster().positionOf(7)->x == 500.0F);
}

TEST_CASE("co-op: the arrival's grace is each player's own (#579)") {
  for (const bool arriving : {true, false}) {
    CAPTURE(arriving);
    scene::World world;
    Field field{world, graceRules(0.5F)};
    enterWithGuestInSight(field);
    field.actors().guests().setArriving(GuestPlayerId, arriving);
    REQUIRE(spawnChaser(field));
    run(field, 1.0F);
    CHECK((field.npcs().roster().positionOf(7)->x > 500.0F) != arriving);
  }
}

TEST_CASE("co-op: a player still stops at an NPC with another player beside it (#438)") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 700.0F, 0.0F, 7);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F), at(-300.0F, 0.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(150.0F, 0.0F, Pi)));
  run(field, 0.2F);
  REQUIRE(spawnNpc(field, slot));
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 1.0F);
  CHECK(field.actors().host().state().position.x > 250.0F);
  CHECK(field.actors().host().state().position.x < field.npcs().roster().positionOf(7)->x);
  CHECK_FALSE(
      bodiesOverlap(squareAt(field.actors().host().state().position, field.rules().player.radius),
                    squareAt(*field.npcs().roster().positionOf(7), 100.0F)));
}

TEST_CASE("after a load the player steps off an enemy the map spawns on him, until he plays") {
  // dwe saves anywhere (the original only at save points, where no enemy stands): a wild enemy
  // the loaded map spawns where the player was saved must not start a battle by itself.
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t loadSpawn = addNpc(map, 30.0F, 0.0F, 7);
  const std::size_t laterSpawn = addNpc(map, 830.0F, 800.0F, 8);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  field.actors().spacing().yieldOnLoad();
  REQUIRE(spawnNpc(field, loadSpawn));
  field.tick(Tick);
  const glm::vec3 enemy = *field.npcs().roster().positionOf(7);
  CHECK(enemy == glm::vec3{30.0F, 0.0F, 0.0F});
  CHECK_FALSE(
      bodiesOverlap(squareAt(field.actors().host().state().position, field.rules().player.radius),
                    squareAt(enemy, 100.0F)));
  CHECK(groundDistance(field.actors().host().state().position, enemy) < 600.0F);
  // Standing still he keeps the rule (the map's script may spawn its NPCs a few ticks later); the
  // first step ends it.
  run(field, 0.5F);
  CHECK(field.actors().spacing().yields());
  field.actors().host().setInput({.stick = {-1.0F, 0.0F}});
  field.tick(Tick);
  field.actors().host().setInput({});
  CHECK_FALSE(field.actors().spacing().yields());

  // Once he plays, the original's rule again: an NPC put on him leaves him where he stands.
  placeAt(world, field.actors().host().entity(), 800.0F, 800.0F);
  placeAt(world, field.actors().partner().entity(), 300.0F, 800.0F);
  const glm::vec3 stands = field.actors().host().state().position;
  REQUIRE(spawnNpc(field, laterSpawn));
  field.tick(Tick);
  CHECK(field.actors().host().state().position == stands);
}

TEST_CASE("the player's load rule ends with a map change") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  field.actors().spacing().yieldOnLoad();
  run(field, 0.2F);
  CHECK(field.actors().spacing().yields());
  field.enterMapAt(roomMap("next"), at(0.0F, 0.0F, 0.0F));
  CHECK_FALSE(field.actors().spacing().yields());
}

TEST_CASE("an NPC a battle took off stays off through a save until the map loads again") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t beaten = addNpc(map, 600.0F, 0.0F, 5);
  const std::size_t other = addNpc(map, -600.0F, 0.0F, 6);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, beaten));
  REQUIRE(spawnNpc(field, other));
  // btl.c: the battle's end takes the beaten enemy off until the map loads again.
  CHECK(field.npcs().absences().takeOffUntilReload(beaten));
  CHECK_FALSE(field.npcs().absences().takeOffUntilReload(beaten));
  CHECK(std::ranges::equal(field.npcs().absences().goneUntilReload(),
                           std::vector<std::size_t>{beaten}));
  CHECK_FALSE(field.npcs().roster().positionAt(beaten).has_value());

  // The save's list on a fresh load of the same map: the map's script spawns it in vain.
  scene::World loadedWorld;
  Field loaded{loadedWorld, originalRules()};
  loaded.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  const std::vector<std::size_t> saved{beaten, 99};
  loaded.npcs().absences().keepOffUntilReload(saved);
  CHECK_FALSE(spawnNpc(loaded, beaten));
  REQUIRE(spawnNpc(loaded, other));
  CHECK(std::ranges::equal(loaded.npcs().absences().goneUntilReload(),
                           std::vector<std::size_t>{beaten}));

  // Leaving and coming back loads the map whole, as the original's MAPHEAD.
  loaded.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  CHECK(loaded.npcs().absences().goneUntilReload().empty());
  REQUIRE(spawnNpc(loaded, beaten));
}

TEST_CASE("an NPC a battle sent off while it stood by comes back when the story names it (#576)") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t boss = addNpc(map, 600.0F, 0.0F, 5);
  const std::size_t beaten = addNpc(map, -600.0F, 0.0F, 6);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, boss));
  REQUIRE(spawnNpc(field, beaten));
  auto& npcs = field.npcs();
  // On the map, naming it changes nothing.
  CHECK_FALSE(npcs.absences().bringBack(5));
  REQUIRE(npcs.absences().takeOffUntilReload(boss));
  REQUIRE(npcs.absences().takeOffUntilReload(beaten, dwe::game::field::NpcAbsence::Beaten));

  CHECK(npcs.absences().bringBack(5));
  CHECK(npcs.roster().positionAt(boss) == std::optional{glm::vec3{600.0F, 0.0F, 0.0F}});
  CHECK(std::ranges::equal(npcs.absences().goneUntilReload(), std::vector<std::size_t>{beaten}));
  // The one the player beat stays off, unless the story picks it for a fight.
  CHECK_FALSE(npcs.absences().bringBack(6));
  CHECK(npcs.absences().bringBackToFight(6));
  CHECK(npcs.absences().goneUntilReload().empty());

  // One the story took off the map while it was gone never comes back.
  REQUIRE(npcs.absences().takeOffUntilReload(boss));
  CHECK_FALSE(npcs.absences().unload(5));
  CHECK_FALSE(npcs.absences().bringBackToFight(5));
}

TEST_CASE("the NPCs out of view as a battle starts are back where they stood when it ends (#596)") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t beaten = addNpc(map, 600.0F, 0.0F, 5);
  const std::size_t unseen = addNpc(map, -600.0F, 0.0F, 6);
  const std::size_t dismissed = addNpc(map, 0.0F, 600.0F, 7);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  for (const std::size_t slot : {beaten, unseen, dismissed}) {
    REQUIRE(spawnNpc(field, slot));
  }
  auto& npcs = field.npcs();
  const glm::vec3 walkedTo{-450.0F, 0.0F, 120.0F};
  placeAt(world, *npcs.roster().entityAt(unseen), walkedTo.x, walkedTo.z);
  npcs.roster().findSlot(unseen)->activeSection = 3;

  CHECK(npcs.absences().takeOffUntilReload(unseen, dwe::game::field::NpcAbsence::Unseen));
  CHECK_FALSE(npcs.absences().takeOffUntilReload(unseen, dwe::game::field::NpcAbsence::Unseen));
  CHECK(npcs.absences().takeOffUntilReload(dismissed, dwe::game::field::NpcAbsence::Unseen));
  CHECK_FALSE(npcs.roster().positionAt(unseen).has_value());
  CHECK(npcs.absences().takeOffUntilReload(beaten, dwe::game::field::NpcAbsence::Beaten));
  // The story takes one off for good before the battle ends.
  CHECK_FALSE(npcs.absences().unload(7));

  CHECK(npcs.absences().returnUnseen() == 1);
  CHECK(npcs.roster().positionAt(unseen) == std::optional{walkedTo});
  CHECK(npcs.roster().findSlot(unseen)->activeSection == 3);
  CHECK_FALSE(npcs.roster().positionAt(beaten).has_value());
  CHECK_FALSE(npcs.roster().positionAt(dismissed).has_value());
  CHECK(std::ranges::equal(npcs.absences().goneUntilReload(),
                           std::vector<std::size_t>{beaten, dismissed}));
  CHECK(npcs.absences().returnUnseen() == 0);
}

TEST_CASE("an NPC a loaded save keeps off comes back when the story names it (#576)") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t boss = addNpc(map, 600.0F, 0.0F, 5);
  const std::size_t never = addNpc(map, -600.0F, 0.0F, 6);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  field.npcs().absences().keepOffUntilReload(std::vector<std::size_t>{boss, never});
  // The map's script spawns only the first; the other is one it no longer puts there.
  CHECK_FALSE(spawnNpc(field, boss));
  CHECK(field.npcs().absences().bringBack(5));
  CHECK(field.npcs().roster().positionAt(boss).has_value());
  CHECK_FALSE(field.npcs().absences().bringBackToFight(6));
}

TEST_CASE_FIXTURE(PathNpcField,
                  "an NPC another game's field places stands as told instead of walking its path") {
  const NpcPose told{
      .slot = slot, .position = {400.0F, 0.0F, -300.0F}, .yaw = 1.0F, .motion = Motion::Walk};
  CHECK_FALSE(field.npcs().mirrors().mirror({.slot = slot + 1}));
  REQUIRE(field.npcs().mirrors().mirror(told));
  run(field, 3.0F);
  const auto poses = field.npcs().mirrors().poses();
  REQUIRE(poses.size() == 1);
  CHECK(poses.front() == told);

  REQUIRE(field.npcs().scripts().hold(7, true));
  CHECK(field.npcs().mirrors().mirror({.slot = slot, .position = {0.0F, 0.0F, 900.0F}}));
  CHECK(field.npcs().mirrors().poses().front().position == told.position);
  REQUIRE(field.npcs().scripts().hold(7, false));

  CHECK(field.npcs().mirrors().releaseMirror(slot));
  CHECK_FALSE(field.npcs().mirrors().mirrored(slot));
  run(field, 3.0F);
  CHECK(groundDistance(*field.npcs().roster().positionOf(7), told.position) > 100.0F);
}

} // namespace dwe::game::field::testing
