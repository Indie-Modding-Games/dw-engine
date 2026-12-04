#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("the release rule leaves characters standing apart where they are") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  run(field, 0.5F);
  const glm::vec3 player = field.player().position;
  const glm::vec3 partner = field.partner().position;
  CHECK(field.separateActors("test") == 0);
  CHECK(field.player().position == player);
  CHECK(field.partner().position == partner);
  CHECK(field.overlapEpisodes() == 0);
}

TEST_CASE("the release rule puts a partner left on the player on the nearest free spot") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  const auto& rules = field.rules();
  placeAt(world, field.partnerEntity(), 40.0F, 10.0F);
  CHECK(field.separateActors("test") == 1);
  // The player stays; the partner touches it no more, close by and on the side it was.
  CHECK(field.player().position == glm::vec3{0.0F});
  CHECK_FALSE(dwe::game::field::squaresOverlap(
      squareAt(field.player().position, rules.player.radius),
      squareAt(field.partner().position, rules.partner.mover.radius)));
  CHECK(partnerDistance(field) < rules.partner.walkDistance * rules.partner.mover.radius);
  CHECK(field.partner().position.x > 0.0F);
  // Snapped, not slid: nothing to draw between two places.
  const auto& transform = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  CHECK(transform.previousPosition == transform.position);
}

TEST_CASE("a scripted walk bumps on its clip's step, into what lies ahead or, the player, anyone") {
  // map.c: entityCheckCollision steps the walker by its clip's momentum (entityMoveForward);
  // entityCheckEntityCollision then tests the edges it moves toward, or the player's whole square.
  // The partner stands against the player, east of it.
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Walk = 4;
  dwe::assets::ClipMotions clips;
  clips[Walk].steps = {{}, {.forward = 12}};
  clips[Walk].repeatFrom = 1;
  field.setPartnerClips(dwe::assets::ClipMotions{clips});
  auto& registry = world.registry();
  registry.emplace<dwe::game::field::CharacterClipMotions>(
      field.playerEntity(), std::make_shared<const dwe::assets::ClipMotions>(clips));
  const auto walk = [&](dwe::scene::Entity entity, glm::vec3 toward, std::size_t frame) {
    registry.get<dwe::scene::Transform>(entity).yaw = dwe::assets::yawOfDirection(toward);
    registry.emplace_or_replace<dwe::game::field::ClipRootMotion>(
        entity, dwe::game::field::ClipRootMotion{.clip = Walk, .frame = frame});
    return field.scriptWalkBumps(entity);
  };
  const glm::vec3 east{1.0F, 0.0F, 0.0F};
  const glm::vec3 west{-1.0F, 0.0F, 0.0F};
  const glm::vec3 north{0.0F, 0.0F, 1.0F};
  const float reach = field.rules().player.radius + field.rules().partner.mover.radius;
  placeAt(world, field.partnerEntity(), reach - 20.0F, 0.0F);
  // Walking away, east, it goes on; walking back, west, it bumps.
  CHECK_FALSE(walk(field.partnerEntity(), east, 1));
  CHECK(walk(field.partnerEntity(), west, 1));
  // On its clip's first frame it has no momentum yet (startAnimation): no edge moves.
  CHECK_FALSE(walk(field.partnerEntity(), west, 0));
  // Sideways, its edge clears the smaller player's square: it goes on.
  CHECK_FALSE(walk(field.partnerEntity(), north, 1));
  // The player walking away from the partner it stands against bumps all the same.
  CHECK(walk(field.playerEntity(), west, 1));
  // Far apart, nobody bumps.
  placeAt(world, field.partnerEntity(), reach + 100.0F, 0.0F);
  CHECK_FALSE(walk(field.partnerEntity(), west, 1));
  CHECK_FALSE(walk(field.playerEntity(), east, 1));
}

