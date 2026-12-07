#include <ActorSpacing.hpp>
#include <Field.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <optional>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("a placed partner stays where it was put, close to the player") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  // A script let go: the partner would make room.
  field.stage().holds().holdForScript(true);
  field.tick(Tick);
  field.stage().holds().holdForScript(false);
  field.actors().spacing().placeAt(field.actors().partner().entity(), {0.0F, 0.0F, 192.0F}, Pi);
  run(field, 1.0F);
  CHECK(field.actors().partner().state().position.z == doctest::Approx(192.0F));
  CHECK(field.actors().partner().state().position.x == doctest::Approx(0.0F));
}

TEST_CASE("the partner follows, keeps its distance and stops") {
  scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(-1500.0F, 0.0F, Pi / 2.0F));
  const float radius = field.rules().partner.mover.radius;

  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  bool ran = false;
  for (int i = 0; i < 150; ++i) {
    field.tick(Tick);
    ran = ran || field.actors().partner().state().motion == Motion::Run;
  }
  CHECK(ran);
  // It runs slower than the player (870 against 1000 per second), so it falls behind but keeps up.
  CHECK(field.actors().partner().state().position.x > 0.0F);
  CHECK(partnerDistance(field) < 1000.0F);

  field.actors().host().setInput({});
  run(field, 3.0F);
  CHECK(field.actors().partner().state().motion == Motion::Idle);
  CHECK(partnerDistance(field) < (field.rules().partner.walkDistance * radius) + 1.0F);
  CHECK(partnerDistance(field) > (field.rules().partner.walkDistance * radius) - 50.0F);
  // While waiting it looks at the player.
  // The original's _atan is good to about one of its 4096ths of a turn.
  const float off =
      std::remainder(field.actors().partner().state().yaw - yawToPlayer(field), 2.0F * Pi);
  CHECK(std::abs(off) <= 2.0F * 2.0F * Pi / 4096.0F);
  CHECK(field.actors().partner().placement().teleports() == 0);
}

TEST_CASE("the partner follows the player's trail around a wall") {
  auto map = roomMap("room");
  // A wall across the room at z 0 to 100 with a door at its east end (x 1500 to 2000).
  fill(map, {.column = 30, .row = 50}, {.column = 64, .row = 50}, Blocked);
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(-1000.0F, -1000.0F));

  // Run east to the door, south through it, then west on the other side.
  const auto go = [&](glm::vec2 stick, float seconds) {
    field.actors().host().setInput({.stick = stick, .run = true});
    run(field, seconds);
  };
  go({1.0F, 0.0F}, 2.7F);  // x -1000 -> 1700
  go({0.0F, -1.0F}, 2.2F); // z -1000 -> 1200
  go({-1.0F, 0.0F}, 2.5F); // x 1700 -> -800
  field.actors().host().setInput({});
  run(field, 6.0F);
  CHECK(field.actors().partner().state().position.z > 100.0F); // on the player's side of the wall
  CHECK(partnerDistance(field) < partnerWalkRange(field) + 1.0F);
  CHECK(field.actors().partner().placement().teleports() == 0);
}

TEST_CASE("a partner in a closed pocket walks through its wall to the player, as the original") {
  // map.c: partnerTickCollision ignores what entityCheckCollision says about the map (10): the
  // original's partner keeps out of walls only by its trail.
  auto map = roomMap("room");
  fill(map, {.column = 35, .row = 35}, {.column = 41, .row = 41}, Blocked);
  fill(map, {.column = 37, .row = 37}, {.column = 39, .row = 39}, 0); // a closed pocket
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  placeAt(world, field.actors().partner().entity(), -1150.0F, -1150.0F);
  run(field, 3.0F);
  CHECK(field.actors().partner().placement().teleports() == 0);
  CHECK(partnerDistance(field) < partnerWalkRange(field) + 1.0F);
}

TEST_CASE("a partner that cannot step for a second is placed behind the player") {
  // The engine's rescue: the original's goes by its camera (isTileOffScreen).
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  field.actors().partner().setClips(stillPartnerClips());
  placeAt(world, field.actors().partner().entity(), -1150.0F, -1150.0F);
  run(field, 1.5F);
  CHECK(field.actors().partner().placement().teleports() >= 1);
  CHECK(partnerDistance(field) < 400.0F);
  // Behind the player, who faces +Z.
  CHECK(field.actors().partner().state().position.z < field.actors().host().state().position.z);
}

TEST_CASE("a partner whose model moves no root on its walks and run goes at its rules' speeds") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  assets::ClipMotions clips = stillPartnerClips();
  clips[3] = clips[2];
  clips[0] = {.steps = std::vector<assets::RootStep>(20), .repeatFrom = 0, .rootless = true};
  for (auto& [clip, motion] : clips) {
    motion.rootless = true;
  }
  field.actors().partner().setClips(clips);
  placeAt(world, field.actors().partner().entity(), -1150.0F, -1150.0F);
  bool walked = false;
  for (int i = 0; i < 300; ++i) {
    field.tick(Tick);
    walked = walked || field.actors().partner().state().motion == Motion::Walk;
  }
  CHECK(field.actors().partner().placement().teleports() == 0);
  CHECK(walked);
  CHECK(partnerDistance(field) < partnerWalkRange(field) + 1.0F);
}

