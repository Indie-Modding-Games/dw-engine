#include <Field.hpp>
#include <GameClock.hpp>

#include <doctest/doctest.h>

#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

glm::vec3 scriptedCamera(const Field& field) {
  REQUIRE(field.stage().camera().scripted().has_value());
  return field.stage().camera().scripted().value_or(glm::vec3{});
}

// A care scene holds the player, with the partner far to the left.
void holdWithPartnerFar(scene::World& world, Field& field) {
  placeAt(world, field.actors().partner().entity(), -1000.0F, 0.0F);
  field.stage().holds().holdForCare(true);
}

// With the partner put at world (x, 0), a care walk (or run) up to the player ends at once and
// leaves it there.
void checkLeftWhereItIs(scene::World& world, Field& field, float x, Motion motion) {
  placeAt(world, field.actors().partner().entity(), x, 0.0F);
  if (motion == Motion::Run) {
    field.actors().care().runUp();
  } else {
    field.actors().care().walkUp();
  }
  field.tick(Tick);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(field.actors().partner().state().position.x == doctest::Approx(x));
  field.stage().holds().holdForCare(false);
}

} // namespace

TEST_CASE_FIXTURE(
    RoomField, "a care scene holds the player and walks the partner to a range, toward or away") {

  // From far, it walks up to 360 (a take distance of 10).
  holdWithPartnerFar(world, field);
  field.actors().care().walkToRange(360.0F);
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  tickWhileWalking(field, 200);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(partnerDistance(field) <= 360.0F);
  CHECK(partnerDistance(field) > 300.0F);
  // The player stayed put and the game time ran.
  CHECK(field.actors().host().state().position.x == doctest::Approx(0.0F));
  CHECK(field.actors().timing().gameTimeRan());

  // From close, it walks away past the range.
  placeAt(world, field.actors().partner().entity(), -100.0F, 0.0F);
  field.actors().care().walkToRange(360.0F);
  tickWhileWalking(field, 200);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(partnerDistance(field) > 360.0F);
  // The two face each other.
  CHECK(field.actors().partner().state().yaw == doctest::Approx(yawToPlayer(field)).epsilon(1e-3));

  // Let go, the player's run starts on the next frame and moves on the one after.
  field.stage().holds().holdForCare(false);
  run(field, 0.1F);
  CHECK(field.actors().host().state().position.x > 0.0F);
}

TEST_CASE_FIXTURE(RoomField, "a care walk ends while a script holds the field too") {
  // A pile right as the player talks to a gym's machine: the scene waits for this run, and the
  // script for the course the scene keeps waiting.
  holdWithPartnerFar(world, field);
  field.actors().care().runUp();
  field.tick(Tick);
  field.stage().holds().holdForScript(true);
  tickWhileWalking(field, 200);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(partnerDistance(field) <= partnerRunRange(field));

  // The scene over, the script still has the player.
  field.stage().holds().holdForCare(false);
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 0.5F);
  CHECK(field.actors().host().state().position.x == doctest::Approx(0.0F));
  field.stage().holds().holdForScript(false);
  run(field, 0.5F);
  CHECK(field.actors().host().state().position.x > 0.0F);
}

TEST_CASE_FIXTURE(
    RoomField, "a care hold walks a partner from between 2.5 and 3.5 radii to beside the player") {
  // partner.c: partnerTickSleep and partnerTickPraiseScold, sub states 0 and 1: the partner walks
  // straight up until getPartnerTamerCloseness gives 2 (nearer than 2.5 radii), whatever the follow
  // would do there (partnerTickWalking only walks once its condition clip has ended).
  const float beside = partnerWalkRange(field);
  const float sprint = partnerRunRange(field);
  placeAt(world, field.actors().partner().entity(), -(beside + sprint) / 2.0F, 0.0F);
  REQUIRE_FALSE(field.actors().partnerBeside());

  field.stage().holds().holdForCare(true);
  field.actors().care().walkToRange(beside);
  tickWhileWalking(field, 200);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(field.actors().partnerBeside());
  CHECK(field.actors().host().state().position.x == doctest::Approx(0.0F));
}

TEST_CASE_FIXTURE(RoomField,
                  "a sleep's care hold stops the game time, the other care scenes keep it") {
  // partner.c: partnerTickSleep stops the game time from its first frame (stopGameTime), which
  // slides the clock and the bars off (clock.c: renderGameClock); feeding, the toilet, praise and
  // scold keep it running.

  field.stage().holds().holdForCare(true, CareClock::Stops);
  field.tick(Tick);
  CHECK(field.stage().holds().heldForCare());
  CHECK_FALSE(field.actors().timing().gameTimeRan());
  field.stage().holds().holdForCare(false);
  field.tick(Tick);
  CHECK(field.actors().timing().gameTimeRan());

  field.stage().holds().holdForCare(true);
  field.tick(Tick);
  CHECK(field.actors().timing().gameTimeRan());
}

