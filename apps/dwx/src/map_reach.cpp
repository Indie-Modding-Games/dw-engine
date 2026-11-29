#include "map_reach.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/map_table.hpp>
#include <dwe/assets/map_warps.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/field/collision_fixes.hpp>
#include <dwe/game/field/grid.hpp>
#include <dwe/game/field/npc_spawns.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/game/field/script_warps.hpp>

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

namespace dwe::dwx {

namespace {

using assets::CollisionCell;
using assets::MapCollision;

constexpr std::int32_t GridHalf = MapCollision::Size / 2 * 100;
constexpr std::int32_t LatticeSize = MapCollision::Size * 100 / ReachStep;
constexpr std::int32_t DeadLattice = 5;
constexpr std::int32_t WallNear = 2;

constexpr std::array<std::array<std::int32_t, 2>, 4> LatticeMoves{
    {{ReachStep, 0}, {-ReachStep, 0}, {0, ReachStep}, {0, -ReachStep}}};

const std::vector<glm::vec2>& deadSteps() {
  static const std::vector<glm::vec2> steps = [] {
    std::set<std::pair<std::int32_t, std::int32_t>> unique;
    for (std::int32_t k = 0; k < DeadStepDirections; ++k) {
      const double angle = 2.0 * std::numbers::pi * k / DeadStepDirections;
      unique.emplace(static_cast<std::int32_t>(std::lround(DeadStepLength * std::cos(angle))),
                     static_cast<std::int32_t>(std::lround(DeadStepLength * std::sin(angle))));
    }
    std::vector<glm::vec2> out;
    for (const auto& [x, z] : unique) {
      out.emplace_back(static_cast<float>(x), static_cast<float>(z));
    }
    return out;
  }();
  return steps;
}

using ValueSet = std::array<bool, 256>;

std::int32_t floorToStep(std::int32_t value) {
  const std::int32_t rest = value % ReachStep;
  return rest < 0 ? value - rest - ReachStep : value - rest;
}

std::size_t cellIndexOf(CollisionCell cell) {
  return (static_cast<std::size_t>(cell.row) * MapCollision::Size) +
         static_cast<std::size_t>(cell.column);
}

std::int32_t gridIndex(float coordinate) {
  return static_cast<std::int32_t>(std::floor(coordinate / assets::CollisionCellSize)) +
         (MapCollision::Size / 2);
}

std::uint8_t valueAt(const MapCollision& collision, CollisionCell cell) {
  return MapCollision::contains(cell) ? collision.values()[cellIndexOf(cell)]
                                      : MapCollision::BlockedBit;
}

// Where a start's body can walk within LocalReach steps of its own lattice, and the points of the
// shared lattice it steps onto from there: a start need not stand on the shared lattice.
struct Seeds {
  std::vector<std::int32_t> points;
  std::vector<std::size_t> cells;
  ValueSet values{};
  ValueSet startValues{};
};

constexpr std::int32_t LocalReach = 10;

// The walk of bodies over the shared lattice, ReachStep units apart from the grid's corner. A
// point on an exit's trigger is reached but not walked on from: the field changes the map there.
class Walk {
public:
  static constexpr std::uint8_t Reached = 1;
  static constexpr std::uint8_t Walked = 2;

  Walk(const MapCollision& collision, const ReachProbe& probe, const ValueSet& wayOut)
      : collision_(&collision), probe_(&probe), wayOut_(&wayOut),
        reached_(static_cast<std::size_t>(LatticeSize) * LatticeSize, 0),
        cells_(static_cast<std::size_t>(MapCollision::Size) * MapCollision::Size, 0) {
    for (std::int32_t i = 0; i < LatticeSize; ++i) {
      const std::int32_t at = (i * ReachStep) - GridHalf;
      const auto world = static_cast<float>(at);
      columns_[static_cast<std::size_t>(i)] = assets::originalCellAt({world, 0.0F, 0.0F}).column;
      rows_[static_cast<std::size_t>(i)] = assets::originalCellAt({0.0F, 0.0F, world}).row;
    }
  }

