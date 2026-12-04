#include <dwe/game/field/field.hpp>
#include <dwe/ruleset/game_clock.hpp>

#include <doctest/doctest.h>

#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("a care scene holds the player and walks the partner to a range, toward or away") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());

  // From far, it walks up to 360 (a take distance of 10).
  dwe::scene::place(partner, {-1000.0F, 0.0F, 0.0F}, 0.0F);
  field.holdForCare(true);
  field.walkPartnerToRange(360.0F);
  field.setInput({.stick = {1.0F, 0.0F}, .run = true});
  for (int i = 0; i < 200 && field.partnerWalking(); ++i) {
    field.tick(Tick);
  }
  CHECK_FALSE(field.partnerWalking());
  CHECK(partnerDistance(field) <= 360.0F);
  CHECK(partnerDistance(field) > 300.0F);
  // The player stayed put and the game time ran.
  CHECK(field.player().position.x == doctest::Approx(0.0F));
  CHECK(field.gameTimeRan());

  // From close, it walks away past the range.
  dwe::scene::place(partner, {-100.0F, 0.0F, 0.0F}, 0.0F);
  field.walkPartnerToRange(360.0F);
  for (int i = 0; i < 200 && field.partnerWalking(); ++i) {
    field.tick(Tick);
  }
  CHECK_FALSE(field.partnerWalking());
  CHECK(partnerDistance(field) > 360.0F);
  // The two face each other.
  const glm::vec3 toPlayer = field.player().position - field.partner().position;
  CHECK(field.partner().yaw ==
        doctest::Approx(dwe::assets::yawOfDirection(toPlayer)).epsilon(1e-3));

  // Let go, the player's run starts on the next frame and moves on the one after.
  field.holdForCare(false);
  run(field, 0.1F);
  CHECK(field.player().position.x > 0.0F);
}

TEST_CASE("a care hold walks a partner from between 2.5 and 3.5 radii to beside the player") {
  // partner.c: partnerTickSleep and partnerTickPraiseScold, sub states 0 and 1: the partner walks
  // straight up until getPartnerTamerCloseness gives 2 (nearer than 2.5 radii), whatever the follow
  // would do there (partnerTickWalking only walks once its condition clip has ended).
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  const float beside = field.rules().partner.walkDistance * field.rules().partner.mover.radius;
  const float sprint = field.rules().partner.runDistance * field.rules().partner.mover.radius;
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  dwe::scene::place(partner, {-(beside + sprint) / 2.0F, 0.0F, 0.0F}, 0.0F);
  REQUIRE_FALSE(field.partnerBeside());

  field.holdForCare(true);
  field.walkPartnerToRange(beside);
  for (int i = 0; i < 200 && field.partnerWalking(); ++i) {
    field.tick(Tick);
  }
  CHECK_FALSE(field.partnerWalking());
  CHECK(field.partnerBeside());
  CHECK(field.player().position.x == doctest::Approx(0.0F));
}

TEST_CASE("a sleep's care hold stops the game time, the other care scenes keep it") {
  // partner.c: partnerTickSleep stops the game time from its first frame (stopGameTime), which
  // slides the clock and the bars off (clock.c: renderGameClock); feeding, the toilet, praise and
  // scold keep it running.
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));

  field.holdForCare(true, dwe::game::field::CareClock::Stops);
  field.tick(Tick);
  CHECK(field.heldForCare());
  CHECK_FALSE(field.gameTimeRan());
  field.holdForCare(false);
  field.tick(Tick);
  CHECK(field.gameTimeRan());

  field.holdForCare(true);
  field.tick(Tick);
  CHECK(field.gameTimeRan());
}

TEST_CASE("an item on the ground's notice holds the player while the partner follows and the time "
          "runs") {
  // tamer.c: tamerTickPickupItem (the player's state 7) holds the player only: tamerTickOverworld
  // goes on, the partner's normal state follows (partner.c: partnerTickNormal) and tickGameClock
  // runs.
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  dwe::scene::place(partner, {-500.0F, 0.0F, 0.0F}, 0.0F);
  const float before = partnerDistance(field);

  field.holdForItem(dwe::game::field::ItemHold::Ground);
  CHECK(field.heldForItem() == dwe::game::field::ItemHold::Ground);
  for (int i = 0; i < 60; ++i) {
    // The notice takes the presses: none walks the player or reaches a cell.
    field.setInput({.stick = {1.0F, 0.0F}, .run = true, .confirm = true});
    field.tick(Tick);
    CHECK(field.gameTimeRan());
    CHECK_FALSE(field.playerFree());
  }
  CHECK(field.player().position.x == doctest::Approx(0.0F));
  CHECK(partnerDistance(field) < before);

  // Let go, the player's run starts on the next frame and moves on the one after.
  field.holdForItem(dwe::game::field::ItemHold::None);
  field.setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 0.1F);
  CHECK(field.player().position.x > 0.0F);
}

