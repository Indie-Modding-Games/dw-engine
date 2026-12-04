#include <dwe/game/field/field.hpp>
#include <dwe/ruleset/game_clock.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <numbers>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("the stick moves the player relative to the map's camera") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F));
  // The camera looks toward world -Z, like File City's: up on the stick goes there.
  CHECK(glm::distance(field.cameraForward(), glm::vec3{0.0F, 0.0F, -1.0F}) < 1e-5F);

  // 20 frames of the original in a second: the first starts the run and does not move
  // (anim.c: startAnimation), the other 19 step 50 each.
  field.setInput({.stick = {0.0F, 1.0F}, .run = true});
  run(field, 1.0F);
  CHECK(field.player().position.z == doctest::Approx(-950.0F).epsilon(1e-3));
  CHECK(field.player().position.x == doctest::Approx(0.0F));
  CHECK(field.player().motion == Motion::Run);
  CHECK(std::abs(field.player().yaw) == doctest::Approx(Pi));

  // Walking is another clip: its first frame stands too, then 19 steps of 20.
  field.setInput({.stick = {1.0F, 0.0F}, .run = false});
  run(field, 1.0F);
  CHECK(field.player().position.x == doctest::Approx(380.0F).epsilon(1e-3));
  CHECK(field.player().motion == Motion::Walk);
  CHECK(field.player().yaw == doctest::Approx(Pi / 2.0F));

  field.setInput({.stick = {0.1F, 0.1F}}); // inside the dead zone
  run(field, 0.5F);
  CHECK(field.player().position.x == doctest::Approx(380.0F).epsilon(1e-3));
  CHECK(field.player().motion == Motion::Idle);

  // The scene components follow.
  const auto& transform = world.registry().get<dwe::scene::Transform>(field.playerEntity());
  CHECK(transform.position == field.player().position);
  CHECK(world.registry().get<dwe::scene::ModelRef>(field.playerEntity()).asset ==
        "digimon/species_g/model");
  CHECK(world.first<dwe::scene::PartnerTag>() == field.partnerEntity());
  CHECK(world.registry().get<dwe::scene::PlayerTag>(field.playerEntity()).player ==
        dwe::game::field::HostPlayerId);
  CHECK(world.registry().get<dwe::scene::PartnerTag>(field.partnerEntity()).player ==
        dwe::game::field::HostPlayerId);
}

TEST_CASE("the same input gives the same move at any tick rate") {
  auto map = roomMap("room");
  fill(map, {.column = 60, .row = 30}, {.column = 60, .row = 69}, Blocked);
  glm::vec3 reference{};
  bool first = true;
  for (const float tick :
       {1.0F / 20.0F, 1.0F / 30.0F, 1.0F / 60.0F, 1.0F / 120.0F, 1.0F / 240.0F}) {
    dwe::scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(map, at(0.0F, 0.0F));
    field.setInput(
        {.stick = {0.8F, 0.6F}, .run = true}); // toward the wall at x 1000, sliding along it
    run(field, 1.2F, tick);
    const glm::vec3 end = field.player().position;
    // Steps of 40 along x: the one to 920 would put the probe past the wall at 1000, so the
    // player stops at 880 (map.c: entityCheckCollision tests the whole step) and slides.
    CHECK(end.x == doctest::Approx(880.0F).epsilon(1e-4));
    if (first) {
      reference = end;
      first = false;
    }
    CHECK(glm::distance(end, reference) < 0.5F);
  }
}

TEST_CASE(
    "the player steps on the original's frames, turning on the press and stopping on release") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  field.tick(Tick);
  // tamer.c: tamerTickWalkingState turns the player on the frame the pad is read; a press from
  // standing starts a frame on its own tick. The run starts there and does not move yet.
  field.setInput({.stick = {1.0F, 0.0F}, .run = true});
  field.tick(Tick);
  CHECK(field.player().yaw == doctest::Approx(Pi / 2.0F));
  CHECK(field.player().position.x == doctest::Approx(0.0F));
  CHECK(field.player().motion == Motion::Run);
  // A frame is three ticks: 50 on each frame's tick, nothing on the two between.
  std::vector<float> xs;
  for (int i = 0; i < 6; ++i) {
    field.tick(Tick);
    xs.push_back(field.player().position.x);
  }
  CHECK(xs == std::vector<float>{0.0F, 0.0F, 50.0F, 50.0F, 50.0F, 100.0F});
  // Let go: the next frame stands at once, without another step.
  field.setInput({});
  run(field, 3.0F * Tick);
  CHECK(field.player().position.x == doctest::Approx(100.0F));
  CHECK(field.player().motion == Motion::Idle);
  run(field, 0.5F);
  CHECK(field.player().position.x == doctest::Approx(100.0F));
}

