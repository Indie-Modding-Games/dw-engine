#include <Field.hpp>
#include <GameClock.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <numbers>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

// Checks where the player stands across the screen and how it moves.
void checkHost(const Field& field, const doctest::Approx& x, Motion motion) {
  CHECK(field.actors().host().state().position.x == x);
  CHECK(field.actors().host().state().motion == motion);
}

} // namespace

TEST_CASE("the stick moves the player relative to the map's camera") {
  scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F));
  // The camera looks toward world -Z, like File City's: up on the stick goes there.
  CHECK(glm::distance(field.stage().camera().forward(), glm::vec3{0.0F, 0.0F, -1.0F}) < 1e-5F);

  // 20 frames of the original in a second: the first starts the run and does not move
  // (anim.c: startAnimation), the other 19 step 50 each.
  field.actors().host().setInput({.stick = {0.0F, 1.0F}, .run = true});
  run(field, 1.0F);
  CHECK(field.actors().host().state().position.z == doctest::Approx(-950.0F).epsilon(1e-3));
  checkHost(field, doctest::Approx(0.0F), Motion::Run);
  CHECK(std::abs(field.actors().host().state().yaw) == doctest::Approx(Pi));

  // Walking is another clip: its first frame stands too, then 19 steps of 20.
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = false});
  run(field, 1.0F);
  checkHost(field, doctest::Approx(380.0F).epsilon(1e-3), Motion::Walk);
  CHECK(field.actors().host().state().yaw == doctest::Approx(Pi / 2.0F));

  field.actors().host().setInput({.stick = {0.1F, 0.1F}}); // inside the dead zone
  run(field, 0.5F);
  checkHost(field, doctest::Approx(380.0F).epsilon(1e-3), Motion::Idle);

  // The scene components follow.
  const auto& transform = world.registry().get<scene::Transform>(field.actors().host().entity());
  CHECK(transform.position == field.actors().host().state().position);
  CHECK(world.registry().get<scene::ModelRef>(field.actors().host().entity()).asset ==
        "digimon/species_g/model");
  CHECK(world.first<scene::PartnerTag>() == field.actors().partner().entity());
  CHECK(world.registry().get<scene::PlayerTag>(field.actors().host().entity()).player ==
        HostPlayerId);
  CHECK(world.registry().get<scene::PartnerTag>(field.actors().partner().entity()).player ==
        HostPlayerId);
}

TEST_CASE("sprinting runs 40% faster and walking ignores it") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  // Half a second: the run's first frame stands, then 9 steps of 50 * 1.4.
  field.actors().host().setInput({.stick = {0.0F, 1.0F}, .run = true, .sprint = true});
  run(field, 0.5F);
  CHECK(field.actors().host().state().position.z == doctest::Approx(-630.0F).epsilon(1e-3));
  checkHost(field, doctest::Approx(0.0F), Motion::Run);
  // A walk keeps its own pace: its first frame stands, then 9 steps of 20.
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = false, .sprint = true});
  run(field, 0.5F);
  checkHost(field, doctest::Approx(180.0F).epsilon(1e-3), Motion::Walk);
}

TEST_CASE("the same input gives the same move at any tick rate") {
  auto map = roomMap("room");
  fill(map, {.column = 60, .row = 30}, {.column = 60, .row = 69}, Blocked);
  glm::vec3 reference{};
  bool first = true;
  for (const float tick :
       {1.0F / 20.0F, 1.0F / 30.0F, 1.0F / 60.0F, 1.0F / 120.0F, 1.0F / 240.0F}) {
    scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(map, at(0.0F, 0.0F));
    field.actors().host().setInput(
        {.stick = {0.8F, 0.6F}, .run = true}); // toward the wall at x 1000, sliding along it
    run(field, 1.2F, tick);
    const glm::vec3 end = field.actors().host().state().position;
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
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  field.tick(Tick);
  // tamer.c: tamerTickWalkingState turns the player on the frame the pad is read; a press from
  // standing starts a frame on its own tick. The run starts there and does not move yet.
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  field.tick(Tick);
  CHECK(field.actors().host().state().yaw == doctest::Approx(Pi / 2.0F));
  checkHost(field, doctest::Approx(0.0F), Motion::Run);
  // A frame is three ticks: 50 on each frame's tick, nothing on the two between.
  std::vector<float> xs;
  for (int i = 0; i < 6; ++i) {
    field.tick(Tick);
    xs.push_back(field.actors().host().state().position.x);
  }
  CHECK(xs == std::vector<float>{0.0F, 0.0F, 50.0F, 50.0F, 50.0F, 100.0F});
  // Let go: the next frame stands at once, without another step.
  field.actors().host().setInput({});
  run(field, 3.0F * Tick);
  checkHost(field, doctest::Approx(100.0F), Motion::Idle);
  run(field, 0.5F);
  CHECK(field.actors().host().state().position.x == doctest::Approx(100.0F));
}

TEST_CASE("against a wall straight ahead the player turns 0x50 aside and slides") {
  auto map = roomMap("room");
  // A wall across the way up (world -Z), from z -500 to -600.
  fill(map, {.column = 30, .row = 44}, {.column = 70, .row = 44}, Blocked);
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F, Pi)); // the partner behind, out of the way
  field.actors().host().setInput({.stick = {0.0F, 1.0F}, .run = true});
  run(field, 0.6F);
  // map.c: entityCheckCollision tests the whole step: the step to -450 would put the probe in the
  // wall, so the player stops at -400, short of touching it.
  CHECK(field.actors().host().state().position.z == doctest::Approx(-400.0F));
  // map.c: collisionGrace: up (0x800) is blocked, 0xC00 (right) is free: the player turns 0x50
  // toward it and moves the step's part along the wall, 50 * sin(0x50) a frame.
  CHECK(assets::yawToOriginal(field.actors().host().state().yaw) == 0x850);
  const float x = field.actors().host().state().position.x;
  CHECK(x > 0.0F);
  run(field, 0.3F);
  CHECK(field.actors().host().state().position.x - x ==
        doctest::Approx(6.0F * 50.0F * 0.1224F).epsilon(0.02));
  CHECK(field.actors().host().state().position.z == doctest::Approx(-400.0F));
}

