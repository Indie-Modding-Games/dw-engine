#pragma once

#include <AssetsMapWarps.hpp>
#include <FieldGrid.hpp>
#include <MapDocument.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <set>
#include <utility>
#include <vector>

#include "map_reach.hpp"

// The walk through a map's collision that the reach audit runs: the lattice of points a player of
// some radius can stand on, flooded from where the player arrives.
namespace dwe::dwx::reach {

using assets::CollisionCell;
using assets::MapCollision;

inline constexpr std::int32_t GridHalf = MapCollision::Size / 2 * 100;
inline constexpr std::int32_t LatticeSize = MapCollision::Size * 100 / ReachStep;
inline constexpr std::int32_t DeadLattice = 5;
inline constexpr std::int32_t WallNear = 2;

inline constexpr std::array<std::array<std::int32_t, 2>, 4> LatticeMoves{
    {{ReachStep, 0}, {-ReachStep, 0}, {0, ReachStep}, {0, -ReachStep}}};

inline const std::vector<glm::vec2>& deadSteps() {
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

inline std::int32_t floorToStep(std::int32_t value) {
  const std::int32_t rest = value % ReachStep;
  return rest < 0 ? value - rest - ReachStep : value - rest;
}

inline std::size_t cellIndexOf(CollisionCell cell) {
  return (static_cast<std::size_t>(cell.row) * MapCollision::Size) +
         static_cast<std::size_t>(cell.column);
}

inline std::int32_t gridIndex(float coordinate) {
  return static_cast<std::int32_t>(std::floor(coordinate / assets::CollisionCellSize)) +
         (MapCollision::Size / 2);
}

inline std::uint8_t valueAt(const MapCollision& collision, CollisionCell cell) {
  return MapCollision::contains(cell) ? collision.values()[cellIndexOf(cell)]
                                      : MapCollision::BlockedBit;
}

struct Seeds {
  std::vector<std::int32_t> points;
  std::vector<std::size_t> cells;
  ValueSet values{};
  ValueSet startValues{};
};

inline constexpr std::int32_t LocalReach = 10;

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
        if (reached_[static_cast<std::size_t>(to)] == 0 &&
            !probe_->collidesOnLattice(u, v, dx / ReachStep, dz / ReachStep)) {
          visit(to);
        }
      }
    }
  }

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

  void stepOntoLattice(glm::ivec2 at, Seeds& seeds) const {
    const std::int32_t lowX = floorToStep(at.x);
    const std::int32_t lowZ = floorToStep(at.y);
    for (const std::int32_t x : {lowX, lowX + ReachStep}) {
      for (const std::int32_t z : {lowZ, lowZ + ReachStep}) {
        if ((x != lowX && x - ReachStep == at.x) || (z != lowZ && z - ReachStep == at.y)) {
          continue;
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
    // A trigger fires only when stepped onto from another value.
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

inline bool nearWall(const MapCollision& collision, CollisionCell cell) {
  for (std::int32_t dz = -WallNear; dz <= WallNear; ++dz) {
    for (std::int32_t dx = -WallNear; dx <= WallNear; ++dx) {
      if (collision.isBlocked({.column = cell.column + dx, .row = cell.row + dz})) {
        return true;
      }
    }
  }
  return false;
}

inline bool hasDeadPoint(const MapCollision& collision, CollisionCell cell, float radius) {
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

inline std::uint8_t exitValue(std::int32_t exit) {
  return static_cast<std::uint8_t>(assets::FirstWarpTrigger + exit);
}

inline bool holdsValue(const MapCollision& collision, std::uint8_t value) {
  return std::ranges::contains(collision.values(), value);
}

inline bool insideNpc(glm::vec3 at, float radius, const ReachNpc& npc) {
  // map.c: entityIsInEntity: the two squares meet on x and on z, edges included.
  const float reach = radius + npc.radius;
  return std::abs(at.x - npc.position.x) <= reach && std::abs(at.z - npc.position.z) <= reach;
}

} // namespace dwe::dwx::reach