  [[nodiscard]] Seeds seed(glm::vec3 position) const {
    Seeds seeds;
    const auto originX = static_cast<std::int32_t>(std::lround(position.x));
    const auto originZ = static_cast<std::int32_t>(std::lround(position.z));
    constexpr std::int32_t Side = (2 * LocalReach) + 1;
    std::vector<std::uint8_t> reached(static_cast<std::size_t>(Side) * Side, 0);
    std::vector<std::array<std::int32_t, 2>> queue{{LocalReach, LocalReach}};
    reached[(static_cast<std::size_t>(LocalReach) * Side) + LocalReach] = 1;
    const auto local = [&](std::int32_t i, std::int32_t j) {
      return glm::ivec2{originX + ((i - LocalReach) * ReachStep),
                        originZ + ((j - LocalReach) * ReachStep)};
    };
    seeds.startValues[valueAt(*collision_, assets::originalCellAt(position))] = true;
    for (std::size_t next = 0; next < queue.size(); ++next) {
      const auto [i, j] = queue[next];
      const glm::ivec2 at = local(i, j);
      const glm::vec3 world{static_cast<float>(at.x), 0.0F, static_cast<float>(at.y)};
      if (const CollisionCell cell = assets::collisionCellAt(world); MapCollision::contains(cell)) {
        seeds.cells.push_back(cellIndexOf(cell));
      }
      const std::uint8_t value = valueAt(*collision_, assets::originalCellAt(world));
      if ((value & MapCollision::BlockedBit) == 0) {
        seeds.values[value] = true;
      }
      if ((*wayOut_)[value] && !seeds.startValues[value]) {
        continue;
      }
      stepOntoLattice(at, seeds);
      for (const auto& [dx, dz] : LatticeMoves) {
        const std::int32_t ni = i + (dx / ReachStep);
        const std::int32_t nj = j + (dz / ReachStep);
        if (ni < 0 || nj < 0 || ni >= Side || nj >= Side) {
          continue;
        }
        auto& mark = reached[(static_cast<std::size_t>(nj) * Side) + static_cast<std::size_t>(ni)];
        if (mark == 0 && !probe_->collides(at.x, at.y, dx, dz)) {
          mark = 1;
          queue.push_back({ni, nj});
        }
      }
    }
    seeds.values[0] = false;
    return seeds;
  }

  void start(const Seeds& seeds) {
    for (const std::size_t cell : seeds.cells) {
      cells_[cell] = 1;
    }
    for (std::size_t value = 0; value < values_.size(); ++value) {
      values_[value] = values_[value] || seeds.values[value];
      startValues_[value] = startValues_[value] || seeds.startValues[value];
    }
    for (const std::int32_t point : seeds.points) {
      if (reached_[static_cast<std::size_t>(point)] == 0) {
        visit(point);
      }
    }
  }

  void run() {
    for (std::size_t next = 0; next < queue_.size(); ++next) {
      const std::int32_t point = queue_[next];
      const std::int32_t u = point % LatticeSize;
      const std::int32_t v = point / LatticeSize;
      for (const auto& [dx, dz] : LatticeMoves) {
        const std::int32_t nu = u + (dx / ReachStep);
        const std::int32_t nv = v + (dz / ReachStep);
        if (nu < 0 || nv < 0 || nu >= LatticeSize || nv >= LatticeSize) {
          continue;
        }
        const std::int32_t to = (nv * LatticeSize) + nu;
        // The leading edge where the body stands before the step, as dw1horizon's checker tests it:
        // a body's edge may touch the cell beside a wall, which then counts as walked.
        if (reached_[static_cast<std::size_t>(to)] == 0 &&
            !probe_->collidesOnLattice(u, v, dx / ReachStep, dz / ReachStep)) {
          visit(to);
        }
      }
    }
  }

