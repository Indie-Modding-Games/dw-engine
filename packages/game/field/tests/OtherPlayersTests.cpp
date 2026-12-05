#include <Field.hpp>
#include <FieldGrid.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

// The room with a guest player at world (500, 0).
struct GuestField : RoomField {
  GuestField() { REQUIRE(field.actors().guests().add(GuestPlayerId, at(500.0F, 0.0F))); }
};

struct HostAndGuest {
  CharacterState host;
  CharacterState guest;
};

// Runs the host and the guest on their own sticks for a second and gives where they end.
HostAndGuest runBoth(Field& field, glm::vec2 hostStick, glm::vec2 guestStick) {
  CHECK(field.actors().guests().setInput(HostPlayerId, {.stick = hostStick, .run = true}));
  CHECK(field.actors().guests().setInput(GuestPlayerId, {.stick = guestStick, .run = true}));
  run(field, 1.0F);
  const auto host = field.actors().guests().player(HostPlayerId);
  const auto guest = field.actors().guests().player(GuestPlayerId);
  REQUIRE(host.has_value());
  REQUIRE(guest.has_value());
  return {.host = *host, .guest = *guest};
}

} // namespace

TEST_CASE_FIXTURE(GuestField,
                  "host and guest bodies use independent movement commands in one field") {
  REQUIRE(field.actors().guests().count() == 2);

  CHECK(field.actors().guests().player(HostPlayerId)->position == glm::vec3{0.0F, 0.0F, 0.0F});
  CHECK(field.actors().guests().player(GuestPlayerId)->position == glm::vec3{500.0F, 0.0F, 0.0F});
  CHECK(field.actors().guests().playerEntity(GuestPlayerId).has_value());
  CHECK(world.registry()
            .get<scene::PlayerTag>(*field.actors().guests().playerEntity(GuestPlayerId))
            .player == GuestPlayerId);
  CHECK_FALSE(field.actors().guests().setInput(2, {.stick = {1.0F, 0.0F}, .run = true}));

  const auto [host, guest] = runBoth(field, {0.0F, 1.0F}, {1.0F, 0.0F});
  CHECK(host.position.z == doctest::Approx(-950.0F).epsilon(1e-3));
  CHECK(host.position.x == doctest::Approx(0.0F));
  CHECK(guest.position.x == doctest::Approx(1450.0F).epsilon(1e-3));
  CHECK(guest.position.z == doctest::Approx(0.0F));
  CHECK(host.motion == Motion::Run);
  CHECK(guest.motion == Motion::Run);
}

TEST_CASE("a field holds up to three guests, each by its id, and lets any of them go") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  for (PlayerId id = 1; id < MaxFieldPlayers; ++id) {
    REQUIRE(field.actors().guests().add(id, at(600.0F * static_cast<float>(id), 0.0F)));
    REQUIRE(field.actors().guests().addPartner(id, "models/guest_partner", 50.0F));
  }
  CHECK(field.actors().guests().count() == 4);
  CHECK_FALSE(field.actors().guests().add(2, at(-600.0F, 0.0F)));
  CHECK_FALSE(field.actors().guests().add(HostPlayerId, at(-600.0F, 0.0F)));
  CHECK_FALSE(field.actors().guests().add(4, at(-600.0F, 0.0F)));

  const auto body = *field.actors().guests().playerEntity(2);
  const auto partner = *field.actors().guests().partnerEntity(2);
  CHECK(field.actors().guests().remove(2));
  CHECK_FALSE(field.actors().guests().remove(2));
  CHECK(field.actors().guests().count() == 3);
  CHECK_FALSE(field.actors().guests().player(2).has_value());
  CHECK_FALSE(field.actors().guests().partner(2).has_value());
  // Nothing of it stays in the world: no body, no stray partner.
  CHECK_FALSE(world.registry().valid(body));
  CHECK_FALSE(world.registry().valid(partner));
  CHECK(field.actors().guests().player(1)->position.x == doctest::Approx(600.0F));
  CHECK(field.actors().guests().player(3)->position.x == doctest::Approx(1800.0F));
  // Its id is free again: a player that comes back is a new body.
  CHECK(field.actors().guests().add(2, at(1200.0F, 0.0F)));
}