TEST_CASE("a step aside of a wall's edge goes on along the turned facing, not along the wall") {
  auto map = roomMap("room");
  // A wall's corner: an overhang ahead (world -Z) and a ledge the player stands in, as it can after
  // a battle's retreat (the original tests only where a whole step ends).
  fill(map, {.column = 55, .row = 38}, {.column = 61, .row = 43}, Blocked);
  fill(map, {.column = 55, .row = 44}, {.column = 57, .row = 44}, Blocked);
  const glm::vec3 start{788.0F, 0.0F, -506.0F};
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(start.x, start.z, assets::yawFromOriginal(0xEEB)));
  field.actors().spacing().placeAt(field.actors().partner().entity(), {1300.0F, 0.0F, -300.0F}, Pi);
  field.actors().host().setInput(
      {.stick = {std::numbers::sqrt2_v<float> / 2.0F,
                 std::numbers::sqrt2_v<float> / 2.0F}}); // up and right: 0xA00
  run(field, 0.5F);
  // map.c: collisionGrace: up (0x800) is blocked, right (0xC00) free: the player turns 0x50 toward
  // it. anim.c: applyRootMomentum moves it along 0xA50 and tests the map no more, so it walks into
  // the overhang until every side is blocked; it does not slide along the wall (measured in the
  // original: 0xA50 and (+78, +61) in 30 frames).
  CHECK(assets::yawToOriginal(field.actors().host().state().yaw) == 0xA50);
  const glm::vec3 moved = field.actors().host().state().position - start;
  CHECK(moved.x == doctest::Approx(63.0F).epsilon(0.02));
  CHECK(moved.z == doctest::Approx(-49.0F).epsilon(0.02));
  run(field, 0.5F);
  CHECK(glm::distance(field.actors().host().state().position, start + moved) < 0.5F);
}

TEST_CASE("the game clock counts minutes while the player plays and wraps at midnight") {
  scene::World world;
  Field field{world, originalRules()};
  ruleset::GameClock clock{ruleset::ClockRules{}};
  // The owner of the game loop advances the clock by the ticks that ran game time.
  const auto play = [&](float seconds) {
    const int ticks = static_cast<int>(std::lround(seconds / Tick));
    for (int i = 0; i < ticks; ++i) {
      field.tick(Tick);
      if (field.actors().timing().gameTimeRan()) {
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
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(map, at(0.0F, 0.0F));
  CHECK(std::abs(field.stage().camera().forward().x) < 1e-5F);
  CHECK(std::abs(std::abs(field.stage().camera().forward().z) - 1.0F) < 1e-5F);
}

TEST_CASE("the whole view lasts until the camera is let go or another map comes") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  const auto shown = [&field] {
    field.stage().holds().holdForScript(true);
    field.stage().camera().whole() = true;
    return field.stage().camera().whole();
  };
  CHECK(shown());
  field.stage().holds().holdForScript(false);
  CHECK_FALSE(field.stage().camera().whole());
  CHECK(shown());
  field.enterMapAt(roomMap("other"), at(0.0F, 0.0F));
  CHECK_FALSE(field.stage().camera().whole());
}

} // namespace dwe::game::field::testing
