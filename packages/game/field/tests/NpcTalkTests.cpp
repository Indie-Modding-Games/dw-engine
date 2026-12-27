#include <Field.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

// Stands the player still for half a second, then presses confirm for one tick.
void standAndConfirm(Field& field) {
  field.actors().host().setInput({});
  run(field, 0.5F);
  field.actors().host().setInput({.confirm = true});
  field.tick(Tick);
}

} // namespace

TEST_CASE("an NPC off screen is out of the collision, as Etemon up in his tree") {
  // mayo04a: Etemon waits 1000 units up over the tree's door until the story drops him; off screen
  // (entity.isOnScreen 0) the original's collision skips him (utils2.c: isInvisible), so the
  // player walks over his spot to the door.
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t slot = addNpc(map, 600.0F, 0.0F, 5);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, slot));
  const auto walkRight = [&] {
    runHost(field, {1.0F, 0.0F}, 1.0F);
    field.actors().host().setInput({});
    const float reached = field.actors().host().state().position.x;
    placeAt(world, field.actors().host().entity(), 0.0F, 0.0F);
    return reached;
  };
  SUBCASE("on screen it stops the player") {
    CHECK(walkRight() < 600.0F - 200.0F + 1.0F);
  }
  SUBCASE("off screen the player walks through its spot") {
    field.npcs().scripts().setOnScreen(*field.npcs().roster().entityOf(5), false);
    CHECK(walkRight() > 800.0F);
    // It is still on the field, for the state trace.
    CHECK(field.npcs().roster().bodies().size() == 1);
    // Back on screen it is solid again.
    field.npcs().scripts().setOnScreen(*field.npcs().roster().entityOf(5), true);
    CHECK(walkRight() < 600.0F - 200.0F + 1.0F);
  }
}

TEST_CASE_FIXTURE(PathNpcField,
                  "an NPC path past its map's waypoints uses the zeroed slots, as the original") {
  // dgha02's script id 7 has more path parts than waypoints: the original reads the table's slots
  // that loadMap cleared, so it waits 0 frames and walks to the map's origin.
  run(field, 3.0F);
  CHECK(groundDistance(*field.npcs().roster().positionOf(7), glm::vec3{0.0F}) < 900.0F);
}

TEST_CASE("a confirm talks to an NPC the player's square reaches, 50 further the way it faces") {
  // map.c: entityCheckEntityCollision: standing, the player's square (half its radius) stretched
  // 50 toward the sides it faces against the NPC's; tamer.c: checkMapInteraction. The generous
  // talk range (an engine improvement) adds GenerousTalkAround on every side and reaches
  // GenerousTalkAhead the way it faces.
  constexpr float East = Pi / 2.0F;
  constexpr float West = -Pi / 2.0F;
  const auto talks = [](float gap, float yaw, bool generous) {
    scene::World world;
    Field field{world, originalRules()};
    field.triggers().talk().setGenerous(generous);
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 0.0F, 0.0F, 7);
    // The player west of the NPC: both squares are 100 from their middles.
    field.enterMapAt(map, at(-(200.0F + gap), 0.0F, yaw));
    REQUIRE(spawnNpc(field, slot));
    standAndConfirm(field);
    return std::ranges::any_of(field.npcs().talk().contacts(), [](const auto& contact) {
      return contact.scriptId == 7 && contact.cause == NpcContactCause::Confirm;
    });
  };
  // Facing it: the original's reach.
  CHECK(talks(40.0F, East, false));
  CHECK_FALSE(talks(80.0F, East, false));
  CHECK(talks(80.0F, East, true));
  CHECK(talks(140.0F, East, true));
  CHECK_FALSE(talks(160.0F, East, true));
  // Facing away: only the squares touching, or the generous margin around.
  CHECK(talks(0.0F, West, false));
  CHECK_FALSE(talks(30.0F, West, false));
  CHECK(talks(30.0F, West, true));
  CHECK_FALSE(talks(60.0F, West, true));
}

