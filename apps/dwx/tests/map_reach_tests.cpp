#include <dwe/assets/file_system.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/field/grid.hpp>
#include <dwe/test_support/user_assets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "map_reach.hpp"

using namespace dwe::dwx;
using dwe::assets::CollisionCell;
using dwe::assets::MapCollision;

namespace {

constexpr float PlayerRadius = 100.0F;
constexpr std::uint8_t Blocked = MapCollision::BlockedBit;
constexpr std::uint8_t ExitZero = 110;
constexpr std::uint8_t ExitOne = 111;

void fill(MapCollision& collision, CollisionCell from, CollisionCell to, std::uint8_t value) {
  for (std::int32_t row = from.row; row <= to.row; ++row) {
    for (std::int32_t column = from.column; column <= to.column; ++column) {
      collision.setValue({.column = column, .row = row}, value);
    }
  }
}

// A walled room of 20 x 20 free cells, (30, 30) to (49, 49), with exit 0's trigger in its top
// three rows and the player arriving through exit 0 in its middle.
dwe::dwx::ReachMap room() {
  ReachMap map;
  map.id = "room";
  fill(map.collision, {.column = 0, .row = 0}, {.column = 99, .row = 99}, Blocked);
  fill(map.collision, {.column = 30, .row = 30}, {.column = 49, .row = 49}, 0);
  fill(map.collision, {.column = 38, .row = 47}, {.column = 42, .row = 49}, ExitZero);
  map.arrivals.push_back(
      {.exit = 0, .position = dwe::assets::collisionCellCenter({.column = 40, .row = 40})});
  map.exits.push_back(0);
  return map;
}

std::vector<ReachProblem> problemsOf(const std::vector<ReachFinding>& findings) {
  std::vector<ReachProblem> problems;
  for (const ReachFinding& finding : findings) {
    problems.push_back(finding.problem);
  }
  return problems;
}

std::string textOf(std::string_view map, const std::vector<ReachFinding>& findings) {
  std::string text;
  for (const ReachFinding& finding : findings) {
    text += reachMessage(map, finding) + "\n";
  }
  return text;
}

} // namespace

TEST_CASE("the walk's probe is the field's step test on whole units") {
  MapCollision collision;
  std::mt19937 random{464};
  std::uniform_int_distribution<std::int32_t> cell{0, MapCollision::Size - 1};
  for (int i = 0; i < 2500; ++i) {
    collision.setValue({.column = cell(random), .row = cell(random)}, Blocked);
  }
  std::uniform_int_distribution<std::int32_t> unit{-5200, 5200};
  constexpr std::array<std::array<std::int32_t, 2>, 4> Steps{
      {{ReachStep, 0}, {-ReachStep, 0}, {0, ReachStep}, {0, -ReachStep}}};
  for (const float radius : {PlayerRadius, 120.0F, 75.0F}) {
    const ReachProbe probe{collision, radius};
    for (int i = 0; i < 20000; ++i) {
      const std::int32_t x = i < 400 ? (unit(random) / 50) * 50 : unit(random);
      const std::int32_t z = i < 400 ? (unit(random) / 50) * 50 : unit(random);
      for (const auto& [dx, dz] : Steps) {
        const glm::vec2 step{static_cast<float>(dx), static_cast<float>(dz)};
        const glm::vec3 from{static_cast<float>(x - dx), 0.0F, static_cast<float>(z - dz)};
        REQUIRE_MESSAGE(probe.collides(x, z, dx, dz) ==
                            dwe::game::field::stepCollides(collision, from, step, radius),
                        std::format("({}, {}) step ({}, {}) radius {}", x, z, dx, dz, radius));
      }
    }
    std::uniform_int_distribution<std::int32_t> lattice{0,
                                                        (MapCollision::Size * 100 / ReachStep) - 1};
    for (int i = 0; i < 20000; ++i) {
      const std::int32_t u = lattice(random);
      const std::int32_t v = lattice(random);
      for (const auto& [dx, dz] : Steps) {
        REQUIRE(probe.collidesOnLattice(u, v, dx / ReachStep, dz / ReachStep) ==
                probe.collides((u * ReachStep) - 5000, (v * ReachStep) - 5000, dx, dz));
      }
    }
  }
}

TEST_CASE("a walled room whose arrival walks to its exit has nothing to report") {
  const ReachMap map = room();
  const auto findings = auditReach(map, PlayerRadius);
  CHECK_MESSAGE(findings.empty(), textOf(map.id, findings));
}

TEST_CASE("a free cell walled in on every side is a trap the walk never enters") {
  ReachMap map = room();
  map.collision.setValue({.column = 60, .row = 40}, 0);
  const auto findings = auditReach(map, PlayerRadius);
  REQUIRE(findings.size() == 1);
  CHECK(findings[0].problem == ReachProblem::TrapCell);
  CHECK(findings[0].cell == CollisionCell{.column = 60, .row = 40});
  CHECK(deadPoint(map.collision, dwe::assets::collisionCellCenter({.column = 60, .row = 40}),
                  PlayerRadius));
  CHECK(reachMessage("room", findings[0]).contains("cell (60, 40)"));

  map.collision.setValue({.column = 60, .row = 40}, Blocked);
  CHECK(auditReach(map, PlayerRadius).empty());
}