  // Which groups of reached points hold one from which the walk goes on to a point standing on one
  // of `targets`: the walk run backwards from them, until every group has one.
  [[nodiscard]] std::vector<bool>
  leadingTo(const ValueSet& targets, const std::vector<std::vector<std::int32_t>>& groups) const {
    constexpr std::uint8_t Leads = 1;
    constexpr std::uint8_t Wanted = 2;
    std::vector<bool> found(groups.size(), false);
    std::vector<std::pair<std::int32_t, std::size_t>> owners;
    std::vector<std::uint8_t> marks(reached_.size(), 0);
    for (std::size_t group = 0; group < groups.size(); ++group) {
      for (const std::int32_t point : groups[group]) {
        owners.emplace_back(point, group);
        marks[static_cast<std::size_t>(point)] |= Wanted;
      }
    }
    std::ranges::sort(owners);
    auto left = std::ranges::count_if(groups, [](const auto& group) { return !group.empty(); });
    std::vector<std::int32_t> queue;
    const auto mark = [&](std::int32_t point) {
      std::uint8_t& at = marks[static_cast<std::size_t>(point)];
      at |= Leads;
      queue.push_back(point);
      if ((at & Wanted) == 0) {
        return;
      }
      for (auto owner = std::ranges::lower_bound(owners, std::pair{point, std::size_t{0}});
           owner != owners.end() && owner->first == point; ++owner) {
        if (!found[owner->second]) {
          found[owner->second] = true;
          --left;
        }
      }
    };
    for (const std::int32_t point : visited_) {
      if (targets[valueOf(point)]) {
        mark(point);
      }
    }
    for (std::size_t next = 0; next < queue.size() && left > 0; ++next) {
      const std::int32_t point = queue[next];
      const std::int32_t u = point % LatticeSize;
      const std::int32_t v = point / LatticeSize;
      for (const auto& [dx, dz] : LatticeMoves) {
        const std::int32_t pu = u - (dx / ReachStep);
        const std::int32_t pv = v - (dz / ReachStep);
        if (pu < 0 || pv < 0 || pu >= LatticeSize || pv >= LatticeSize) {
          continue;
        }
        const std::int32_t from = (pv * LatticeSize) + pu;
        if ((marks[static_cast<std::size_t>(from)] & Leads) == 0 &&
            reached_[static_cast<std::size_t>(from)] == Walked &&
            !probe_->collidesOnLattice(pu, pv, dx / ReachStep, dz / ReachStep)) {
          mark(from);
        }
      }
    }
    return found;
  }

  [[nodiscard]] bool reachedCell(CollisionCell cell) const {
    return cells_[cellIndexOf(cell)] != 0;
  }

  [[nodiscard]] bool reachesValue(std::uint8_t value) const { return values_[value]; }

private:
  [[nodiscard]] std::uint8_t valueOf(std::int32_t point) const {
    const std::int32_t column = columns_[static_cast<std::size_t>(point % LatticeSize)];
    const std::int32_t row = rows_[static_cast<std::size_t>(point / LatticeSize)];
    return valueAt(*collision_, {.column = column, .row = row});
  }

  // From a point of a start's lattice to the corners of its square of the shared lattice, a step
  // along x and one along z, in either order.
  void stepOntoLattice(glm::ivec2 at, Seeds& seeds) const {
    const std::int32_t lowX = floorToStep(at.x);
    const std::int32_t lowZ = floorToStep(at.y);
    for (const std::int32_t x : {lowX, lowX + ReachStep}) {
      for (const std::int32_t z : {lowZ, lowZ + ReachStep}) {
        if ((x != lowX && x - ReachStep == at.x) || (z != lowZ && z - ReachStep == at.y)) {
          continue; // on the lattice line already: the low corner is the same point
        }
        const std::int32_t dx = x - at.x;
        const std::int32_t dz = z - at.y;
        const bool alongX = (dx == 0 || !probe_->collides(at.x, at.y, dx, 0)) &&
                            (dz == 0 || !probe_->collides(x, at.y, 0, dz));
        const bool alongZ = (dz == 0 || !probe_->collides(at.x, at.y, 0, dz)) &&
                            (dx == 0 || !probe_->collides(at.x, z, dx, 0));
        const std::int32_t u = (x + GridHalf) / ReachStep;
        const std::int32_t v = (z + GridHalf) / ReachStep;
        if ((alongX || alongZ) && x + GridHalf >= 0 && z + GridHalf >= 0 && u < LatticeSize &&
            v < LatticeSize) {
          seeds.points.push_back((v * LatticeSize) + u);
        }
      }
    }
  }

