#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("host and guest bodies use independent movement commands in one field") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(500.0F, 0.0F)));
  REQUIRE(field.playerCount() == 2);

  CHECK(field.player(dwe::game::field::HostPlayerId)->position == glm::vec3{0.0F, 0.0F, 0.0F});
  CHECK(field.player(dwe::game::field::GuestPlayerId)->position == glm::vec3{500.0F, 0.0F, 0.0F});
  CHECK(field.playerEntity(dwe::game::field::GuestPlayerId).has_value());
  CHECK(world.registry()
            .get<dwe::scene::PlayerTag>(*field.playerEntity(dwe::game::field::GuestPlayerId))
            .player == dwe::game::field::GuestPlayerId);
  CHECK_FALSE(field.setInput(2, {.stick = {1.0F, 0.0F}, .run = true}));

  CHECK(field.setInput(dwe::game::field::HostPlayerId, {.stick = {0.0F, 1.0F}, .run = true}));
  CHECK(field.setInput(dwe::game::field::GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);

  const auto host = field.player(dwe::game::field::HostPlayerId);
  const auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(host.has_value());
  REQUIRE(guest.has_value());
  CHECK(host->position.z == doctest::Approx(-950.0F).epsilon(1e-3));
  CHECK(host->position.x == doctest::Approx(0.0F));
  CHECK(guest->position.x == doctest::Approx(1450.0F).epsilon(1e-3));
  CHECK(guest->position.z == doctest::Approx(0.0F));
  CHECK(host->motion == Motion::Run);
  CHECK(guest->motion == Motion::Run);
}

TEST_CASE("a field holds up to three guests, each by its id, and lets any of them go") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  for (dwe::game::field::PlayerId id = 1; id < dwe::game::field::MaxFieldPlayers; ++id) {
    REQUIRE(field.addPlayer(id, at(600.0F * static_cast<float>(id), 0.0F)));
    REQUIRE(field.addPartner(id, "models/guest_partner", 50.0F));
  }
  CHECK(field.playerCount() == 4);
  CHECK_FALSE(field.addPlayer(2, at(-600.0F, 0.0F)));
  CHECK_FALSE(field.addPlayer(dwe::game::field::HostPlayerId, at(-600.0F, 0.0F)));
  CHECK_FALSE(field.addPlayer(4, at(-600.0F, 0.0F)));

  const auto body = *field.playerEntity(2);
  const auto partner = *field.partnerEntity(2);
  CHECK(field.removePlayer(2));
  CHECK_FALSE(field.removePlayer(2));
  CHECK(field.playerCount() == 3);
  CHECK_FALSE(field.player(2).has_value());
  CHECK_FALSE(field.partner(2).has_value());
  // Nothing of it stays in the world: no body, no stray partner.
  CHECK_FALSE(world.registry().valid(body));
  CHECK_FALSE(world.registry().valid(partner));
  CHECK(field.player(1)->position.x == doctest::Approx(600.0F));
  CHECK(field.player(3)->position.x == doctest::Approx(1800.0F));
  // Its id is free again: a player that comes back is a new body.
  CHECK(field.addPlayer(2, at(1200.0F, 0.0F)));
}

TEST_CASE("players who join or come back stand around the host, each on a free spot") {
  using dwe::game::field::MaxFieldPlayers;
  using dwe::game::field::PlayerId;
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(1900.0F, 0.0F));
  const float radius = field.rules().player.radius;
  const float spacing = (radius * 2.0F) + 25.0F;
  const auto apart = [](glm::vec3 a, glm::vec3 b, float reach) {
    return std::max(std::abs(a.x - b.x), std::abs(a.z - b.z)) >= reach;
  };
  for (PlayerId id = 1; id < MaxFieldPlayers; ++id) {
    REQUIRE(field.addPlayerNearHost(id));
    REQUIRE(field.addPartner(id, "models/guest_partner", 50.0F));
  }
  const auto spreadOut = [&] {
    const glm::vec3 host = field.player().position;
    for (PlayerId id = 1; id < MaxFieldPlayers; ++id) {
      const glm::vec3 spot = field.player(id)->position;
      CHECK(spot.x + radius <= 2000.0F);
      CHECK(glm::distance(spot, host) <= spacing * 2.0F * std::numbers::sqrt2_v<float>);
      CHECK(apart(spot, host, radius * 2.0F));
      CHECK(apart(spot, field.partner().position, radius + field.rules().partner.mover.radius));
      for (PlayerId other = 1; other < id; ++other) {
        CHECK(apart(spot, field.player(other)->position, radius * 2.0F));
      }
    }
  };
  spreadOut();
  CHECK(field.removePlayer(2));
  REQUIRE(field.addPlayerNearHost(2));
  for (const PlayerId other : {PlayerId{1}, PlayerId{3}}) {
    CHECK(apart(field.player(2)->position, field.partner(other)->position, radius + 50.0F));
  }
  spreadOut();
  CHECK(field.removePlayer(3));
  CHECK_FALSE(field.addPlayer(3, at(field.player(1)->position.x, field.player(1)->position.z)));
}