TEST_CASE("against a wall straight ahead the player turns 0x50 aside and slides") {
  auto map = roomMap("room");
  // A wall across the way up (world -Z), from z -500 to -600.
  fill(map, {.column = 30, .row = 44}, {.column = 70, .row = 44}, Blocked);
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F, Pi)); // the partner behind, out of the way
  field.setInput({.stick = {0.0F, 1.0F}, .run = true});
  run(field, 0.6F);
  // map.c: entityCheckCollision tests the whole step: the step to -450 would put the probe in the
  // wall, so the player stops at -400, short of touching it.
  CHECK(field.player().position.z == doctest::Approx(-400.0F));
  // map.c: collisionGrace: up (0x800) is blocked, 0xC00 (right) is free: the player turns 0x50
  // toward it and moves the step's part along the wall, 50 * sin(0x50) a frame.
  CHECK(dwe::assets::yawToOriginal(field.player().yaw) == 0x850);
  const float x = field.player().position.x;
  CHECK(x > 0.0F);
  run(field, 0.3F);
  CHECK(field.player().position.x - x == doctest::Approx(6.0F * 50.0F * 0.1224F).epsilon(0.02));
  CHECK(field.player().position.z == doctest::Approx(-400.0F));
}

TEST_CASE("a step aside of a wall's edge goes on along the turned facing, not along the wall") {
  auto map = roomMap("room");
  // A wall's corner: an overhang ahead (world -Z) and a ledge the player stands in, as it can after
  // a battle's retreat (the original tests only where a whole step ends).
  fill(map, {.column = 55, .row = 38}, {.column = 61, .row = 43}, Blocked);
  fill(map, {.column = 55, .row = 44}, {.column = 57, .row = 44}, Blocked);
  const glm::vec3 start{788.0F, 0.0F, -506.0F};
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(start.x, start.z, dwe::assets::yawFromOriginal(0xEEB)));
  field.placeAt(field.partnerEntity(), {1300.0F, 0.0F, -300.0F}, Pi);
  field.setInput({.stick = {std::numbers::sqrt2_v<float> / 2.0F,
                            std::numbers::sqrt2_v<float> / 2.0F}}); // up and right: 0xA00
  run(field, 0.5F);
  // map.c: collisionGrace: up (0x800) is blocked, right (0xC00) free: the player turns 0x50 toward
  // it. anim.c: applyRootMomentum moves it along 0xA50 and tests the map no more, so it walks into
  // the overhang until every side is blocked; it does not slide along the wall (measured in the
  // original: 0xA50 and (+78, +61) in 30 frames).
  CHECK(dwe::assets::yawToOriginal(field.player().yaw) == 0xA50);
  const glm::vec3 moved = field.player().position - start;
  CHECK(moved.x == doctest::Approx(63.0F).epsilon(0.02));
  CHECK(moved.z == doctest::Approx(-49.0F).epsilon(0.02));
  run(field, 0.5F);
  CHECK(glm::distance(field.player().position, start + moved) < 0.5F);
}

TEST_CASE("the game clock counts minutes while the player plays and wraps at midnight") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  dwe::ruleset::GameClock clock{dwe::ruleset::ClockRules{}};
  // The owner of the game loop advances the clock by the ticks that ran game time.
  const auto play = [&](float seconds) {
    const int ticks = static_cast<int>(std::lround(seconds / Tick));
    for (int i = 0; i < ticks; ++i) {
      field.tick(Tick);
      if (field.gameTimeRan()) {
        clock.advance(Tick);
      }
    }
  };
  play(1.0F);
  // Before the first map nothing plays.
  CHECK(clock.time().hour == 8);
  CHECK(clock.time().minute == 0);
  field.enterMapAt(roomMap("town"), at(0.0F, 0.0F));
  play(90.0F);
  CHECK(clock.time().hour == 9);
  CHECK(clock.time().minute == 30);
  clock.jumpTo(23, 59);
  play(1.0F);
  CHECK(clock.time().hour == 0);
  CHECK(clock.time().minute == 0);
}

TEST_CASE("up on the stick follows the map's camera rounded to an eighth of a turn") {
  MapDocument map = roomMap("town");
  // A camera looking a little to the side of straight ahead (-Z in the world).
  map.camera.viewpoint = {100, -2000, 4000};
  map.camera.reference = {0, 0, 0};
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F));
  CHECK(std::abs(field.cameraForward().x) < 1e-5F);
  CHECK(std::abs(std::abs(field.cameraForward().z) - 1.0F) < 1e-5F);
}

} // namespace dwe::game::field::testing
