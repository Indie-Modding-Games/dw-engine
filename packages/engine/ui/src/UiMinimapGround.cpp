#include <UiMinimapGround.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

#include "minimap/MinimapCells.hpp"

namespace dwe::ui {
namespace {

// In cells: the widest ground that stands still, the closest view of a room, how far a map that
// follows the player is seen, and how near the ground's edge its centre goes.
constexpr float StillRadius = 14.0F;
constexpr float ClosestRadius = 5.0F;
constexpr float FollowRadius = 18.0F;
constexpr float FollowInset = 13.5F;
// Room between a still map's farthest corner and the rim.
constexpr float StillMargin = 0.3F;

// How far from the ground an exit still belongs to it, and the share of the largest area another
// one without an exit needs to be shown.
constexpr int ExitReach = 2;
constexpr float ScrapShare = 0.04F;
// The largest hole of a wide map's ground, in cells, that its outline passes by: a post or a stone.
constexpr int PostCells = 16;

bool wellFormed(const MinimapGrid& grid) {
  return grid.columns > 0 && grid.rows > 0 && grid.cellSize > 0.0F &&
         grid.cells.size() ==
             static_cast<std::size_t>(grid.columns) * static_cast<std::size_t>(grid.rows);
}

// The joined areas of the cells of one kind: the area of each cell, counted from 1, and their
// sizes.
struct Areas {
  std::vector<int> of;
  std::vector<int> sizes{0};
};

// The cell `x` columns and `y` rows away from another one; none past the grid's edges.
std::optional<std::size_t> cellBeside(const MinimapGrid& grid, std::size_t cell, int x, int y) {
  const auto columns = static_cast<std::size_t>(grid.columns);
  const int column = static_cast<int>(cell % columns) + x;
  const int row = static_cast<int>(cell / columns) + y;
  const bool inside = column >= 0 && row >= 0 && column < grid.columns && row < grid.rows;
  return inside ? std::optional{indexOf(grid, column, row)} : std::nullopt;
}

// Gives the next area's number to the cells of `kind` joined to `start`.
void fillArea(const MinimapGrid& grid, MinimapCell kind, std::size_t start, Areas& areas) {
  const int area = static_cast<int>(areas.sizes.size());
  std::vector<std::size_t> pending{start};
  areas.of[start] = area;
  areas.sizes.push_back(0);
  while (!pending.empty()) {
    const std::size_t cell = pending.back();
    pending.pop_back();
    ++areas.sizes.back();
    for (const auto [x, y] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
      const auto next = cellBeside(grid, cell, x, y);
      if (next && grid.cells[*next] == kind && areas.of[*next] == 0) {
        areas.of[*next] = area;
        pending.push_back(*next);
      }
    }
  }
}

Areas areasOf(const MinimapGrid& grid, MinimapCell kind) {
  Areas areas{.of = std::vector<int>(grid.cells.size(), 0)};
  for (std::size_t cell = 0; cell < grid.cells.size(); ++cell) {
    if (grid.cells[cell] == kind && areas.of[cell] == 0) {
      fillArea(grid, kind, cell, areas);
    }
  }
  return areas;
}

// The areas no farther than ExitReach steps from a cell; the areas' 0 among them.
std::vector<int> areasBy(const MinimapGrid& grid, const Areas& areas, std::size_t cell) {
  std::vector<int> found;
  for (int y = -ExitReach; y <= ExitReach; ++y) {
    const int reach = ExitReach - std::abs(y);
    for (int x = -reach; x <= reach; ++x) {
      if (const auto near = cellBeside(grid, cell, x, y)) {
        found.push_back(areas.of[*near]);
      }
    }
  }
  return found;
}

// The smallest block of cells, as [first, last), that holds every open one.
struct Block {
  int firstColumn = 0;
  int firstRow = 0;
  int lastColumn = 0;
  int lastRow = 0;
};

std::optional<Block> openBlock(const MinimapGrid& grid) {
  Block block{.firstColumn = grid.columns, .firstRow = grid.rows};
  for (std::size_t cell = 0; cell < grid.cells.size(); ++cell) {
    if (grid.cells[cell] != MinimapCell::Blocked) {
      const int column = static_cast<int>(cell % static_cast<std::size_t>(grid.columns));
      const int row = static_cast<int>(cell / static_cast<std::size_t>(grid.columns));
      block.firstColumn = std::min(block.firstColumn, column);
      block.lastColumn = std::max(block.lastColumn, column + 1);
      block.firstRow = std::min(block.firstRow, row);
      block.lastRow = std::max(block.lastRow, row + 1);
    }
  }
  return block.lastColumn == 0 ? std::nullopt : std::optional{block};
}

void fillPosts(MinimapGrid& grid) {
  const Areas holes = areasOf(grid, MinimapCell::Blocked);
  for (std::size_t index = 0; index < grid.cells.size(); ++index) {
    if (holes.of[index] != 0 &&
        holes.sizes[static_cast<std::size_t>(holes.of[index])] <= PostCells) {
      grid.cells[index] = MinimapCell::Walkable;
    }
  }
}

// Where the disc's centre goes along one side of the ground, in cells.
std::pair<float, float> centresOf(int first, int last, bool still) {
  const auto from = static_cast<float>(first);
  const auto to = static_cast<float>(last);
  if (still || to - from < 2.0F * FollowInset) {
    return {(from + to) / 2.0F, (from + to) / 2.0F};
  }
  return {from + FollowInset, to - FollowInset};
}

} // namespace

float MinimapStage::centreX(float playerX) const {
  return std::clamp(playerX, minX, maxX);
}

float MinimapStage::centreZ(float playerZ) const {
  return std::clamp(playerZ, minZ, maxZ);
}

MinimapGrid minimapGroundOf(MinimapGrid grid) {
  if (!wellFormed(grid)) {
    return grid;
  }
  const Areas floors = areasOf(grid, MinimapCell::Walkable);
  const Areas exits = areasOf(grid, MinimapCell::Exit);
  if (floors.sizes.size() == 1) {
    return grid;
  }
  const int largest = *std::ranges::max_element(floors.sizes);
  std::vector<bool> keepFloor(floors.sizes.size(), false);
  for (std::size_t area = 1; area < floors.sizes.size(); ++area) {
    keepFloor[area] =
        static_cast<float>(floors.sizes[area]) >= ScrapShare * static_cast<float>(largest);
  }
  std::vector<bool> keepExit(exits.sizes.size(), false);
  for (std::size_t cell = 0; cell < grid.cells.size(); ++cell) {
    if (exits.of[cell] == 0) {
      continue;
    }
    for (const int floor : areasBy(grid, floors, cell)) {
      keepFloor[static_cast<std::size_t>(floor)] = true;
      keepExit[static_cast<std::size_t>(exits.of[cell])] =
          keepExit[static_cast<std::size_t>(exits.of[cell])] || floor != 0;
    }
  }
  for (std::size_t index = 0; index < grid.cells.size(); ++index) {
    const auto floor = static_cast<std::size_t>(floors.of[index]);
    const auto exit = static_cast<std::size_t>(exits.of[index]);
    if ((floor != 0 && !keepFloor[floor]) || (exit != 0 && !keepExit[exit])) {
      grid.cells[index] = MinimapCell::Blocked;
    }
  }
  if (const auto stage = minimapStageOf(grid); stage && !stage->still) {
    fillPosts(grid);
  }
  return grid;
}

std::optional<MinimapStage> minimapStageOf(const MinimapGrid& grid) {
  if (!wellFormed(grid)) {
    return std::nullopt;
  }
  const std::optional<Block> open = openBlock(grid);
  if (!open) {
    return std::nullopt;
  }
  const float reach = std::hypot(static_cast<float>(open->lastColumn - open->firstColumn),
                                 static_cast<float>(open->lastRow - open->firstRow)) /
                          2.0F +
                      StillMargin;
  const bool still = reach <= StillRadius;
  const float radius = still ? std::max(reach, ClosestRadius) : FollowRadius;
  const auto [left, right] = centresOf(open->firstColumn, open->lastColumn, still);
  const auto [top, bottom] = centresOf(open->firstRow, open->lastRow, still);
  const int firstColumn = static_cast<int>(std::floor(left - radius));
  const int firstRow = static_cast<int>(std::floor(top - radius));
  const auto worldX = [&](float column) { return grid.originX + (column * grid.cellSize); };
  const auto worldZ = [&](float row) { return grid.originZ + (row * grid.cellSize); };
  return MinimapStage{
      .layout = {.firstColumn = firstColumn,
                 .firstRow = firstRow,
                 .columns = static_cast<int>(std::ceil(right + radius)) - firstColumn,
                 .rows = static_cast<int>(std::ceil(bottom + radius)) - firstRow,
                 .pixelsPerCell = 1,
                 .cellSize = grid.cellSize,
                 .originX = grid.originX,
                 .originZ = grid.originZ},
      .viewRadius = radius * grid.cellSize,
      .still = still,
      .minX = worldX(left),
      .maxX = worldX(right),
      .minZ = worldZ(top),
      .maxZ = worldZ(bottom)};
}

} // namespace dwe::ui