TEST_CASE("a driven guest stands where its owner says, not where its input walks it") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(500.0F, 0.0F)));
  CHECK_FALSE(field.drivePlayer(3, CharacterState{}));

  CHECK(field.drivePlayer(dwe::game::field::GuestPlayerId,
                          CharacterState{.position = {700.0F, 0.0F, -300.0F},
                                         .yaw = Pi / 2.0F,
                                         .motion = Motion::Run}));
  CHECK(field.setInput(dwe::game::field::GuestPlayerId, {.stick = {-1.0F, 0.0F}, .run = true}));
  run(field, 0.5F);
  auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(guest->position == glm::vec3{700.0F, 0.0F, -300.0F});
  CHECK(guest->yaw == doctest::Approx(Pi / 2.0F));
  CHECK(guest->motion == Motion::Run);

  // Placed again by the host (a map entry), it walks from its input until it is driven again.
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  const glm::vec3 placed = field.player(dwe::game::field::GuestPlayerId)->position;
  CHECK(placed != glm::vec3{700.0F, 0.0F, -300.0F});
  CHECK(field.setInput(dwe::game::field::GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  CHECK(field.player(dwe::game::field::GuestPlayerId)->position.x > placed.x);
}

TEST_CASE("held exits keep every map change closed, without the filter's notice") {
  MapDocument town = roomMap("town");
  fill(town, {.column = 50, .row = 40}, {.column = 52, .row = 41}, 112);
  town.warps[2] = {.exit = 2,
                   .spawn = {0, 0, 300},
                   .rotation = 0,
                   .targetMap = 218,
                   .targetMapId = "house",
                   .targetExit = 0};

  for (const bool held : {false, true}) {
    dwe::scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(town, at(100.0F, -500.0F));
    field.holdExits(held);
    field.setInput({.run = true, .moveTarget = glm::vec3{100.0F, 0.0F, -900.0F}});
    run(field, 3.0F);
    CHECK(field.mapChangePending() != held);
    CHECK_FALSE(field.takeClosedExit().has_value());
  }
}

TEST_CASE("the guest follows its own click-to-move path") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-1000.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(0.0F, 0.0F)));

  CHECK(field.setInput(dwe::game::field::GuestPlayerId,
                       {.run = true, .moveTarget = glm::vec3{500.0F, 0.0F, 0.0F}}));
  run(field, 2.0F);

  const auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(guest->position.x == doctest::Approx(500.0F).epsilon(0.5));
  CHECK(guest->position.z == doctest::Approx(0.0F).epsilon(0.5));
}

