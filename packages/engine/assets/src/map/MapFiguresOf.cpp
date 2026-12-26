#include "map/MapFiguresOf.hpp"

#include <AssetsMessages.hpp>
#include <CoreCollisionTriggers.hpp>
#include <MapDocument.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dwe::assets {

namespace {

// As many points of one figure as the grid has cells: steps of a cell or more never need more.
constexpr std::size_t MostPoints = 10'000;

// A cell a figure can be left on: no wall, exit or step cell.
bool isRoom(const MapCollision& grid, CollisionCell cell) {
  const std::int32_t value = grid.value(cell);
  const auto within = [value](std::int32_t first, std::int32_t end) {
    return value >= first && value < end;
  };
  return !grid.isBlocked(cell) &&
         !within(core::collision::FirstStepTrigger, core::collision::FirstConfirmTrigger) &&
         !within(core::collision::FirstWarpTrigger,
                 core::collision::FirstWarpTrigger + core::collision::WarpTriggerCount);
}

// The first point a figure can be taken to on one of the grids only.
std::optional<glm::ivec2> pointOfOneOnly(const MapFigure& figure, const MapCollision& one,
                                         const MapCollision& other) {
  std::vector<glm::ivec2> steps = figure.push.steps;
  if (figure.ride) {
    steps.append_range(figure.ride->steps);
  }
  const glm::ivec2 home{figure.position.x, figure.position.z};
  std::vector<glm::ivec2> points{home};
  std::set<std::pair<std::int32_t, std::int32_t>> seen{{home.x, home.y}};
  for (std::size_t next = 0; next < points.size(); ++next) {
    const glm::ivec2 point = points[next];
    const auto under = cellsUnder(toWorldPosition({point.x, figure.position.y, point.y}),
                                  static_cast<float>(figure.radius));
    const auto roomOn = [&under](const MapCollision& grid) {
      return std::ranges::all_of(under, [&](CollisionCell cell) { return isRoom(grid, cell); });
    };
    const bool room = roomOn(one);
    if (room != roomOn(other)) {
      return point;
    }
    if (!room && next > 0) {
      continue;
    }
    for (const glm::ivec2 step : steps) {
      const glm::ivec2 there = point + step;
      if (points.size() < MostPoints && seen.emplace(there.x, there.y).second) {
        points.push_back(there);
      }
    }
  }
  return std::nullopt;
}

core::Result<void> checkSameGrid(const MapDocument& map, const MapDocument& owner) {
  for (const MapFigure& figure : owner.figures) {
    if (const auto point = pointOfOneOnly(figure, map.collision, owner.collision)) {
      return core::fail(messages::formatMessage(messages::FiguresOfOtherGrid, map.id, owner.id,
                                                figure.id, point->x, point->y));
    }
  }
  return {};
}

} // namespace

core::Result<void> checkFiguresOf(const VirtualFileSystem& vfs, std::string_view mapId) {
  const auto map = loadMapDocument(vfs, mapId);
  if (!map || map->figuresOf.empty()) {
    return {};
  }
  const std::string& from = map->figuresOf;
  const auto sourceOf = [&vfs](std::string_view id) {
    const auto data = mapDataId(id);
    return data ? vfs.resolve(*data) : nullptr;
  };
  const AssetSource* own = sourceOf(mapId);
  const AssetSource* theirs = sourceOf(from);
  if (own == nullptr || theirs == nullptr) {
    return core::fail(messages::formatMessage(messages::FiguresOfNoMap, mapId, from));
  }
  if (own->packId != theirs->packId) {
    return core::fail(messages::formatMessage(messages::FiguresOfOtherPack, mapId, own->packId,
                                              from, theirs->packId));
  }
  const auto owner = loadMapDocument(vfs, from);
  if (!owner) {
    return {};
  }
  if (!owner->figuresOf.empty()) {
    return core::fail(
        messages::formatMessage(messages::FiguresOfChain, mapId, from, owner->figuresOf));
  }
  if (owner->figures.empty()) {
    return core::fail(messages::formatMessage(messages::FiguresOfNone, mapId, from));
  }
  return checkSameGrid(*map, *owner);
}

} // namespace dwe::assets