TEST_CASE("players who join or come back stand around the host, each on a free spot") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(1900.0F, 0.0F));
  const float radius = field.rules().player.radius;
  const float spacing = (radius * 2.0F) + 25.0F;
  const auto apart = [](glm::vec3 a, glm::vec3 b, float reach) {
    return std::max(std::abs(a.x - b.x), std::abs(a.z - b.z)) >= reach;
  };
  for (PlayerId id = 1; id < MaxFieldPlayers; ++id) {
    REQUIRE(field.actors().guests().addNearHost(id));
    REQUIRE(field.actors().guests().addPartner(id, "models/guest_partner", 50.0F));
  }
  const auto spreadOut = [&] {
    const glm::vec3 host = field.actors().host().state().position;
    for (PlayerId id = 1; id < MaxFieldPlayers; ++id) {
      const glm::vec3 spot = field.actors().guests().player(id)->position;
      CHECK(spot.x + radius <= 2000.0F);
      CHECK(glm::distance(spot, host) <= spacing * 2.0F * std::numbers::sqrt2_v<float>);
      CHECK(apart(spot, host, radius * 2.0F));
      CHECK(apart(spot, field.actors().partner().state().position,
                  radius + field.rules().partner.mover.radius));
      for (PlayerId other = 1; other < id; ++other) {
        CHECK(apart(spot, field.actors().guests().player(other)->position, radius * 2.0F));
      }
    }
  };
  spreadOut();
  CHECK(field.actors().guests().remove(2));
  REQUIRE(field.actors().guests().addNearHost(2));
  for (const PlayerId other : {PlayerId{1}, PlayerId{3}}) {
    CHECK(apart(field.actors().guests().player(2)->position,
                field.actors().guests().partner(other)->position, radius + 50.0F));
  }
  spreadOut();
  CHECK(field.actors().guests().remove(3));
  CHECK_FALSE(field.actors().guests().add(3, at(field.actors().guests().player(1)->position.x,
                                                field.actors().guests().player(1)->position.z)));
}

TEST_CASE_FIXTURE(GuestField,
                  "a driven guest stands where its owner says, not where its input walks it") {
  CHECK_FALSE(field.actors().guests().drive(3, CharacterState{}));

  CHECK(field.actors().guests().drive(GuestPlayerId,
                                      CharacterState{.position = {700.0F, 0.0F, -300.0F},
                                                     .yaw = Pi / 2.0F,
                                                     .motion = Motion::Run}));
  CHECK(field.actors().guests().setInput(GuestPlayerId, {.stick = {-1.0F, 0.0F}, .run = true}));
  run(field, 0.5F);
  auto guest = field.actors().guests().player(GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(guest->position == glm::vec3{700.0F, 0.0F, -300.0F});
  CHECK(guest->yaw == doctest::Approx(Pi / 2.0F));
  CHECK(guest->motion == Motion::Run);

  // Placed again by the host (a map entry), it walks from its input until it is driven again.
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  const glm::vec3 placed = field.actors().guests().player(GuestPlayerId)->position;
  CHECK(placed != glm::vec3{700.0F, 0.0F, -300.0F});
  CHECK(field.actors().guests().setInput(GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  CHECK(field.actors().guests().player(GuestPlayerId)->position.x > placed.x);
}

TEST_CASE("held exits keep every map change closed, without the filter's notice") {
  const MapDocument town = townWithSpawnExit();

  for (const bool held : {false, true}) {
    scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(town, at(100.0F, -500.0F));
    field.triggers().exits().hold(held);
    field.actors().host().setInput({.run = true, .moveTarget = glm::vec3{100.0F, 0.0F, -900.0F}});
    run(field, 3.0F);
    CHECK(field.transition().mapChangePending() != held);
    CHECK_FALSE(field.triggers().exits().takeClosed().has_value());
  }
}

TEST_CASE("the guest follows its own click-to-move path") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-1000.0F, 0.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(0.0F, 0.0F)));

  CHECK(field.actors().guests().setInput(
      GuestPlayerId, {.run = true, .moveTarget = glm::vec3{500.0F, 0.0F, 0.0F}}));
  run(field, 2.0F);

  const auto guest = field.actors().guests().player(GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(guest->position.x == doctest::Approx(500.0F).epsilon(0.5));
  CHECK(guest->position.z == doctest::Approx(0.0F).epsilon(0.5));
}

TEST_CASE("the guest waits on its warp until the host enters the next map") {
  const MapDocument town = townWithSpawnExit();

  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(500.0F, 0.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(100.0F, -700.0F)));
  const glm::vec3 target{100.0F, 0.0F, -900.0F};
  CHECK(assets::collisionCellAt(target) == CollisionCell{.column = 51, .row = 41});
  REQUIRE(field.actors().guests().setInput(GuestPlayerId, {.run = true, .moveTarget = target}));
  run(field, 5.0F);

  CHECK(field.actors().guests().waitingAtWarp(GuestPlayerId));
  CHECK_FALSE(field.transition().mapChangePending());
  const auto guest = field.actors().guests().player(GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(field.triggers().warpsOn(
      field.terrain().collision().trigger(assets::originalCellAt(guest->position)).value_or(0)));
  const glm::vec3 waitingPosition = guest->position;
  CHECK(field.actors().guests().setInput(GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  CHECK(field.actors().guests().player(GuestPlayerId)->position == waitingPosition);

  const MapDocument house = roomMap("house");
  field.enterMapAt(house, at(500.0F, 0.0F));
  CHECK_FALSE(field.actors().guests().waitingAtWarp(GuestPlayerId));
}

TEST_CASE("co-op: two players walking into each other pass through (#438)") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-200.0F, 0.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(200.0F, 0.0F, Pi)));

  const auto [host, guest] = runBoth(field, {1.0F, 0.0F}, {-1.0F, 0.0F});
  CHECK(host.position.x > 200.0F);
  CHECK(guest.position.x < -200.0F);
}