TEST_CASE("a chest's notice stands the partner and turns the player to the chest") {
  // tamer.c: tamerTickTakeChest state 0: partnerSetState(0xb) (partnerTickIdle: the partner stands)
  // and entityLookAtLocation on the chest, at once; the game time runs on.
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  dwe::scene::place(partner, {-1000.0F, 0.0F, 0.0F}, 0.0F);

  field.holdForItem(dwe::game::field::ItemHold::Chest);
  const glm::vec3 chest{0.0F, 0.0F, 300.0F};
  field.turnPlayerTo(chest);
  CHECK(field.player().yaw ==
        doctest::Approx(dwe::assets::yawOfDirection(chest - field.player().position)));
  for (int i = 0; i < 60; ++i) {
    field.tick(Tick);
    CHECK(field.gameTimeRan());
  }
  CHECK(field.partner().position.x == doctest::Approx(-1000.0F));
  CHECK(field.player().position.x == doctest::Approx(0.0F));

  // partnerSetState(1): the partner follows again.
  field.holdForItem(dwe::game::field::ItemHold::None);
  run(field, 1.0F);
  CHECK(field.partner().position.x > -1000.0F);
}

TEST_CASE("a care scene runs the partner to a point and pans the camera, given back on release") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  field.holdForCare(true);
  const glm::vec3 point{800.0F, field.partner().position.y, 600.0F};
  field.panCameraByScript(point, 1.0F);
  field.walkPartnerTo(point, Motion::Run);
  bool ran = false;
  for (int i = 0; i < 200 && field.partnerWalking(); ++i) {
    field.tick(Tick);
    ran = ran || field.partner().motion == Motion::Run;
  }
  CHECK(ran);
  CHECK_FALSE(field.partnerWalking());
  CHECK(field.partner().position.x == doctest::Approx(800.0F).epsilon(0.01));
  CHECK(field.partner().position.z == doctest::Approx(600.0F).epsilon(0.01));
  run(field, 1.0F);
  REQUIRE(field.scriptCamera().has_value());
  CHECK(field.scriptCamera().value_or(glm::vec3{}).x == doctest::Approx(800.0F));
  field.holdForCare(false);
  CHECK_FALSE(field.scriptCamera().has_value());
}

TEST_CASE("a script's camera starts where the field's camera rests, not on the player") {
  // script_interp.c: scriptPauseGame only stops following the player: after a battle the camera
  // rests off the player (map.c: tickCameraFollowPlayer follows by differences), and a talk keeps
  // it there. A new map forgets the rest point.
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  const glm::vec3 rest{300.0F, 0.0F, -200.0F};
  field.setCameraRest(rest);
  field.holdForScript(true);
  REQUIRE(field.scriptCamera().has_value());
  CHECK(field.scriptCamera().value_or(glm::vec3{}).x == doctest::Approx(300.0F));
  CHECK(field.scriptCamera().value_or(glm::vec3{}).z == doctest::Approx(-200.0F));
  field.panCameraByScript(glm::vec3{0.0F}, 1.0F);
  field.tick(Tick);
  CHECK(field.scriptCamera().value_or(glm::vec3{}).x < 300.0F);
  CHECK(field.scriptCamera().value_or(glm::vec3{}).x > 200.0F);
  field.holdForScript(false);
  CHECK_FALSE(field.scriptCamera().has_value());
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  field.holdForScript(true);
  CHECK(field.scriptCamera().value_or(glm::vec3{1.0F}).x == doctest::Approx(0.0F));
}

TEST_CASE("a care walk walks from its first frame, and let go on its point the partner walks on") {
  // partner.c: tickPartnerToilet: sub state 3 starts the walk clip 2 as it sets the walk back,
  // sub state 4 lets the script go on the point with the clip still on, and partnerTickWalking
  // goes on from it. Measured on the original (the toilet by the start's house): clip 2 from the
  // frame the toilet clip ends, still clip 2 when state 1 takes over, and clip 0 only once it
  // stops by the player.
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  dwe::scene::place(partner, {900.0F, 0.0F, 300.0F}, 0.0F);
  field.holdForCare(true);
  const glm::vec3 point{900.0F, field.partner().position.y, 700.0F};
  field.walkPartnerTo(point, Motion::Walk);
  CHECK(field.partner().motion == Motion::Walk);
  for (int i = 0; i < 400 && field.partnerWalking(); ++i) {
    field.tick(Tick);
    REQUIRE(field.partner().motion == Motion::Walk);
  }
  REQUIRE_FALSE(field.partnerWalking());

  field.holdForCare(false);
  const std::optional<PartnerClip> clip = field.partnerFollowClip();
  REQUIRE(clip);
  CHECK(clip->id == PartnerWalkClip);
  CHECK(field.partner().motion == Motion::Walk);
  field.tick(Tick);
  REQUIRE(field.partnerFollowClip());
  CHECK(field.partnerFollowClip()->id != PartnerIdleClip);
}

