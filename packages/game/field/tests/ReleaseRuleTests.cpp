#include <ActorSpacing.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("the release rule leaves characters standing apart where they are") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  run(field, 0.5F);
  const glm::vec3 player = field.actors().host().state().position;
  const glm::vec3 partner = field.actors().partner().state().position;
  CHECK(field.actors().spacing().separate("test") == 0);
  CHECK(field.actors().host().state().position == player);
  CHECK(field.actors().partner().state().position == partner);
  CHECK(field.actors().spacing().watch().episodes() == 0);
}

TEST_CASE("the release rule puts a partner left on the player on the nearest free spot") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  const auto& rules = field.rules();
  placeAt(world, field.actors().partner().entity(), 40.0F, 10.0F);
  CHECK(field.actors().spacing().separate("test") == 1);
  // The player stays; the partner touches it no more, close by and on the side it was.
  CHECK(field.actors().host().state().position == glm::vec3{0.0F});
  CHECK_FALSE(squaresOverlap(
      squareAt(field.actors().host().state().position, rules.player.radius),
      squareAt(field.actors().partner().state().position, rules.partner.mover.radius)));
  CHECK(partnerDistance(field) < rules.partner.walkDistance * rules.partner.mover.radius);
  CHECK(field.actors().partner().state().position.x > 0.0F);
  // Snapped, not slid: nothing to draw between two places.
  const auto& transform = world.registry().get<scene::Transform>(field.actors().partner().entity());
  CHECK(transform.previousPosition == transform.position);
}

TEST_CASE("a scripted walk bumps on its clip's step, into what lies ahead or, the player, anyone") {
  // map.c: entityCheckCollision steps the walker by its clip's momentum (entityMoveForward);
  // entityCheckEntityCollision then tests the edges it moves toward, or the player's whole square.
  // The partner stands against the player, east of it.
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Walk = 4;
  assets::ClipMotions clips;
  clips[Walk].steps = {{}, {.forward = 12}};
  clips[Walk].repeatFrom = 1;
  field.actors().partner().setClips(assets::ClipMotions{clips});
  auto& registry = world.registry();
  registry.emplace<CharacterClipMotions>(field.actors().host().entity(),
                                         std::make_shared<const assets::ClipMotions>(clips));
  const auto walk = [&](scene::Entity entity, glm::vec3 toward, std::size_t frame) {
    registry.get<scene::Transform>(entity).yaw = assets::yawOfDirection(toward);
    registry.emplace_or_replace<ClipRootMotion>(entity,
                                                ClipRootMotion{.clip = Walk, .frame = frame});
    return field.actors().spacing().scriptWalkBumps(entity);
  };
  const glm::vec3 east{1.0F, 0.0F, 0.0F};
  const glm::vec3 west{-1.0F, 0.0F, 0.0F};
  const glm::vec3 north{0.0F, 0.0F, 1.0F};
  const float reach = field.rules().player.radius + field.rules().partner.mover.radius;
  placeAt(world, field.actors().partner().entity(), reach - 20.0F, 0.0F);
  // Walking away, east, it goes on; walking back, west, it bumps.
  CHECK_FALSE(walk(field.actors().partner().entity(), east, 1));
  CHECK(walk(field.actors().partner().entity(), west, 1));
  // On its clip's first frame it has no momentum yet (startAnimation): no edge moves.
  CHECK_FALSE(walk(field.actors().partner().entity(), west, 0));
  // Sideways, its edge clears the smaller player's square: it goes on.
  CHECK_FALSE(walk(field.actors().partner().entity(), north, 1));
  // The player walking away from the partner it stands against bumps all the same.
  CHECK(walk(field.actors().host().entity(), west, 1));
  // Far apart, nobody bumps.
  placeAt(world, field.actors().partner().entity(), reach + 100.0F, 0.0F);
  CHECK_FALSE(walk(field.actors().partner().entity(), west, 1));
  CHECK_FALSE(walk(field.actors().host().entity(), east, 1));
}

TEST_CASE("a step under one unit moves no edge into the collision test") {
  const GroundSquare walker{.centre = {0.0F, 0.0F}, .half = 100.0F};
  // Above it and overlapping: only a step north (+z) reaches it.
  const GroundSquare above{.centre = {0.0F, 150.0F}, .half = 100.0F};
  CHECK(leadingEdgesTouch(walker, {0.0F, 8.0F}, above));
  CHECK_FALSE(leadingEdgesTouch(walker, {0.0F, -8.0F}, above));
  // A narrower one above: the east edge misses it, and a sliver of north under one unit moves no
  // north edge, a whole unit does.
  const GroundSquare narrow{.centre = {0.0F, 150.0F}, .half = 60.0F};
  CHECK_FALSE(leadingEdgesTouch(walker, {8.0F, 0.9F}, narrow));
  CHECK(leadingEdgesTouch(walker, {8.0F, 1.0F}, narrow));
  // East of it: only a step east reaches it.
  const GroundSquare beside{.centre = {150.0F, 0.0F}, .half = 100.0F};
  CHECK(leadingEdgesTouch(walker, {8.0F, 0.5F}, beside));
  CHECK_FALSE(leadingEdgesTouch(walker, {-8.0F, 0.5F}, beside));
}

