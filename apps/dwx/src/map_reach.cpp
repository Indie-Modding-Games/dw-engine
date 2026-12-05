#include "map_reach.hpp"

#include <AssetId.hpp>
#include <AssetsMapWarps.hpp>
#include <DigimonTable.hpp>
#include <FieldCollisionFixes.hpp>
#include <FieldGrid.hpp>
#include <FieldNpcSpawns.hpp>
#include <FieldRules.hpp>
#include <FieldScriptWarps.hpp>
#include <FileSystem.hpp>
#include <MapTable.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <map>
#include <numbers>
#include <optional>
#include <ranges>
#include <set>
#include <thread>
#include <utility>
#include <vector>

#include "ReachWalk.hpp"

namespace dwe::dwx {

using namespace reach;

ReachProbe::ReachProbe(const MapCollision& collision, float radius)
    : radius_(radius),
      columns_(static_cast<std::size_t>(MapCollision::Size) * (MapCollision::Size + 1), 0),
      rows_(static_cast<std::size_t>(MapCollision::Size) * (MapCollision::Size + 1), 0) {
  constexpr std::int32_t Size = MapCollision::Size;
  for (std::int32_t line = 0; line < Size; ++line) {
    for (std::int32_t at = 0; at < Size; ++at) {
      const auto base = static_cast<std::size_t>(line) * (Size + 1);
      const auto next = base + static_cast<std::size_t>(at) + 1;
      columns_[next] =
          columns_[next - 1] + (collision.isBlocked({.column = line, .row = at}) ? 1 : 0);
      rows_[next] = rows_[next - 1] + (collision.isBlocked({.column = at, .row = line}) ? 1 : 0);
    }
  }
  const float half = radius / 2.0F;
  for (std::int32_t i = 0; i < LatticeSize; ++i) {
    const auto at = static_cast<float>((i * ReachStep) - GridHalf);
    ahead_.push_back(gridIndex(at + radius));
    behind_.push_back(gridIndex(at - radius));
    low_.push_back(gridIndex(at - half));
    high_.push_back(gridIndex(at + half));
  }
}

bool ReachProbe::lineBlocked(const std::vector<std::int32_t>& counts, std::int32_t along,
                             std::int32_t from, std::int32_t to) const {
  constexpr std::int32_t Size = MapCollision::Size;
  if (from > to) {
    return false;
  }
  if (along < 0 || along >= Size || from < 0 || to >= Size) {
    return true;
  }
  const auto base = static_cast<std::size_t>(along) * (Size + 1);
  return counts[base + static_cast<std::size_t>(to) + 1] !=
         counts[base + static_cast<std::size_t>(from)];
}

bool ReachProbe::collides(std::int32_t x, std::int32_t z, std::int32_t dx, std::int32_t dz) const {
  const auto atX = static_cast<float>(x);
  const auto atZ = static_cast<float>(z);
  const float half = radius_ / 2.0F;
  if (dx != 0) {
    const float front = atX + std::copysign(radius_, static_cast<float>(dx));
    return lineBlocked(columns_, gridIndex(front), gridIndex(atZ - half), gridIndex(atZ + half));
  }
  if (dz != 0) {
    const float front = atZ + std::copysign(radius_, static_cast<float>(dz));
    return lineBlocked(rows_, gridIndex(front), gridIndex(atX - half), gridIndex(atX + half));
  }
  return false;
}

bool ReachProbe::collidesOnLattice(std::int32_t i, std::int32_t j, std::int32_t di,
                                   std::int32_t dj) const {
  const auto at = [](const std::vector<std::int32_t>& lines, std::int32_t index) {
    return lines[static_cast<std::size_t>(index)];
  };
  if (di != 0) {
    return lineBlocked(columns_, at(di > 0 ? ahead_ : behind_, i), at(low_, j), at(high_, j));
  }
  if (dj != 0) {
    return lineBlocked(rows_, at(dj > 0 ? ahead_ : behind_, j), at(low_, i), at(high_, i));
  }
  return false;
}

bool deadPoint(const MapCollision& collision, glm::vec3 position, float radius) {
  return std::ranges::all_of(deadSteps(), [&](glm::vec2 step) {
    return game::field::stepCollides(collision, position, step, radius);
  });
}

namespace {

// The values of the map's ways out: the exits' cell values, and those with the script's step exits.
struct WaysOut {
  ValueSet exits{}; // the cell value of each warp exit
  ValueSet outs{};  // the values that lead out: exits on the collision, and script step exits
  bool any = false;
};

WaysOut waysOutOf(const ReachMap& map) {
  WaysOut ways;
  for (const std::uint8_t value : map.scriptExits) {
    ways.outs[value] = true;
  }
  for (const std::int32_t exit : map.exits) {
    const std::uint8_t value = exitValue(exit);
    ways.exits[value] = true;
    ways.outs[value] = ways.outs[value] || holdsValue(map.collision, value);
  }
  ways.any = std::ranges::contains(ways.outs, true);
  return ways;
}

// An arrival the walk starts from: its index in the map's arrivals and where it seeds the walk.
using StartedArrival = std::pair<std::size_t, Seeds>;

// The problems of standing at an arrival, before walking from it: inside an NPC, blocked or stuck.
// Returns whether the walk can start there.
bool checkArrival(const ReachMap& map, const ReachArrival& arrival, float radius,
                  std::vector<ReachFinding>& findings) {
  const CollisionCell cell = assets::collisionCellAt(arrival.position);
  if (map.collision.isBlocked(cell)) {
    findings.push_back(
        {.problem = ReachProblem::ArrivalBlocked, .cell = cell, .exit = arrival.exit});
    return false;
  }
  for (const ReachNpc& npc : map.npcs) {
    if (insideNpc(arrival.position, radius, npc)) {
      findings.push_back({.problem = ReachProblem::ArrivalInNpc,
                          .cell = cell,
                          .exit = arrival.exit,
                          .npc = npc.slot});
    }
  }
  if (deadPoint(map.collision, arrival.position, radius)) {
    findings.push_back({.problem = ReachProblem::ArrivalStuck, .cell = cell, .exit = arrival.exit});
    return false;
  }
  return true;
}

// Starts the walk from every arrival a player can stand at.
std::vector<StartedArrival> startArrivals(const ReachMap& map, Walk& walk, float radius,
                                          std::vector<ReachFinding>& findings) {
  std::vector<StartedArrival> started;
  for (std::size_t index = 0; index < map.arrivals.size(); ++index) {
    const ReachArrival& arrival = map.arrivals[index];
    if (!checkArrival(map, arrival, radius, findings)) {
      continue;
    }
    Seeds seeds = walk.seed(arrival.position);
    walk.start(seeds);
    started.emplace_back(index, std::move(seeds));
  }
  return started;
}

// A map no warp arrives at is walked from the spawn points of its warps.
bool startFallbacks(const ReachMap& map, Walk& walk) {
  bool started = false;
  for (const glm::vec3 position : map.fallbackStarts) {
    if (!map.collision.isBlocked(assets::collisionCellAt(position))) {
      walk.start(walk.seed(position));
      started = true;
    }
  }
  return started;
}

// The arrivals from which no way out can be walked to.
void findIsolatedArrivals(const ReachMap& map, const Walk& walk, const ValueSet& outs,
                          std::span<const StartedArrival> arrivals,
                          std::vector<ReachFinding>& findings) {
  std::vector<std::vector<std::int32_t>> groups;
  std::vector<bool> out;
  for (const auto& [index, seeds] : arrivals) {
    const bool onOut =
        std::ranges::any_of(std::views::iota(std::size_t{0}, outs.size()),
                            [&](std::size_t value) { return outs[value] && seeds.values[value]; });
    out.push_back(onOut);
    groups.push_back(onOut ? std::vector<std::int32_t>{} : seeds.points);
  }
  const std::vector<bool> leads = walk.leadingTo(outs, groups);
  for (std::size_t i = 0; i < arrivals.size(); ++i) {
    if (out[i] || leads[i]) {
      continue;
    }
    const ReachArrival& arrival = map.arrivals[arrivals[i].first];
    findings.push_back({.problem = ReachProblem::ArrivalIsolated,
                        .cell = assets::collisionCellAt(arrival.position),
                        .exit = arrival.exit});
  }
}

// The open cells next to a wall that the walk never reached and where a player gets stuck.
void findTrapCells(const ReachMap& map, const Walk& walk, float radius,
                   std::vector<ReachFinding>& findings) {
  for (std::int32_t row = 0; row < MapCollision::Size; ++row) {
    for (std::int32_t column = 0; column < MapCollision::Size; ++column) {
      const CollisionCell cell{.column = column, .row = row};
      if (map.collision.value(cell) != 0 || walk.reachedCell(cell) ||
          !nearWall(map.collision, cell) || !hasDeadPoint(map.collision, cell, radius)) {
        continue;
      }
      findings.push_back({.problem = ReachProblem::TrapCell, .cell = cell});
    }
  }
}

} // namespace

std::vector<ReachFinding> auditReach(const ReachMap& map, float radius) {
  std::vector<ReachFinding> findings;
  const ReachProbe probe{map.collision, radius};
  const WaysOut ways = waysOutOf(map);
  Walk walk{map.collision, probe, ways.exits};
  const std::vector<StartedArrival> arrivals = startArrivals(map, walk, radius, findings);
  const bool started = !arrivals.empty() || (map.arrivals.empty() && startFallbacks(map, walk));
  if (!started) {
    std::ranges::stable_sort(findings, {}, &ReachFinding::problem);
    return findings;
  }
  walk.run();
  if (ways.any && !arrivals.empty()) {
    findIsolatedArrivals(map, walk, ways.outs, arrivals, findings);
  }
  for (const std::int32_t exit : map.exits) {
    if (holdsValue(map.collision, exitValue(exit)) && !walk.reachesValue(exitValue(exit))) {
      findings.push_back({.problem = ReachProblem::ExitUnreachable, .exit = exit});
    }
  }
  findTrapCells(map, walk, radius, findings);
  std::ranges::stable_sort(findings, {}, &ReachFinding::problem);
  return findings;
}

std::string reachMessage(std::string_view map, const ReachFinding& finding) {
  switch (finding.problem) {
  case ReachProblem::TrapCell:
    return std::format("{}: cell ({}, {}) is free but no walk from the arrivals enters it, and a "
                       "body there can never move again: block it in field/collision_fixes",
                       map, finding.cell.column, finding.cell.row);
  case ReachProblem::ArrivalBlocked:
    return std::format("{}: the arrival of exit {} stands on blocked cell ({}, {})", map,
                       finding.exit, finding.cell.column, finding.cell.row);
  case ReachProblem::ArrivalInNpc:
    return std::format("{}: the arrival of exit {} lies inside the body of NPC record {}", map,
                       finding.exit, finding.npc);
  case ReachProblem::ArrivalStuck:
    return std::format("{}: the player cannot take a step from the arrival of exit {} in cell "
                       "({}, {})",
                       map, finding.exit, finding.cell.column, finding.cell.row);
  case ReachProblem::ArrivalIsolated:
    return std::format("{}: from the arrival of exit {} in cell ({}, {}) the player walks to no "
                       "exit",
                       map, finding.exit, finding.cell.column, finding.cell.row);
  case ReachProblem::ExitUnreachable:
    return std::format("{}: no walk from the arrivals reaches a cell of exit {}'s trigger ({})",
                       map, finding.exit, assets::FirstWarpTrigger + finding.exit);
  }
  return std::string{map};
}

namespace {

constexpr std::string_view CityStage =
    "room02, room12 and room14 send the player here only while trigger 203 is clear, File City's first stage, "
    "which has no door into them; later stages enter twna02 to twna13, whose spawns stand on free floor";

constexpr std::array Allowed{
    AllowedReach{
        .map = "twna01", .problem = ReachProblem::ArrivalBlocked, .exit = 3, .reason = CityStage},
    AllowedReach{
        .map = "twna01", .problem = ReachProblem::ArrivalBlocked, .exit = 4, .reason = CityStage},
    AllowedReach{
        .map = "twna01", .problem = ReachProblem::ArrivalBlocked, .exit = 5, .reason = CityStage},
};

} // namespace

bool allowedReach(std::string_view map, const ReachFinding& finding) {
  return std::ranges::any_of(Allowed, [&](const AllowedReach& allowed) {
    return allowed.map == map && allowed.problem == finding.problem && allowed.exit == finding.exit;
  });
}

} // namespace dwe::dwx