  void visit(std::int32_t point) {
    reached_[static_cast<std::size_t>(point)] = Reached;
    visited_.push_back(point);
    const std::int32_t u = point % LatticeSize;
    const std::int32_t v = point / LatticeSize;
    cells_[(static_cast<std::size_t>(v / 10) * MapCollision::Size) +
           static_cast<std::size_t>(u / 10)] = 1;
    const std::uint8_t value = valueOf(point);
    if ((value & MapCollision::BlockedBit) == 0 && value != 0) {
      values_[value] = true;
    }
    // The field takes a trigger only when the player steps onto it from another value: one it
    // arrives on is left alone.
    if (!(*wayOut_)[value] || startValues_[value]) {
      reached_[static_cast<std::size_t>(point)] = Walked;
      queue_.push_back(point);
    }
  }

  const MapCollision* collision_;
  const ReachProbe* probe_;
  const ValueSet* wayOut_;
  std::array<std::int32_t, LatticeSize> columns_{};
  std::array<std::int32_t, LatticeSize> rows_{};
  std::vector<std::uint8_t> reached_;
  std::vector<std::uint8_t> cells_;
  ValueSet values_{};
  ValueSet startValues_{};
  std::vector<std::int32_t> visited_;
  std::vector<std::int32_t> queue_;
};

bool nearWall(const MapCollision& collision, CollisionCell cell) {
  for (std::int32_t dz = -WallNear; dz <= WallNear; ++dz) {
    for (std::int32_t dx = -WallNear; dx <= WallNear; ++dx) {
      if (collision.isBlocked({.column = cell.column + dx, .row = cell.row + dz})) {
        return true;
      }
    }
  }
  return false;
}

bool hasDeadPoint(const MapCollision& collision, CollisionCell cell, float radius) {
  const glm::vec3 corner = assets::collisionCellMin(cell);
  for (std::int32_t x = 0; x < 100; x += DeadLattice) {
    for (std::int32_t z = 0; z < 100; z += DeadLattice) {
      const glm::vec3 point =
          corner + glm::vec3{static_cast<float>(x), 0.0F, static_cast<float>(z)};
      if (deadPoint(collision, point, radius)) {
        return true;
      }
    }
  }
  return false;
}

std::uint8_t exitValue(std::int32_t exit) {
  return static_cast<std::uint8_t>(assets::FirstWarpTrigger + exit);
}

bool holdsValue(const MapCollision& collision, std::uint8_t value) {
  return std::ranges::contains(collision.values(), value);
}

bool insideNpc(glm::vec3 at, float radius, const ReachNpc& npc) {
  // map.c: entityIsInEntity: the two squares meet on x and on z, edges included.
  const float reach = radius + npc.radius;
  return std::abs(at.x - npc.position.x) <= reach && std::abs(at.z - npc.position.z) <= reach;
}

} // namespace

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
    return true; // cells outside the grid are blocked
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

std::vector<ReachFinding> auditReach(const ReachMap& map, float radius) {
  std::vector<ReachFinding> findings;
  const ReachProbe probe{map.collision, radius};
  ValueSet wayOut{};
  ValueSet outs{};
  for (const std::uint8_t value : map.scriptExits) {
    outs[value] = true;
  }
  for (const std::int32_t exit : map.exits) {
    wayOut[exitValue(exit)] = true;
    outs[exitValue(exit)] = outs[exitValue(exit)] || holdsValue(map.collision, exitValue(exit));
  }
  const bool anyOut = std::ranges::contains(outs, true);

  Walk walk{map.collision, probe, wayOut};
  std::vector<std::pair<std::size_t, Seeds>> arrivals;
  for (const ReachArrival& arrival : map.arrivals) {
    const CollisionCell cell = assets::collisionCellAt(arrival.position);
    if (map.collision.isBlocked(cell)) {
      findings.push_back(
          {.problem = ReachProblem::ArrivalBlocked, .cell = cell, .exit = arrival.exit});
      continue;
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
      findings.push_back(
          {.problem = ReachProblem::ArrivalStuck, .cell = cell, .exit = arrival.exit});
      continue;
    }
    Seeds seeds = walk.seed(arrival.position);
    walk.start(seeds);
    arrivals.emplace_back(static_cast<std::size_t>(&arrival - map.arrivals.data()),
                          std::move(seeds));
  }
  bool started = !arrivals.empty();
  if (map.arrivals.empty()) {
    for (const glm::vec3 position : map.fallbackStarts) {
      if (!map.collision.isBlocked(assets::collisionCellAt(position))) {
        walk.start(walk.seed(position));
        started = true;
      }
    }
  }
  if (!started) {
    std::ranges::stable_sort(findings, {}, &ReachFinding::problem);
    return findings; // nothing says where the player walks
  }
  walk.run();

  if (anyOut && !arrivals.empty()) {
    std::vector<std::vector<std::int32_t>> groups;
    std::vector<bool> out;
    for (const auto& [index, seeds] : arrivals) {
      const bool onOut = std::ranges::any_of(
          std::views::iota(std::size_t{0}, outs.size()),
          [&](std::size_t value) { return outs[value] && seeds.values[value]; });
      out.push_back(onOut);
      groups.push_back(onOut ? std::vector<std::int32_t>{} : seeds.points);
    }
    const std::vector<bool> leads = walk.leadingTo(outs, groups);
    for (std::size_t i = 0; i < arrivals.size(); ++i) {
      if (!out[i] && !leads[i]) {
        const ReachArrival& arrival = map.arrivals[arrivals[i].first];
        findings.push_back({.problem = ReachProblem::ArrivalIsolated,
                            .cell = assets::collisionCellAt(arrival.position),
                            .exit = arrival.exit});
      }
    }
  }
  for (const std::int32_t exit : map.exits) {
    if (holdsValue(map.collision, exitValue(exit)) && !walk.reachesValue(exitValue(exit))) {
      findings.push_back({.problem = ReachProblem::ExitUnreachable, .exit = exit});
    }
  }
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
  std::ranges::stable_sort(findings, {}, &ReachFinding::problem);
  return findings;
}

namespace {

struct StackFacts {
  assets::MapTable maps;
  std::vector<game::field::CollisionFix> fixes;
  std::vector<game::field::ScriptWarp> scriptWarps;
  std::vector<game::field::NpcSpawnRule> spawns;
  std::optional<assets::DigimonTable> species;
  float radius = 100.0F;
};

using ExitsOf = std::map<std::string, std::set<std::int32_t>, std::less<>>;

} // namespace

core::Result<std::vector<MapReach>> auditStackReach(const assets::VirtualFileSystem& vfs) {
  auto fixesId = assets::AssetId::parse("field/collision_fixes");
  if (!fixesId || vfs.resolve(*fixesId) == nullptr) {
    return std::vector<MapReach>{};
  }
  StackFacts facts;
  auto table = assets::loadMapTable(vfs);
  if (!table) {
    return std::unexpected{table.error()};
  }
  facts.maps = std::move(*table);
  auto fixes = game::field::loadCollisionFixes(vfs);
  if (!fixes) {
    return std::unexpected{fixes.error()};
  }
  facts.fixes = std::move(*fixes);
  if (auto warps = game::field::loadScriptWarps(vfs)) {
    facts.scriptWarps = std::move(*warps);
  }
  if (auto spawns = game::field::loadNpcSpawns(vfs)) {
    facts.spawns = std::move(*spawns);
  }
  if (auto rules = game::field::loadFieldRules(vfs)) {
    facts.radius = rules->player.radius;
  }
  if (auto id = assets::AssetId::parse("data/digimon"); id && vfs.resolve(*id) != nullptr) {
    if (auto species = assets::loadDigimonTable(vfs, *id)) {
      facts.species = std::move(*species);
    }
  }

  std::map<std::string, assets::MapDocument, std::less<>> documents;
  for (const assets::MapEntry& entry : facts.maps.maps) {
    auto dataId = assets::mapDataId(entry.id);
    if (!dataId || vfs.resolve(*dataId) == nullptr) {
      continue;
    }
    auto document = assets::loadMapDocument(vfs, entry.id);
    if (!document) {
      continue; // checkContent reports it
    }
    (void)assets::resolveWarpTargets(*document, facts.maps, assets::isBaseMapData(vfs, entry.id));
    game::field::applyCollisionFixes(document->collision, entry.id, facts.fixes);
    documents.emplace(entry.id, std::move(*document));
  }

  ExitsOf arrivals;
  for (const auto& [id, document] : documents) {
    for (const assets::MapWarp& warp : document.warps) {
      if (warp.targetMapId) {
        arrivals[*warp.targetMapId].insert(warp.targetExit);
      }
    }
  }
  // A section run on arrival places the player itself.
  for (const game::field::ScriptWarp& warp : facts.scriptWarps) {
    if (warp.targetMap && !warp.arrivalSection) {
      arrivals[*warp.targetMap].insert(warp.targetExit);
    }
  }
  if (auto start = game::field::loadFieldWarps(vfs)) {
    arrivals[start->startMap].insert(start->startExit);
  }

  std::vector<ReachMap> maps;
  for (auto& [id, document] : documents) {
    ReachMap& map = maps.emplace_back();
    map.id = id;
    map.collision = std::move(document.collision);
    const auto entered = arrivals.find(id);
    for (const assets::MapWarp& warp : document.warps) {
      if (entered != arrivals.end() && entered->second.contains(warp.exit)) {
        map.arrivals.push_back({.exit = warp.exit, .position = assets::warpSpawn(warp).position});
      }
      if (warp.spawn.x != 0 || warp.spawn.z != 0) {
        map.fallbackStarts.push_back(assets::warpSpawn(warp).position);
      }
      if (warp.targetMapId) {
        map.exits.push_back(warp.exit);
      }
    }
    for (const game::field::ScriptWarp& warp : facts.scriptWarps) {
      if (warp.map == id && warp.via == game::field::WarpVia::Step && warp.targetMap &&
          warp.section > 0 && warp.section < 256 &&
          !std::ranges::contains(map.scriptExits, static_cast<std::uint8_t>(warp.section))) {
        map.scriptExits.push_back(static_cast<std::uint8_t>(warp.section));
      }
    }
    for (std::size_t slot = 0; slot < document.npcs.size(); ++slot) {
      const assets::MapNpc& record = document.npcs[slot];
      // Only a touch starts an NPC's section: the field lets a body walk out of a square it
      // starts in (FieldNpcs::blocks stops steps toward its centre only).
      const bool touched = std::ranges::any_of(facts.spawns, [&](const auto& rule) {
        return rule.map == id && rule.slot == slot && rule.autotalk;
      });
      if (!touched || record.currentHp == 0 || !record.digimon || !facts.species) {
        continue;
      }
      if (const assets::DigimonRow* row = facts.species->find(*record.digimon)) {
        map.npcs.push_back({.slot = slot,
                            .position = assets::toWorldPosition(record.position),
                            .radius = static_cast<float>(row->radius)});
      }
    }
  }

  std::vector<std::vector<ReachFinding>> findings(maps.size());
  std::atomic<std::size_t> next{0};
  const auto worker = [&] {
    for (std::size_t index = next++; index < maps.size(); index = next++) {
      findings[index] = auditReach(maps[index], facts.radius);
    }
  };
  {
    std::vector<std::jthread> threads(std::clamp(std::thread::hardware_concurrency(), 1U, 16U) - 1);
    for (std::jthread& thread : threads) {
      thread = std::jthread{worker};
    }
    worker();
  }

  std::vector<MapReach> out;
  for (std::size_t index = 0; index < maps.size(); ++index) {
    const std::string& id = maps[index].id;
    std::erase_if(findings[index],
                  [&](const ReachFinding& finding) { return allowedReach(id, finding); });
    if (findings[index].empty()) {
      continue;
    }
    auto dataId = assets::mapDataId(id);
    const assets::AssetSource* source = dataId ? vfs.resolve(*dataId) : nullptr;
    out.push_back({.map = id,
                   .file = source != nullptr ? assets::pathText(source->file) : id,
                   .findings = std::move(findings[index])});
  }
  return out;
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