TEST_CASE("the release rule takes a character out of a wall, and the player only out of one") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = pillarRoom();
  field.enterMapAt(map, at(-1000.0F, -1000.0F, 0.0F));
  const MapCollision& grid = field.terrain().collision();
  const auto blockedAt = [&](glm::vec3 position) {
    return grid.isBlocked(assets::collisionCellAt(position));
  };
  SUBCASE("the partner") {
    placeAt(world, field.actors().partner().entity(), 1050.0F, 1050.0F);
    CHECK(field.actors().spacing().separate("test") == 1);
    CHECK_FALSE(blockedAt(field.actors().partner().state().position));
    CHECK(fitsOnGrid(grid, field.actors().partner().state().position,
                     field.rules().partner.mover.radius));
  }
  SUBCASE("the player") {
    placeAt(world, field.actors().host().entity(), 1050.0F, 1050.0F);
    placeAt(world, field.actors().partner().entity(), -1000.0F, -1000.0F);
    CHECK(field.actors().spacing().separate("test") == 1);
    CHECK_FALSE(blockedAt(field.actors().host().state().position));
    CHECK(groundDistance(field.actors().host().state().position, {1050.0F, 0.0F, 1050.0F}) <
          400.0F);
  }
}

TEST_CASE("a partner placed by the player keeps off the NPCs, and a map entry checks them too") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  // Right where the partner appears, spawnDistance behind the player facing +Z.
  const std::size_t slot = addNpc(map, 0.0F, -200.0F, 9);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, slot));
  placeAt(world, field.actors().partner().entity(), -1500.0F, -1500.0F);
  // Too far: it is placed by the player, not on the NPC.
  run(field, 0.1F);
  CHECK(field.actors().partner().placement().teleports() >= 1);
  CHECK_FALSE(bodiesOverlap(squareAt(field.actors().partner().state().position, 120.0F),
                            squareAt(*field.npcs().roster().positionOf(9), 100.0F)));
}

TEST_CASE("a care scene or a script let go with the partner on the player sets them apart") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  run(field, 0.2F);
  const auto apart = [&] {
    return !bodiesOverlap(squareAt(field.actors().host().state().position, 100.0F),
                          squareAt(field.actors().partner().state().position, 120.0F));
  };
  SUBCASE("care: at once") {
    field.stage().holds().holdForCare(true);
    placeAt(world, field.actors().partner().entity(), 5.0F, 5.0F);
    field.tick(Tick);
    field.stage().holds().holdForCare(false);
    field.tick(Tick);
    CHECK(apart());
  }
  SUBCASE("a script: the partner walks off first, and is never snapped if that is enough") {
    field.stage().holds().holdForScript(true);
    placeAt(world, field.actors().partner().entity(), 60.0F, 0.0F);
    field.tick(Tick);
    field.stage().holds().holdForScript(false);
    run(field, 2.0F);
    CHECK(apart());
    CHECK(field.actors().partner().state().position.z == doctest::Approx(0.0F));
  }
  SUBCASE("a script, the partner left in an NPC away from the player: it is set apart") {
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 620.0F, 0.0F, 4);
    field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
    REQUIRE(spawnNpc(field, slot));
    field.stage().holds().holdForScript(true);
    placeAt(world, field.actors().partner().entity(), 600.0F, 0.0F);
    field.tick(Tick);
    field.stage().holds().holdForScript(false);
    field.tick(Tick);
    field.tick(Tick);
    CHECK_FALSE(bodiesOverlap(squareAt(field.actors().partner().state().position, 120.0F),
                              squareAt(*field.npcs().roster().positionOf(4), 100.0F)));
  }
  run(field, 2.0F);
  CHECK(field.actors().spacing().watch().episodes() == 0);
}

TEST_CASE("the overlap watch logs a player standing on the partner once per episode") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  run(field, 0.2F);
  placeAt(world, field.actors().partner().entity(), 10.0F, 0.0F);
  run(field, 0.5F);
  CHECK(field.actors().spacing().watch().episodes() == 0);
  run(field, 1.0F);
  CHECK(field.actors().spacing().watch().episodes() == 1);
  run(field, 1.0F);
  CHECK(field.actors().spacing().watch().episodes() == 1);
}

} // namespace dwe::game::field::testing