TEST_CASE("the guest waits on its warp until the host enters the next map") {
  MapDocument town = roomMap("town");
  fill(town, {.column = 50, .row = 40}, {.column = 52, .row = 41}, 112);
  town.warps[2] = {.exit = 2,
                   .spawn = {0, 0, 300},
                   .rotation = 0,
                   .targetMap = 218,
                   .targetMapId = "house",
                   .targetExit = 0};

  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(500.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(100.0F, -700.0F)));
  const glm::vec3 target{100.0F, 0.0F, -900.0F};
  CHECK(dwe::assets::collisionCellAt(target) == CollisionCell{.column = 51, .row = 41});
  REQUIRE(field.setInput(dwe::game::field::GuestPlayerId, {.run = true, .moveTarget = target}));
  run(field, 5.0F);

  CHECK(field.waitingAtWarp(dwe::game::field::GuestPlayerId));
  CHECK_FALSE(field.mapChangePending());
  const auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(field.warpsOn(
      field.collision().trigger(dwe::assets::originalCellAt(guest->position)).value_or(0)));
  const glm::vec3 waitingPosition = guest->position;
  CHECK(field.setInput(dwe::game::field::GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  CHECK(field.player(dwe::game::field::GuestPlayerId)->position == waitingPosition);

  const MapDocument house = roomMap("house");
  field.enterMapAt(house, at(500.0F, 0.0F));
  CHECK_FALSE(field.waitingAtWarp(dwe::game::field::GuestPlayerId));
}

TEST_CASE("co-op: two players walking into each other pass through (#438)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-200.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(200.0F, 0.0F, Pi)));

  CHECK(field.setInput(dwe::game::field::HostPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  CHECK(field.setInput(dwe::game::field::GuestPlayerId, {.stick = {-1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);

  const auto host = field.player(dwe::game::field::HostPlayerId);
  const auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(host.has_value());
  REQUIRE(guest.has_value());
  CHECK(host->position.x > 200.0F);
  CHECK(guest->position.x < -200.0F);
}

TEST_CASE("co-op: a guest walks through the host's partner (#438)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-500.0F, 0.0F), at(0.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(500.0F, 0.0F, Pi)));

  CHECK(field.setInput(dwe::game::field::GuestPlayerId, {.stick = {-1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  const auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(guest.has_value());
  CHECK(guest->position.x < field.partner().position.x - 200.0F);
}

TEST_CASE("a partner left on another player's body walks off it to its own player (#413)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, -Pi / 2.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(-600.0F, 600.0F)));
  REQUIRE(field.drivePlayer(dwe::game::field::GuestPlayerId,
                            CharacterState{.position = {-1200.0F, 0.0F, 0.0F}}));
  dwe::scene::place(world.registry().get<dwe::scene::Transform>(field.partnerEntity()),
                    {-1200.0F, 0.0F, 0.0F}, Pi / 2.0F);

  run(field, 3.0F);

  CHECK(field.partnerTeleports() == 0);
  CHECK(partnerDistance(field) <
        (field.rules().partner.walkDistance * field.rules().partner.mover.radius) + 1.0F);
}

TEST_CASE("map entry keeps the guest beside the host in the shared map") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(0.0F, 0.0F));
  REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(500.0F, 0.0F)));

  field.enterMapAt(map, at(1000.0F, 0.0F));
  const auto host = field.player(dwe::game::field::HostPlayerId);
  const auto guest = field.player(dwe::game::field::GuestPlayerId);
  REQUIRE(host.has_value());
  REQUIRE(guest.has_value());
  CHECK(glm::distance(host->position, guest->position) >= 200.0F);
  CHECK(glm::distance(host->position, guest->position) < 500.0F);
  CHECK(guest->position != glm::vec3{500.0F, 0.0F, 0.0F});
}

TEST_CASE("the guest's partner follows the guest, not the host") {
  using dwe::game::field::GuestPlayerId;
  dwe::scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
  field.enterMapAt(map, at(-1500.0F, 0.0F));
  CHECK_FALSE(field.addPartner(GuestPlayerId, "models/guest_partner", 120.0F));
  REQUIRE(field.addPlayer(GuestPlayerId, at(0.0F, 0.0F)));
  REQUIRE(field.addPartner(GuestPlayerId, "models/guest_partner", 120.0F));
  const auto entity = field.partnerEntity(GuestPlayerId);
  REQUIRE(entity.has_value());
  CHECK(world.registry().get<dwe::scene::ModelRef>(*entity).asset == "models/guest_partner");
  const auto placed = field.partner(GuestPlayerId);
  REQUIRE(placed.has_value());
  CHECK(glm::distance(placed->position, glm::vec3{0.0F, 0.0F, 0.0F}) < 400.0F);

  CHECK(field.setInput(GuestPlayerId, {.stick = {1.0F, 0.0F}, .run = true}));
  run(field, 1.0F);
  const auto guest = field.player(GuestPlayerId);
  const auto partner = field.partner(GuestPlayerId);
  REQUIRE(guest.has_value());
  REQUIRE(partner.has_value());
  // It went after the guest (to +x), far from where it started and from the host on the left.
  CHECK(partner->position.x > placed->position.x + 300.0F);
  CHECK(partner->motion != Motion::Idle);
  CHECK(glm::distance(partner->position, guest->position) < 1000.0F);

  // A map entry brings it back beside its player.
  field.enterMapAt(map, at(1000.0F, 0.0F));
  const auto moved = field.player(GuestPlayerId);
  const auto followed = field.partner(GuestPlayerId);
  REQUIRE(moved.has_value());
  REQUIRE(followed.has_value());
  CHECK(glm::distance(followed->position, moved->position) < 400.0F);
}

TEST_CASE("a guest's held partner stands where its owner says and plays its owner's clip") {
  using dwe::game::field::GuestPlayerId;
  using dwe::game::field::PlayedClip;
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(-1500.0F, 0.0F));
  CHECK_FALSE(field.drivePartner(GuestPlayerId, std::nullopt));
  REQUIRE(field.addPlayer(GuestPlayerId, at(0.0F, 0.0F)));
  REQUIRE(field.addPartner(GuestPlayerId, "models/guest_partner", 120.0F));
  const auto entity = *field.partnerEntity(GuestPlayerId);

  const glm::vec3 equipment{700.0F, 0.0F, 600.0F};
  REQUIRE(field.drivePartner(GuestPlayerId,
                             dwe::game::field::CharacterState{
                                 .position = equipment, .yaw = 1.0F, .motion = Motion::Idle}));
  field.showOwnerClip(entity, PlayedClip{.clip = 41, .starts = 3});
  run(field, 0.5F);
  CHECK(field.partner(GuestPlayerId)->position == equipment);
  CHECK(field.scriptedClipOf(entity) == PlayedClip{.clip = 41, .starts = 3});
  CHECK(world.registry().get<dwe::scene::Transform>(entity).position == equipment);

  field.showOwnerClip(entity, std::nullopt);
  REQUIRE(field.drivePartner(GuestPlayerId, std::nullopt));
  CHECK_FALSE(world.registry().all_of<dwe::game::field::ScriptedActor>(entity));
  CHECK_FALSE(field.scriptedClipOf(entity));
  run(field, 2.0F);
  const auto back = field.partner(GuestPlayerId);
  REQUIRE(back.has_value());
  CHECK(glm::distance(back->position, field.player(GuestPlayerId)->position) < 400.0F);
}

TEST_CASE("a co-op placement on the same map brings the partner next to the player") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.setOffScreenTest([](glm::vec3) { return false; });
  field.enterMapAt(roomMap("room"), at(-1500.0F, 0.0F));
  field.setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 1.0F);
  field.setInput({});
  run(field, 2.0F);
  const glm::vec3 spot{1200.0F, 0.0F, 400.0F};
  field.placePlayerWithPartner(at(spot.x, spot.z, -Pi / 2.0F));
  CHECK(field.player().position == spot);
  CHECK(partnerDistance(field) == doctest::Approx(field.rules().partner.spawnDistance));
  run(field, 3.0F);
  CHECK(partnerDistance(field) == doctest::Approx(field.rules().partner.spawnDistance));
}

TEST_CASE("«Go to» stands the player beside the one it goes to, on that one's side of a wall") {
  MapDocument map = roomMap("room");
  // A wall right of the spot: what stands beside it stays on this side.
  dwe::game::field::testing::fill(map, {.column = 52, .row = 30}, {.column = 52, .row = 69},
                                  MapCollision::BlockedBit);
  const glm::vec3 wall = dwe::assets::collisionCellCenter({.column = 52, .row = 50});
  const glm::vec3 target = dwe::assets::collisionCellCenter({.column = 50, .row = 50});
  for (const float yaw : {0.0F, Pi / 2.0F, Pi, -Pi / 2.0F}) {
    dwe::scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(map, at(-1500.0F, 0.0F));
    REQUIRE(field.addPlayer(dwe::game::field::GuestPlayerId, at(target.x, target.z, yaw)));
    const dwe::assets::SpawnPoint spot = field.spotBeside(at(target.x, target.z, yaw));
    const glm::vec2 apart{spot.position.x - target.x, spot.position.z - target.z};
    CHECK(std::max(std::abs(apart.x), std::abs(apart.y)) >= field.rules().player.radius * 2.0F);
    CHECK(glm::length(apart) < field.rules().player.radius * 4.0F);
    CHECK((spot.position.x - wall.x) * (target.x - wall.x) > 0.0F);
    CHECK(dwe::game::field::fitsOnGrid(map.collision, spot.position, field.rules().player.radius));
    field.placePlayerWithPartner(spot);
    CHECK(field.player().position == spot.position);
    const glm::vec3 facing = dwe::assets::forwardOfYaw(field.player().yaw);
    CHECK(glm::dot(glm::vec2{facing.x, facing.z}, -apart) > 0.0F);
    CHECK(partnerDistance(field) == doctest::Approx(field.rules().partner.spawnDistance));
  }
}

} // namespace dwe::game::field::testing