TEST_CASE("co-op: a guest walks through the host's partner (#438)") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-500.0F, 0.0F), at(0.0F, 0.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(500.0F, 0.0F, Pi)));

  CHECK(field.actors().guests().setInput(GuestPlayerId, {.stick = {-1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  const auto guest = field.actors().guests().player(GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(guest->position.x < field.actors().partner().state().position.x - 200.0F);
}

TEST_CASE("a partner left on another player's body walks off it to its own player (#413)") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, -Pi / 2.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(-600.0F, 600.0F)));
  REQUIRE(field.actors().guests().drive(GuestPlayerId,
                                        CharacterState{.position = {-1200.0F, 0.0F, 0.0F}}));
  scene::place(world.registry().get<scene::Transform>(field.actors().partner().entity()),
               {-1200.0F, 0.0F, 0.0F}, Pi / 2.0F);

  run(field, 3.0F);

  CHECK(field.actors().partner().placement().teleports() == 0);
  CHECK(partnerDistance(field) < partnerWalkRange(field) + 1.0F);
}

TEST_CASE_FIXTURE(GuestField, "map entry keeps the guest beside the host in the shared map") {

  field.enterMapAt(map, at(1000.0F, 0.0F));
  const auto host = field.actors().guests().player(HostPlayerId);
  const auto guest = field.actors().guests().player(GuestPlayerId);
  REQUIRE(host.has_value());
  REQUIRE(guest.has_value());
  CHECK(glm::distance(host->position, guest->position) >= 200.0F);
  CHECK(glm::distance(host->position, guest->position) < 500.0F);
  CHECK(guest->position != glm::vec3{500.0F, 0.0F, 0.0F});
}

TEST_CASE("the guest's partner follows the guest, not the host") {
  scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(-1500.0F, 0.0F));
  CHECK_FALSE(field.actors().guests().addPartner(GuestPlayerId, "models/guest_partner", 120.0F));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(0.0F, 0.0F)));
  REQUIRE(field.actors().guests().addPartner(GuestPlayerId, "models/guest_partner", 120.0F));
  const auto entity = field.actors().guests().partnerEntity(GuestPlayerId);
  REQUIRE(entity.has_value());
  CHECK(world.registry().get<scene::ModelRef>(*entity).asset == "models/guest_partner");
  const auto placed = field.actors().guests().partner(GuestPlayerId);
  REQUIRE(placed.has_value());
  CHECK(glm::distance(placed->position, glm::vec3{0.0F, 0.0F, 0.0F}) < 400.0F);

  CHECK(field.actors().guests().setInput(GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  const auto guest = field.actors().guests().player(GuestPlayerId);
  const auto partner = field.actors().guests().partner(GuestPlayerId);
  REQUIRE(guest.has_value());
  REQUIRE(partner.has_value());
  // It went after the guest (to +x), far from where it started and from the host on the left.
  CHECK(partner->position.x > placed->position.x + 300.0F);
  CHECK(partner->motion != Motion::Idle);
  CHECK(glm::distance(partner->position, guest->position) < 1000.0F);

  // A map entry brings it back beside its player.
  field.enterMapAt(map, at(1000.0F, 0.0F));
  const auto moved = field.actors().guests().player(GuestPlayerId);
  const auto followed = field.actors().guests().partner(GuestPlayerId);
  REQUIRE(moved.has_value());
  REQUIRE(followed.has_value());
  CHECK(glm::distance(followed->position, moved->position) < 400.0F);
}

TEST_CASE("a guest's held partner stands where its owner says and plays its owner's clip") {
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-1500.0F, 0.0F));
  CHECK_FALSE(field.actors().guests().drivePartner(GuestPlayerId, std::nullopt));
  REQUIRE(field.actors().guests().add(GuestPlayerId, at(0.0F, 0.0F)));
  REQUIRE(field.actors().guests().addPartner(GuestPlayerId, "models/guest_partner", 120.0F));
  const auto entity = *field.actors().guests().partnerEntity(GuestPlayerId);

  const glm::vec3 equipment{700.0F, 0.0F, 600.0F};
  REQUIRE(field.actors().guests().drivePartner(
      GuestPlayerId, CharacterState{.position = equipment, .yaw = 1.0F, .motion = Motion::Idle}));
  field.stage().script().showOwnerClip(entity, PlayedClip{.clip = 41, .starts = 3});
  run(field, 0.5F);
  CHECK(field.actors().guests().partner(GuestPlayerId)->position == equipment);
  CHECK(field.stage().script().clipOf(entity) == PlayedClip{.clip = 41, .starts = 3});
  CHECK(world.registry().get<scene::Transform>(entity).position == equipment);

  field.stage().script().showOwnerClip(entity, std::nullopt);
  REQUIRE(field.actors().guests().drivePartner(GuestPlayerId, std::nullopt));
  CHECK_FALSE(world.registry().all_of<ScriptedActor>(entity));
  CHECK_FALSE(field.stage().script().clipOf(entity));
  run(field, 2.0F);
  const auto back = field.actors().guests().partner(GuestPlayerId);
  REQUIRE(back.has_value());
  CHECK(glm::distance(back->position, field.actors().guests().player(GuestPlayerId)->position) <
        400.0F);
}