TEST_CASE("a care walk to a point goes through walls and ends on the point's cell") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  // tickPartnerToilet: the partner runs into the toilet's hut, whose cells are walls; the clip's
  // root motion carries it with no collision test, and tickEntityWalkTo ends on the point's cell.
  MapDocument map = roomMap("room");
  fill(map, {.column = 54, .row = 30}, {.column = 54, .row = 69}, Blocked);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  dwe::scene::place(partner, {0.0F, 0.0F, 300.0F}, 0.0F);
  field.holdForCare(true);
  // The point is in the middle of its cell: the walk ends once the partner steps into it.
  const glm::vec3 point{850.0F, field.partner().position.y, 50.0F};
  field.walkPartnerTo(point, Motion::Run);
  for (int i = 0; i < 200 && field.partnerWalking(); ++i) {
    field.tick(Tick);
  }
  CHECK_FALSE(field.partnerWalking());
  CHECK(dwe::assets::originalCellAt(field.partner().position) ==
        dwe::assets::originalCellAt(point));
  CHECK(field.partner().position.x < 850.0F);
}

TEST_CASE("a pile's scene runs the partner up to the player, and leaves it where it is if near") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  const float runRange = field.rules().partner.runDistance * field.rules().partner.mover.radius;

  dwe::scene::place(partner, {-1000.0F, 0.0F, 0.0F}, 0.0F);
  field.holdForCare(true);
  field.runPartnerUp();
  bool ran = false;
  for (int i = 0; i < 200 && field.partnerWalking(); ++i) {
    field.tick(Tick);
    ran = ran || field.partner().motion == Motion::Run;
  }
  CHECK(ran);
  CHECK_FALSE(field.partnerWalking());
  CHECK(partnerDistance(field) <= runRange);

  dwe::scene::place(partner, {-100.0F, 0.0F, 0.0F}, 0.0F);
  field.runPartnerUp();
  field.tick(Tick);
  CHECK_FALSE(field.partnerWalking());
  CHECK(field.partner().position.x == doctest::Approx(-100.0F));
  field.holdForCare(false);
}

TEST_CASE("an evolution walks the partner up to its running distance, and not from nearer") {
  // partner.c: partnerTickEvolving sub state 1 walks the partner (clip 2) until
  // getPartnerTamerCloseness > 0: 3.5 radii (measured: from 1196 away it stops 414 short, radius
  // 120), through a wall: only the clip's momentum moves it (anim.c: tickAnimation; measured, it
  // crosses the hut in front of the player); one already that near does not move.
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const dwe::assets::CollisionCell wall = dwe::assets::originalCellAt({-600.0F, 0.0F, 0.0F});
  fill(map, {.column = wall.column - 1, .row = wall.row - 1},
       {.column = wall.column + 1, .row = wall.row + 1}, Blocked);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  auto& partner = world.registry().get<dwe::scene::Transform>(field.partnerEntity());
  const float runRange = field.rules().partner.runDistance * field.rules().partner.mover.radius;

  dwe::scene::place(partner, {-1000.0F, 0.0F, 0.0F}, 0.0F);
  field.holdForCare(true, dwe::game::field::CareClock::Stops);
  field.walkPartnerUp();
  bool ran = false;
  bool walked = false;
  for (int i = 0; i < 400 && field.partnerWalking(); ++i) {
    field.tick(Tick);
    ran = ran || field.partner().motion == Motion::Run;
    walked = walked || field.partner().motion == Motion::Walk;
  }
  CHECK(walked);
  CHECK_FALSE(ran);
  CHECK_FALSE(field.partnerWalking());
  CHECK(partnerDistance(field) <= runRange);
  CHECK(partnerDistance(field) >
        field.rules().partner.walkDistance * field.rules().partner.mover.radius);
  CHECK_FALSE(field.gameTimeRan());

  const float near = 50.0F - runRange;
  dwe::scene::place(partner, {near, 0.0F, 0.0F}, 0.0F);
  field.walkPartnerUp();
  field.tick(Tick);
  CHECK_FALSE(field.partnerWalking());
  CHECK(field.partner().position.x == doctest::Approx(near));
  field.holdForCare(false);
}

} // namespace dwe::game::field::testing