TEST_CASE("an arrival inside an NPC's body square is reported with the NPC's record") {
  ReachMap map = room();
  const glm::vec3 arrival = map.arrivals[0].position;
  map.npcs.push_back(
      {.slot = 3, .position = arrival + glm::vec3{0.0F, 0.0F, 150.0F}, .radius = 100.0F});
  const auto findings = auditReach(map, PlayerRadius);
  REQUIRE(findings.size() == 1);
  CHECK(findings[0].problem == ReachProblem::ArrivalInNpc);
  CHECK(findings[0].exit == 0);
  CHECK(findings[0].npc == 3);

  // Edges touching count (map.c: entityIsInEntity), one unit more is clear.
  map.npcs[0].position = arrival + glm::vec3{0.0F, 0.0F, 200.0F};
  CHECK(problemsOf(auditReach(map, PlayerRadius)) ==
        std::vector<ReachProblem>{ReachProblem::ArrivalInNpc});
  map.npcs[0].position = arrival + glm::vec3{0.0F, 0.0F, 201.0F};
  CHECK(auditReach(map, PlayerRadius).empty());
}

TEST_CASE("an exit whose trigger the body cannot reach is reported") {
  SUBCASE("in a room no arrival walks to") {
    ReachMap map = room();
    fill(map.collision, {.column = 60, .row = 60}, {.column = 69, .row = 69}, ExitOne);
    map.exits.push_back(1);
    const auto findings = auditReach(map, PlayerRadius);
    REQUIRE(findings.size() == 1);
    CHECK(findings[0].problem == ReachProblem::ExitUnreachable);
    CHECK(findings[0].exit == 1);
  }
  SUBCASE("in a single row along the wall, narrower than the body") {
    ReachMap map = room();
    fill(map.collision, {.column = 38, .row = 47}, {.column = 42, .row = 48}, 0);
    const auto findings = auditReach(map, PlayerRadius);
    REQUIRE(findings.size() == 2);
    CHECK(findings[0].problem == ReachProblem::ArrivalIsolated);
    CHECK(findings[1].problem == ReachProblem::ExitUnreachable);
    CHECK(findings[1].exit == 0);
  }
  SUBCASE("an exit that leads nowhere is not checked") {
    ReachMap map = room();
    fill(map.collision, {.column = 60, .row = 60}, {.column = 69, .row = 69}, ExitOne);
    CHECK(auditReach(map, PlayerRadius).empty());
  }
}

TEST_CASE("an arrival on a wall, or where no step is free, is reported") {
  ReachMap map = room();
  map.arrivals.push_back(
      {.exit = 1, .position = dwe::assets::collisionCellCenter({.column = 20, .row = 40})});
  map.collision.setValue({.column = 60, .row = 40}, 0);
  map.arrivals.push_back(
      {.exit = 2, .position = dwe::assets::collisionCellCenter({.column = 60, .row = 40})});
  const auto findings = auditReach(map, PlayerRadius);
  CHECK(problemsOf(findings) == std::vector<ReachProblem>{ReachProblem::TrapCell,
                                                          ReachProblem::ArrivalBlocked,
                                                          ReachProblem::ArrivalStuck});
  CHECK(findings[1].exit == 1);
  CHECK(findings[2].exit == 2);
}

TEST_CASE("a script's step warp is a way out of an arrival's room") {
  ReachMap map = room();
  fill(map.collision, {.column = 60, .row = 30}, {.column = 69, .row = 39}, 0);
  fill(map.collision, {.column = 63, .row = 32}, {.column = 66, .row = 34}, 51);
  map.arrivals.push_back(
      {.exit = 1, .position = dwe::assets::collisionCellCenter({.column = 64, .row = 37})});
  CHECK(problemsOf(auditReach(map, PlayerRadius)) ==
        std::vector<ReachProblem>{ReachProblem::ArrivalIsolated});
  map.scriptExits.push_back(51);
  CHECK(auditReach(map, PlayerRadius).empty());
}

// Runs only when DWE_CONTENT names a content folder (scripts/dev.sh mounts it).
TEST_CASE(
    "the user's disc, extracted: every map of the base and game packs passes the reach audit") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the reach audit on extracted content");
    return;
  }
  const dwe::assets::DiskFileSystem files;
  std::vector<dwe::assets::FoundPack> packs;
  for (const std::filesystem::path& folder :
       {*content / "base", std::filesystem::path{DWE_GAME_PACK}}) {
    const auto found = dwe::assets::findPacks(files, folder);
    REQUIRE_MESSAGE(found.has_value(), found.error().message);
    packs.insert(packs.end(), found->packs.begin(), found->packs.end());
  }
  auto opened = dwe::assets::openPacks(files, packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), opened.error().message);
  const auto stack = dwe::assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(stack.has_value(), stack.error().message);

  const auto maps = auditStackReach(*stack);
  REQUIRE_MESSAGE(maps.has_value(), maps.error().message);
  std::string text;
  for (const MapReach& map : *maps) {
    text += textOf(map.map, map.findings);
  }
  CHECK_MESSAGE(maps->empty(), text);
}