TEST_CASE_FIXTURE(
    RoomField,
    "an item on the ground's notice holds the player while the partner follows and the time "
    "runs") {
  // tamer.c: tamerTickPickupItem (the player's state 7) holds the player only: tamerTickOverworld
  // goes on, the partner's normal state follows (partner.c: partnerTickNormal) and tickGameClock
  // runs.
  placeAt(world, field.actors().partner().entity(), -500.0F, 0.0F);
  const float before = partnerDistance(field);

  field.stage().holds().holdForItem(ItemHold::Ground);
  CHECK(field.stage().holds().heldForItem() == ItemHold::Ground);
  for (int i = 0; i < 60; ++i) {
    // The notice takes the presses: none walks the player or reaches a cell.
    field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true, .confirm = true});
    field.tick(Tick);
    CHECK(field.actors().timing().gameTimeRan());
    CHECK_FALSE(field.actors().timing().playerFree());
  }
  CHECK(field.actors().host().state().position.x == doctest::Approx(0.0F));
  CHECK(partnerDistance(field) < before);

  // Let go, the player's run starts on the next frame and moves on the one after.
  field.stage().holds().holdForItem(ItemHold::None);
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 0.1F);
  CHECK(field.actors().host().state().position.x > 0.0F);
}

TEST_CASE_FIXTURE(RoomField,
                  "a chest's notice stands the partner and turns the player to the chest") {
  // tamer.c: tamerTickTakeChest state 0: partnerSetState(0xb) (partnerTickIdle: the partner stands)
  // and entityLookAtLocation on the chest, at once; the game time runs on.
  placeAt(world, field.actors().partner().entity(), -1000.0F, 0.0F);

  field.stage().holds().holdForItem(ItemHold::Chest);
  const glm::vec3 chest{0.0F, 0.0F, 300.0F};
  field.actors().host().turnTo(chest);
  CHECK(field.actors().host().state().yaw ==
        doctest::Approx(assets::yawOfDirection(chest - field.actors().host().state().position)));
  for (int i = 0; i < 60; ++i) {
    field.tick(Tick);
    CHECK(field.actors().timing().gameTimeRan());
  }
  CHECK(field.actors().partner().state().position.x == doctest::Approx(-1000.0F));
  CHECK(field.actors().host().state().position.x == doctest::Approx(0.0F));

  // partnerSetState(1): the partner follows again.
  field.stage().holds().holdForItem(ItemHold::None);
  run(field, 1.0F);
  CHECK(field.actors().partner().state().position.x > -1000.0F);
}

TEST_CASE_FIXTURE(
    RoomField,
    "a care scene runs the partner to a point and pans the camera, given back on release") {
  field.stage().holds().holdForCare(true);
  const glm::vec3 point{800.0F, field.actors().partner().state().position.y, 600.0F};
  field.stage().camera().pan(point, 1.0F);
  field.actors().care().walkTo(point, Motion::Run);
  CHECK(tickWhileWalking(field, 200).ran);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(field.actors().partner().state().position.x == doctest::Approx(800.0F).epsilon(0.01));
  CHECK(field.actors().partner().state().position.z == doctest::Approx(600.0F).epsilon(0.01));
  run(field, 1.0F);
  CHECK(scriptedCamera(field).x == doctest::Approx(800.0F));
  field.stage().holds().holdForCare(false);
  CHECK_FALSE(field.stage().camera().scripted().has_value());
}

TEST_CASE_FIXTURE(RoomField,
                  "a script's camera starts where the field's camera rests, not on the player") {
  // script_interp.c: scriptPauseGame only stops following the player: after a battle the camera
  // rests off the player (map.c: tickCameraFollowPlayer follows by differences), and a talk keeps
  // it there. A new map forgets the rest point.
  const glm::vec3 rest{300.0F, 0.0F, -200.0F};
  field.stage().camera().setRest(rest);
  field.stage().holds().holdForScript(true);
  const glm::vec3 camera = scriptedCamera(field);
  CHECK(camera.x == doctest::Approx(300.0F));
  CHECK(camera.z == doctest::Approx(-200.0F));
  field.stage().camera().pan(glm::vec3{0.0F}, 1.0F);
  field.tick(Tick);
  CHECK(field.stage().camera().scripted().value_or(glm::vec3{}).x < 300.0F);
  CHECK(field.stage().camera().scripted().value_or(glm::vec3{}).x > 200.0F);
  field.stage().holds().holdForScript(false);
  CHECK_FALSE(field.stage().camera().scripted().has_value());
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  field.stage().holds().holdForScript(true);
  CHECK(field.stage().camera().scripted().value_or(glm::vec3{1.0F}).x == doctest::Approx(0.0F));
}

