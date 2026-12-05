#include <Field.hpp>
#include <FieldCollisionFixes.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <SceneWorld.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <set>
#include <string>
#include <utility>

#include "FieldTestSupport.hpp"
#include "content_fixture.hpp"
#include "fixture.hpp"

using dwe::assets::CollisionCell;
using dwe::assets::MapCollision;
using dwe::game::field::CollisionFix;
using dwe::game::field::Field;
using dwe::game::field::testing::fill;
using dwe::game::field::testing::LogLines;
using dwe::game::field::testing::mountContent;
using dwe::game::field::testing::originalRules;
using dwe::game::field::testing::roomMap;

namespace {

constexpr CollisionCell Pocket{.column = 40, .row = 41};
constexpr CollisionCell Edge{.column = 45, .row = 50};
constexpr CollisionCell Taken{.column = 46, .row = 50};
constexpr std::uint8_t ExitTrigger = 51;

std::vector<CollisionFix> roomFixes() {
  return {
      {.map = "room", .cell = Pocket, .original = 0, .fixed = 128, .reason = "pocket"},
      {.map = "room", .cell = Edge, .original = 128, .fixed = ExitTrigger, .reason = "exit"},
      {.map = "room", .cell = Taken, .original = 0, .fixed = 128, .reason = "changed"},
      {.map = "hall", .cell = Pocket, .original = 0, .fixed = 128, .reason = "other map"},
  };
}

dwe::assets::SpawnPoint spawnAt(float x, float z) {
  return {.position = {x, 0.0F, z}, .yaw = 0.0F};
}

// Enters a room with the room's fixes on, the player at world (-1000, -1000).
void enterWithFixes(Field& field, const dwe::assets::MapDocument& room) {
  field.terrain().setCollisionFixes(roomFixes());
  field.enterMapAt(room, spawnAt(-1000.0F, -1000.0F));
}

} // namespace

TEST_CASE("collision fixes parse and refuse a cell outside the grid") {
  const auto fixes = dwe::game::field::parseCollisionFixes(
      "fixes:\n  - {map: room, cell: [40, 41], original: 0, fixed: 128, reason: pocket}\n");
  REQUIRE(fixes.has_value());
  REQUIRE(fixes->size() == 1);
  CHECK(fixes->front().cell == Pocket);
  CHECK(fixes->front().fixed == 128);
  CHECK_FALSE(dwe::game::field::parseCollisionFixes(
                  "fixes:\n  - {map: room, cell: [100, 0], original: 0, fixed: 128, reason: x}\n")
                  .has_value());
  CHECK_FALSE(
      dwe::game::field::parseCollisionFixes("fixes:\n  - {map: room, cell: [1, 0], original: 0, "
                                            "fixed: 128}\n")
          .has_value());
}

TEST_CASE("a map entry applies its collision fixes only over the value each was written for") {
  dwe::assets::MapDocument room = roomMap("room");
  fill(room, Edge, Edge, MapCollision::BlockedBit);
  fill(room, Taken, Taken, 90);
  const dwe::assets::MapDocument hall = roomMap("hall");
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.terrain().setCollisionFixes(roomFixes());
  CHECK(dwe::game::field::mismatchedCollisionFixes(room.collision, "room", roomFixes()).size() ==
        1);

  field.enterMapAt(room, spawnAt(-1000.0F, -1000.0F));
  CHECK(field.terrain().collision().value(Pocket) == 128);
  CHECK(field.terrain().collision().trigger(Edge) == ExitTrigger);
  CHECK(field.terrain().collision().value(Taken) == 90);
  CHECK(room.collision.value(Pocket) == 0);

  field.enterMapAt(hall, spawnAt(-1000.0F, -1000.0F));
  CHECK(field.terrain().collision().value(Pocket) == 128);
  CHECK(field.terrain().collision().value(Edge) == 0);

  field.terrain().setCollisionFixes({});
  field.enterMapAt(room, spawnAt(-1000.0F, -1000.0F));
  CHECK(field.terrain().collision().value(Pocket) == 0);
}