TEST_CASE("with the generous talk range a confirm reads the sign's cell in front of the player") {
  // tamer.c: checkMapInteraction reads the cell under the player only; the improvement also reads
  // the one GenerousSignAhead ahead when the player's own is not a confirm cell.
  const auto reads = [](bool generous) {
    MapDocument house = roomMap("house");
    // A confirm cell row east of the player, who stands one cell short of it, facing it.
    fill(house, {.column = 52, .row = 45}, {.column = 52, .row = 55}, 80);
    scene::World world;
    Field field{world, originalRules()};
    field.triggers().talk().setGenerous(generous);
    field.enterMapAt(house, at(150.0F, 0.0F, Pi / 2.0F));
    standAndConfirm(field);
    const bool asked = std::ranges::contains(field.triggers().events().cellSections(), 80);
    // The confirm cell is named apart, only on the press's tick: the story keeps it for its frame.
    CHECK(field.triggers().events().confirmSection() ==
          (asked ? std::optional<std::int32_t>{80} : std::nullopt));
    field.tick(Tick);
    CHECK_FALSE(field.triggers().events().confirmSection().has_value());
    return asked;
  };
  CHECK_FALSE(reads(false));
  CHECK(reads(true));
}

TEST_CASE(
    "the generous talk range leaves a large NPC's confirm cell to the player standing on it") {
  // koda02: a radius-400 NPC at original x 1439 (its square from 1039) beside the confirm cells
  // (82) that run its talk; its own talk section is empty. Measured in the original, facing it:
  // from x 850 (850 + 100 + 50 short of 1039) the cell's section runs; from x 900 the NPC's does
  // and the cell's is dropped (tamer.c: checkMapInteraction). The wider range must not change
  // either, and still reaches the NPC from a spot with no confirm cell.
  constexpr float East = Pi / 2.0F;
  struct Outcome {
    bool talk = false;
    bool cell = false;
  };
  const auto confirm = [](float x, bool generous, bool cells) {
    MapDocument map = roomMap("room");
    if (cells) {
      fill(map, {.column = 57, .row = 45}, {.column = 59, .row = 55}, 82);
    }
    const std::size_t slot = addNpc(map, 1439.0F, 0.0F, 7);
    scene::World world;
    Field field{world, originalRules()};
    field.triggers().talk().setGenerous(generous);
    field.enterMapAt(map, at(x, 0.0F, East));
    REQUIRE(field.npcs().spawn(
        {.slot = slot, .species = 1, .autotalk = false, .model = "npc", .radius = 400.0F}));
    standAndConfirm(field);
    return Outcome{
        .talk = std::ranges::any_of(field.npcs().talk().contacts(),
                                    [](const auto& contact) { return contact.scriptId == 7; }),
        .cell = std::ranges::contains(field.triggers().events().cellSections(), 82)};
  };
  for (const bool generous : {false, true}) {
    CAPTURE(generous);
    const Outcome onCell = confirm(850.0F, generous, true);
    CHECK(onCell.cell);
    CHECK_FALSE(onCell.talk);
    const Outcome inReach = confirm(900.0F, generous, true);
    CHECK(inReach.talk);
    CHECK_FALSE(inReach.cell);
  }
  CHECK_FALSE(confirm(850.0F, false, false).talk);
  CHECK(confirm(850.0F, true, false).talk);
}