TEST_CASE("a step under one unit moves no edge into the collision test") {
  using dwe::game::field::GroundSquare;
  using dwe::game::field::leadingEdgesTouch;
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
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  // A pillar of 3 x 3 cells around world (1050, 1050).
  fill(map, {.column = 59, .row = 59}, {.column = 61, .row = 61}, Blocked);
  field.enterMapAt(map, at(-1000.0F, -1000.0F, 0.0F));
  const MapCollision& grid = field.collision();
  const auto blockedAt = [&](glm::vec3 position) {
    return grid.isBlocked(dwe::assets::collisionCellAt(position));
  };
  SUBCASE("the partner") {
    placeAt(world, field.partnerEntity(), 1050.0F, 1050.0F);
    CHECK(field.separateActors("test") == 1);
    CHECK_FALSE(blockedAt(field.partner().position));
    CHECK(dwe::game::field::fitsOnGrid(grid, field.partner().position,
                                       field.rules().partner.mover.radius));
  }
  SUBCASE("the player") {
    placeAt(world, field.playerEntity(), 1050.0F, 1050.0F);
    placeAt(world, field.partnerEntity(), -1000.0F, -1000.0F);
    CHECK(field.separateActors("test") == 1);
    CHECK_FALSE(blockedAt(field.player().position));
    CHECK(groundDistance(field.player().position, {1050.0F, 0.0F, 1050.0F}) < 400.0F);
  }
}

TEST_CASE("a partner placed by the player keeps off the NPCs, and a map entry checks them too") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  // Right where the partner appears, spawnDistance behind the player facing +Z.
  const std::size_t slot = addNpc(map, 0.0F, -200.0F, 9);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, slot));
  placeAt(world, field.partnerEntity(), -1500.0F, -1500.0F);
  // Too far: it is placed by the player, not on the NPC.
  run(field, 0.1F);
  CHECK(field.partnerTeleports() >= 1);
  CHECK_FALSE(Field::overlaps(squareAt(field.partner().position, 120.0F),
                              squareAt(*field.npcs().positionOf(9), 100.0F)));
}

TEST_CASE("a care scene or a script let go with the partner on the player sets them apart") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  run(field, 0.2F);
  const auto apart = [&] {
    return !Field::overlaps(squareAt(field.player().position, 100.0F),
                            squareAt(field.partner().position, 120.0F));
  };
  SUBCASE("care: at once") {
    field.holdForCare(true);
    placeAt(world, field.partnerEntity(), 5.0F, 5.0F);
    field.tick(Tick);
    field.holdForCare(false);
    field.tick(Tick);
    CHECK(apart());
  }
  SUBCASE("a script: the partner walks off first, and is never snapped if that is enough") {
    field.holdForScript(true);
    placeAt(world, field.partnerEntity(), 60.0F, 0.0F);
    field.tick(Tick);
    field.holdForScript(false);
    run(field, 2.0F);
    CHECK(apart());
    CHECK(field.partner().position.z == doctest::Approx(0.0F));
  }
  SUBCASE("a script, the partner left in an NPC away from the player: it is set apart") {
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 620.0F, 0.0F, 4);
    field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
    REQUIRE(spawnNpc(field, slot));
    field.holdForScript(true);
    placeAt(world, field.partnerEntity(), 600.0F, 0.0F);
    field.tick(Tick);
    field.holdForScript(false);
    field.tick(Tick);
    field.tick(Tick);
    CHECK_FALSE(Field::overlaps(squareAt(field.partner().position, 120.0F),
                                squareAt(*field.npcs().positionOf(4), 100.0F)));
  }
  run(field, 2.0F);
  CHECK(field.overlapEpisodes() == 0);
}

TEST_CASE("the overlap watch logs a player standing on the partner once per episode") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  run(field, 0.2F);
  placeAt(world, field.partnerEntity(), 10.0F, 0.0F);
  run(field, 0.5F);
  CHECK(field.overlapEpisodes() == 0);
  run(field, 1.0F);
  CHECK(field.overlapEpisodes() == 1);
  run(field, 1.0F);
  CHECK(field.overlapEpisodes() == 1);
}

} // namespace dwe::game::field::testing