TEST_CASE("fixing a map's collision applies its fixes and warns of each cell that differs") {
  dwe::assets::MapDocument room = roomMap("room");
  fill(room, Edge, Edge, MapCollision::BlockedBit);
  fill(room, Taken, Taken, 90);
  const LogLines logged;
  dwe::game::field::fixMapCollision(room.collision, "room", roomFixes());
  CHECK(room.collision.value(Pocket) == 128);
  CHECK(room.collision.trigger(Edge) == ExitTrigger);
  CHECK(room.collision.value(Taken) == 90);
  CHECK(logged.count("field: collision fix (46, 50) on room skipped: the cell holds 90, not 0") ==
        1);
  CHECK(logged.count("field: collision fix") == 1);
}

TEST_CASE("a collision put in place again gets the fixes") {
  const dwe::assets::MapDocument room = roomMap("room");
  dwe::scene::World world;
  Field field{world, originalRules()};
  enterWithFixes(field, room);
  field.terrain().setCollision(room.collision);
  CHECK(field.terrain().collision().value(Pocket) == 128);
}

TEST_CASE("cells a script blocked open again to the values the map entered with") {
  dwe::assets::MapDocument room = roomMap("room");
  fill(room, Edge, Edge, MapCollision::BlockedBit);
  dwe::scene::World world;
  Field field{world, originalRules()};
  enterWithFixes(field, room);
  field.terrain().blockCells({.column = 44, .row = 50}, 3, 1);
  CHECK(field.terrain().collision().value(Edge) == MapCollision::BlockedBit);
  CHECK(field.terrain().collision().value(Taken) == MapCollision::BlockedBit);
  field.terrain().openCells({.column = 44, .row = 50}, 3, 1);
  CHECK(field.terrain().collision().trigger(Edge) == ExitTrigger);
  CHECK(field.terrain().collision().value(Taken) == 128);
  CHECK(field.terrain().collision().value({.column = 44, .row = 50}) == 0);
  field.terrain().openCells({.column = 99, .row = 99}, 5, 5);
}

TEST_CASE("the game pack's collision fixes name each cell once") {
  const dwe::assets::DiskFileSystem disk;
  const auto bytes =
      disk.readFile(std::filesystem::path{DWE_GAME_PACK} / "field/collision_fixes.yaml");
  REQUIRE(bytes.has_value());
  const auto fixes = dwe::game::field::parseCollisionFixes(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  REQUIRE_MESSAGE(fixes.has_value(), (fixes ? std::string{} : fixes.error().message));
  CHECK(fixes->size() == 268);
  std::set<std::pair<std::string, std::pair<std::int32_t, std::int32_t>>> cells;
  for (const CollisionFix& fix : *fixes) {
    CHECK(fix.original != fix.fixed);
    CHECK(cells.insert({fix.map, {fix.cell.column, fix.cell.row}}).second);
  }
}

TEST_CASE("the user's disc, extracted: every collision fix's original value is the disc's") {
  const dwe::assets::DiskFileSystem disk;
  const auto vfs = mountContent(disk);
  if (!vfs) {
    MESSAGE("DWE_CONTENT is not set: skipping the collision fixes on extracted content");
    return;
  }
  const auto fixes = dwe::game::field::loadCollisionFixes(*vfs);
  REQUIRE_MESSAGE(fixes.has_value(), (fixes ? std::string{} : fixes.error().message));
  std::set<std::string> maps;
  for (const CollisionFix& fix : *fixes) {
    maps.insert(fix.map);
  }
  CHECK(maps.size() == 73);
  for (const std::string& map : maps) {
    const auto document = dwe::assets::loadMapDocument(*vfs, map);
    REQUIRE_MESSAGE(document.has_value(), map);
    for (const CollisionFix* wrong :
         dwe::game::field::mismatchedCollisionFixes(document->collision, map, *fixes)) {
      FAIL_CHECK(map << " (" << wrong->cell.column << ", " << wrong->cell.row << ") holds "
                     << int{document->collision.value(wrong->cell)} << ", not "
                     << int{wrong->original});
    }
  }
}