TEST_CASE("an extra toilet's booth is solid and its front takes the toilet trigger only while on") {
  // An engine improvement: the free cells under each extra toilet's booth on the current map are
  // solid and those in front of it hold the toilet trigger (tamer.c: checkMapInteraction, value
  // 120); walls and other triggers stay as the map has them.
  MapDocument room = roomMap("room");
  // Original (1000, -1000) is world (1000, 0, 1000): the booth on cells 59-60 x 59-60, facing world
  // +z, so the trigger strip is rows 61-62.
  fill(room, {.column = 59, .row = 59}, {.column = 59, .row = 59}, Blocked);
  fill(room, {.column = 60, .row = 61}, {.column = 60, .row = 61}, 110);
  const MapDocument hall = roomMap("hall");
  scene::World world;
  Field field{world, originalRules()};
  field.terrain().toilets().set({ExtraToilet{
      .map = "room", .position = {1000, -1000}, .facing = 0, .booth = {.model = "props/booth"}}});
  field.enterMapAt(room, at(-1000.0F, -1000.0F, 0.0F));
  const auto count = [](auto&& holds) {
    std::size_t found = 0;
    for (std::int32_t row = 58; row <= 63; ++row) {
      for (std::int32_t column = 58; column <= 61; ++column) {
        found += holds(CollisionCell{.column = column, .row = row}) ? 1 : 0;
      }
    }
    return found;
  };
  const auto toiletCells = [&] {
    return count(
        [&field](CollisionCell cell) { return field.terrain().collision().trigger(cell) == 120; });
  };
  const auto solidCells = [&] {
    return count(
        [&field](CollisionCell cell) { return field.terrain().collision().isBlocked(cell); });
  };
  CHECK(toiletCells() == 0);
  CHECK(solidCells() == 1);
  CHECK(field.terrain().toilets().here().empty());

  field.terrain().toilets().setOn(true);
  CHECK(solidCells() == 4);
  CHECK(toiletCells() == 3);
  CHECK(field.terrain().collision().trigger({.column = 60, .row = 61}) == 110);
  const ExtraToilet* toilet = field.terrain().toilets().at({.column = 59, .row = 62});
  REQUIRE(toilet != nullptr);
  CHECK(toilet->position == glm::ivec2{1000, -1000});
  CHECK(field.terrain().toilets().at({.column = 60, .row = 60}) == nullptr);
  CHECK(field.terrain().toilets().at({.column = 60, .row = 61}) == nullptr);
  REQUIRE(field.terrain().toilets().here().size() == 1);

  // Another map has none; coming back gives them again.
  field.enterMapAt(hall, at(-1000.0F, -1000.0F, 0.0F));
  CHECK(toiletCells() == 0);
  CHECK(solidCells() == 0);
  CHECK(field.terrain().toilets().here().empty());
  field.enterMapAt(room, at(-1000.0F, -1000.0F, 0.0F));
  CHECK(toiletCells() == 3);
  CHECK(solidCells() == 4);

  field.terrain().toilets().setOn(false);
  CHECK(toiletCells() == 0);
  CHECK(solidCells() == 1);
  CHECK(field.terrain().collision().trigger({.column = 60, .row = 61}) == 110);
  CHECK(field.terrain().toilets().here().empty());
}

TEST_CASE("an extra toilet's booth takes the partner's size once nobody stands where it grows") {
  const MapDocument room = roomMap("room");
  scene::World world;
  Field field{world, originalRules()};
  auto& toilets = field.terrain().toilets();
  // Facing world +z, it grows toward it: 2 x 2 cells on rows 59-60, then 4 x 4 on rows 59-62.
  toilets.set({ExtraToilet{.map = "room",
                           .position = {1000, -1000},
                           .facing = 0,
                           .booth = {.model = "props/booth", .side = 200, .clear = 280},
                           .larger = {{.model = "props/giant", .side = 400, .clear = 500}},
                           .largestPosition = glm::ivec2{1000, -1100}}});
  toilets.setOn(true);
  field.enterMapAt(room, at(-1000.0F, -1000.0F, 0.0F));
  const auto cells = [&field](auto&& holds) {
    std::size_t found = 0;
    for (std::int32_t row = 56; row <= 66; ++row) {
      for (std::int32_t column = 56; column <= 64; ++column) {
        found += holds(field.terrain().collision(), CollisionCell{.column = column, .row = row});
      }
    }
    return found;
  };
  const auto solid = [&] {
    return cells([](const auto& map, CollisionCell cell) { return map.isBlocked(cell) ? 1U : 0U; });
  };
  const auto trigger = [&] {
    return cells(
        [](const auto& map, CollisionCell cell) { return map.trigger(cell) == 120 ? 1U : 0U; });
  };
  const PartnerRoom small{.width = 150.0F, .height = 200.0F, .ahead = 70.0F, .behind = 60.0F};
  const PartnerRoom big{.width = 300.0F, .height = 450.0F, .ahead = 200.0F, .behind = 100.0F};
  const std::vector<glm::vec3> away{{-1000.0F, 0.0F, -1000.0F}};
  const std::vector<glm::vec3> close{{1050.0F, 0.0F, 1350.0F}};
  CHECK_FALSE(toilets.fit(small, away));
  CHECK(solid() == 4);
  CHECK(trigger() == 4);

  // Somebody stands where the big one goes: it waits.
  CHECK_FALSE(toilets.fit(big, close));
  CHECK(solid() == 4);
  CHECK(toilets.fit(big, away));
  CHECK(solid() == 16);
  CHECK(trigger() == 8);
  CHECK_FALSE(toilets.fit(big, away));
  REQUIRE(toilets.here().size() == 1);
  CHECK(toilets.here().front()->booth.model == "props/giant");
  // The partner stops a cell before its front, then stands with its front inside.
  const auto points = toilets.here().front()->points();
  CHECK(points.z1 == -1400);
  CHECK(points.z2 == -1150);

  // Another map and back: the size stays the partner's.
  field.enterMapAt(roomMap("hall"), at(-1000.0F, -1000.0F, 0.0F));
  field.enterMapAt(room, at(-1000.0F, -1000.0F, 0.0F));
  CHECK(solid() == 16);
  // An egg again: every cell it took is free again.
  CHECK(toilets.fit(small, away));
  CHECK(solid() == 4);
  CHECK(trigger() == 4);
}