TEST_CASE("a partner left too far comes back from the first cell out of view toward it") {
  // map.c: getClosestTileOffScreen: the original brings its partner from off screen; a sulking one
  // walks while the player runs and falls behind, and it must not be seen to jump.
  scene::World world;
  FieldRules rules = originalRules();
  rules.partner.teleportDistance = 1500.0F;
  Field field{world, rules};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  field.actors().partner().setClips(stillPartnerClips());
  // A view 650 units around the player.
  field.actors().partner().cues().setOffScreenTest([&field](glm::vec3 point) {
    return glm::distance(glm::vec2{point.x, point.z},
                         glm::vec2{field.actors().host().state().position.x,
                                   field.actors().host().state().position.z}) > 650.0F;
  });
  const auto teleportsFromFar = [&] {
    placeAt(world, field.actors().partner().entity(), 1850.0F, 0.0F);
    run(field, 0.1F);
    return field.actors().partner().placement().teleports();
  };
  CHECK(teleportsFromFar() == 1);
  // The first cell out of view on the partner's side, not behind the player.
  CHECK(field.actors().partner().state().position.x >= 650.0F);
  CHECK(field.actors().partner().state().position.x <= 750.0F);
  CHECK(std::abs(field.actors().partner().state().position.z) <= 50.0F);

  // Far but in view, it is left where it is.
  field.actors().partner().cues().setOffScreenTest([](glm::vec3) { return false; });
  CHECK(teleportsFromFar() == 1);
  CHECK(field.actors().partner().state().position.x > 1800.0F);
}

TEST_CASE("a script's hold stands the partner on its idle clip until it lets go") {
  // overworld.c: setMovementEnabled(1, 1) from scriptPauseGame puts the partner in state 11;
  // partner.c: partnerTickIdle starts its clip 0 once and nothing else runs. Measured on the
  // original (04_jijimon_house_interior, talking to Tokomon while Agumon ran up): state 11 and
  // animation 0 at once, still on it and in place 400 frames later with a direction held.
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-1500.0F, 0.0F, Pi / 2.0F));
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 1.5F);
  REQUIRE(field.actors().partner().followClip());
  CHECK(field.actors().partner().followClip()->id != PartnerIdleClip);

  const PartnerClip before = *field.actors().partner().followClip();
  field.stage().holds().holdForScript(true);
  const std::optional<PartnerClip> held = field.actors().partner().followClip();
  REQUIRE(held);
  CHECK(held->id == PartnerIdleClip);
  CHECK(held->starts != before.starts);
  const glm::vec3 where = field.actors().partner().state().position;
  run(field, 10.0F);
  CHECK(field.actors().partner().followClip() == held);
  CHECK(field.actors().partner().state().position == where);

  // Let go, it follows again.
  field.stage().holds().holdForScript(false);
  run(field, 1.0F);
  CHECK(field.actors().partner().state().position != where);
}

TEST_CASE("after a script the partner makes room by the player, then stops") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  const auto& rules = field.rules();
  const float touching = rules.player.radius + rules.partner.mover.radius;
  const float stops = rules.partner.walkDistance * rules.partner.mover.radius;
  // Entering a map it stands spawnDistance behind the player and stays there, as the original.
  run(field, 1.0F);
  CHECK(partnerDistance(field) == doctest::Approx(rules.partner.spawnDistance));

  const auto releaseWithPartnerAt = [&](float x, float z) {
    field.stage().holds().holdForScript(true);
    placeAt(world, field.actors().partner().entity(), x, z);
    run(field, 0.5F);
    CHECK(partnerDistance(field) == doctest::Approx(std::hypot(x, z)));
    field.stage().holds().holdForScript(false);
    field.tick(Tick);
    CHECK(field.actors().partner().state().motion == Motion::Walk);
    run(field, 2.0F);
    CHECK(field.actors().partner().state().motion == Motion::Idle);
    CHECK(partnerDistance(field) > touching);
    CHECK(partnerDistance(field) < stops);
    // Then it looks back at the player.
    CHECK(field.actors().partner().state().yaw ==
          doctest::Approx(yawToPlayer(field)).epsilon(1e-3));
  };

  SUBCASE("left against the player's side, it steps straight away") {
    releaseWithPartnerAt(60.0F, 0.0F);
    CHECK(field.actors().partner().state().position.z == doctest::Approx(0.0F));
    CHECK(field.actors().partner().state().position.x > 0.0F);
  }
  SUBCASE("left between the camera and the player, it also steps out of the camera's line") {
    // The map's camera looks toward -Z: +Z is nearer the camera.
    releaseWithPartnerAt(0.0F, 60.0F);
    CHECK(std::abs(field.actors().partner().state().position.x) >= (touching * 0.75F) - 1.0F);
  }
  CHECK(field.actors().partner().placement().teleports() == 0);
}

TEST_CASE_FIXTURE(
    RoomField,
    "the partner's size follows its species: follow distances, and a release check if bigger") {
  // Standing still 260 away: within 2.5 radii of 120 (300).
  placeAt(world, field.actors().partner().entity(), 260.0F, 0.0F);
  run(field, 0.5F);
  CHECK(field.actors().partner().state().position.x == doctest::Approx(260.0F));
  // A small species (radius 90) walks up to under 225; zero keeps the size.
  field.actors().spacing().setPartnerRadius(0.0F);
  CHECK(field.rules().partner.mover.radius == doctest::Approx(120.0F));
  field.actors().spacing().setPartnerRadius(90.0F);
  run(field, 1.0F);
  CHECK(partnerDistance(field) < 225.0F);
  // A big one (radius 300) standing there now stands in the player: it is set apart.
  field.actors().spacing().setPartnerRadius(300.0F);
  field.tick(Tick);
  CHECK_FALSE(bodiesOverlap(squareAt(field.actors().host().state().position, 100.0F),
                            squareAt(field.actors().partner().state().position, 300.0F)));
}

} // namespace dwe::game::field::testing