TEST_CASE_FIXTURE(
    RoomField,
    "a care walk walks from its first frame, and let go on its point the partner walks on") {
  // partner.c: tickPartnerToilet: sub state 3 starts the walk clip 2 as it sets the walk back,
  // sub state 4 lets the script go on the point with the clip still on, and partnerTickWalking
  // goes on from it. Measured on the original (the toilet by the start's house): clip 2 from the
  // frame the toilet clip ends, still clip 2 when state 1 takes over, and clip 0 only once it
  // stops by the player.
  placeAt(world, field.actors().partner().entity(), 900.0F, 300.0F);
  field.stage().holds().holdForCare(true);
  const glm::vec3 point{900.0F, field.actors().partner().state().position.y, 700.0F};
  field.actors().care().walkTo(point, Motion::Walk);
  CHECK(field.actors().partner().state().motion == Motion::Walk);
  for (int i = 0; i < 400 && field.actors().care().walking(); ++i) {
    field.tick(Tick);
    REQUIRE(field.actors().partner().state().motion == Motion::Walk);
  }
  REQUIRE_FALSE(field.actors().care().walking());

  field.stage().holds().holdForCare(false);
  const std::optional<PartnerClip> clip = field.actors().partner().followClip();
  REQUIRE(clip);
  CHECK(clip->id == PartnerWalkClip);
  CHECK(field.actors().partner().state().motion == Motion::Walk);
  field.tick(Tick);
  REQUIRE(field.actors().partner().followClip());
  CHECK(field.actors().partner().followClip()->id != PartnerIdleClip);
}

TEST_CASE("a care walk to a point goes through walls and ends on the point's cell") {
  scene::World world;
  Field field{world, originalRules()};
  // tickPartnerToilet: the partner runs into the toilet's hut, whose cells are walls; the clip's
  // root motion carries it with no collision test, and tickEntityWalkTo ends on the point's cell.
  MapDocument map = roomMap("room");
  fill(map, {.column = 54, .row = 30}, {.column = 54, .row = 69}, Blocked);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  placeAt(world, field.actors().partner().entity(), 0.0F, 300.0F);
  field.stage().holds().holdForCare(true);
  // The point is in the middle of its cell: the walk ends once the partner steps into it.
  const glm::vec3 point{850.0F, field.actors().partner().state().position.y, 50.0F};
  field.actors().care().walkTo(point, Motion::Run);
  tickWhileWalking(field, 200);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(assets::originalCellAt(field.actors().partner().state().position) ==
        assets::originalCellAt(point));
  CHECK(field.actors().partner().state().position.x < 850.0F);
}

TEST_CASE_FIXTURE(
    RoomField,
    "a pile's scene runs the partner up to the player, and leaves it where it is if near") {
  const float runRange = partnerRunRange(field);

  holdWithPartnerFar(world, field);
  field.actors().care().runUp();
  CHECK(tickWhileWalking(field, 200).ran);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(partnerDistance(field) <= runRange);

  checkLeftWhereItIs(world, field, -100.0F, Motion::Run);
}

TEST_CASE("an evolution walks the partner up to its running distance, and not from nearer") {
  // partner.c: partnerTickEvolving sub state 1 walks the partner (clip 2) until
  // getPartnerTamerCloseness > 0: 3.5 radii (measured: from 1196 away it stops 414 short, radius
  // 120), through a wall: only the clip's momentum moves it (anim.c: tickAnimation; measured, it
  // crosses the hut in front of the player); one already that near does not move.
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const assets::CollisionCell wall = assets::originalCellAt({-600.0F, 0.0F, 0.0F});
  fill(map, {.column = wall.column - 1, .row = wall.row - 1},
       {.column = wall.column + 1, .row = wall.row + 1}, Blocked);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  const float runRange = partnerRunRange(field);

  placeAt(world, field.actors().partner().entity(), -1000.0F, 0.0F);
  field.stage().holds().holdForCare(true, CareClock::Stops);
  field.actors().care().walkUp();
  const PartnerWalk walk = tickWhileWalking(field, 400);
  CHECK(walk.walked);
  CHECK_FALSE(walk.ran);
  CHECK_FALSE(field.actors().care().walking());
  CHECK(partnerDistance(field) <= runRange);
  CHECK(partnerDistance(field) > partnerWalkRange(field));
  CHECK_FALSE(field.actors().timing().gameTimeRan());

  checkLeftWhereItIs(world, field, 50.0F - runRange, Motion::Walk);
}

} // namespace dwe::game::field::testing