TEST_CASE_FIXTURE(PillarNpcField,
                  "an NPC on a wall cell stays there when it appears and after a talk") {
  // Kunemon's bed in mayo02 is a wall cell: the original keeps it at (143, -1000) through a talk
  // and 300 frames after (DuckStation, e1-cp28).
  const glm::vec3 home{1050.0F, 0.0F, 1050.0F};
  run(field, 0.5F);
  CHECK(*field.npcs().roster().positionOf(6) == home);
  // A talk holds it and lets it go (setMovementEnabled), with the release rule after the script.
  field.stage().holds().holdForScript(true);
  REQUIRE(field.npcs().scripts().hold(6, true));
  run(field, 0.5F);
  field.stage().holds().holdForScript(false);
  REQUIRE(field.npcs().scripts().hold(6, false));
  run(field, 5.0F);
  CHECK(*field.npcs().roster().positionOf(6) == home);
  CHECK(field.actors().spacing().separate("test") == 0);
}

TEST_CASE("an autotalk NPC walking into the co-op guest's body runs no section on the host") {
  // overworld.c:1328 (US): an NPC that walks into the free player runs its section. In a co-op
  // game the guest's body only blocks it on the host: the guest's own game runs that touch.
  const auto touches = [](bool guestInTheWay) {
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 1200.0F, 0.0F, 7);
    map.npcs[slot].aiSections = {1, 0, -1, 0, 0, 0, 0, 0};
    map.npcs[slot].waypoints = {glm::ivec3{-1200, 0, 0}, glm::ivec3{600, 0, 0}};
    scene::World world;
    Field field{world, originalRules()};
    field.enterMapAt(map, guestInTheWay ? at(0.0F, -1500.0F) : at(0.0F, 0.0F));
    REQUIRE(field.actors().guests().add(GuestPlayerId,
                                        guestInTheWay ? at(0.0F, 0.0F) : at(0.0F, -1500.0F)));
    REQUIRE(field.npcs().spawn(
        {.slot = slot, .species = 1, .autotalk = true, .model = "npc", .radius = 100.0F}));
    bool touched = false;
    for (int tick = 0; tick < 240 && !touched; ++tick) {
      field.tick(Tick);
      touched = std::ranges::any_of(field.npcs().talk().contacts(),
                                    [](const auto& contact) { return contact.scriptId == 7; });
    }
    return touched;
  };
  CHECK(touches(false));
  CHECK_FALSE(touches(true));
}

} // namespace dwe::game::field::testing