TEST_CASE("a co-op placement on the same map brings the partner next to the player") {
  scene::World world;
  Field field{world, originalRules()};
  field.actors().partner().cues().setOffScreenTest([](glm::vec3) { return false; });
  field.enterMapAt(roomMap("room"), at(-1500.0F, 0.0F));
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 1.0F);
  field.actors().host().setInput({});
  run(field, 2.0F);
  const glm::vec3 spot{1200.0F, 0.0F, 400.0F};
  field.actors().spacing().placePlayerWithPartner(at(spot.x, spot.z, -Pi / 2.0F));
  CHECK(field.actors().host().state().position == spot);
  CHECK(partnerDistance(field) == doctest::Approx(field.rules().partner.spawnDistance));
  run(field, 3.0F);
  CHECK(partnerDistance(field) == doctest::Approx(field.rules().partner.spawnDistance));
}

TEST_CASE("«Go to» stands the player beside the one it goes to, on that one's side of a wall") {
  MapDocument map = roomMap("room");
  // A wall right of the spot: what stands beside it stays on this side.
  testing::fill(map, {.column = 52, .row = 30}, {.column = 52, .row = 69},
                MapCollision::BlockedBit);
  const glm::vec3 wall = assets::collisionCellCenter({.column = 52, .row = 50});
  const glm::vec3 target = assets::collisionCellCenter({.column = 50, .row = 50});
  for (const float yaw : {0.0F, Pi / 2.0F, Pi, -Pi / 2.0F}) {
    scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(map, at(-1500.0F, 0.0F));
    REQUIRE(field.actors().guests().add(GuestPlayerId, at(target.x, target.z, yaw)));
    const assets::SpawnPoint spot =
        field.actors().spacing().spotBeside(at(target.x, target.z, yaw));
    const glm::vec2 apart{spot.position.x - target.x, spot.position.z - target.z};
    CHECK(std::max(std::abs(apart.x), std::abs(apart.y)) >= field.rules().player.radius * 2.0F);
    CHECK(glm::length(apart) < field.rules().player.radius * 4.0F);
    CHECK((spot.position.x - wall.x) * (target.x - wall.x) > 0.0F);
    CHECK(fitsOnGrid(map.collision, spot.position, field.rules().player.radius));
    field.actors().spacing().placePlayerWithPartner(spot);
    CHECK(field.actors().host().state().position == spot.position);
    const glm::vec3 facing = assets::forwardOfYaw(field.actors().host().state().yaw);
    CHECK(glm::dot(glm::vec2{facing.x, facing.z}, -apart) > 0.0F);
    CHECK(partnerDistance(field) == doctest::Approx(field.rules().partner.spawnDistance));
  }
}

} // namespace dwe::game::field::testing
