#include <CoreCollisionTriggers.hpp>
#include <MapDocument.hpp>
#include <UiMinimap.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <utility>

#include "minimap/MinimapPixels.hpp"

namespace dwe::ui {
namespace {

// Collision triggers 110 to 119 take the player through warps 0 to 9 (tamer.c:
// checkMapInteraction). The minimap shows the original's exits, whatever field/triggers says.
using core::collision::FirstWarpTrigger;
constexpr std::int32_t WarpCount = core::collision::WarpTriggerCount;

MinimapCell minimapCellOf(const assets::MapDocument& map, assets::CollisionCell cell,
                          std::span<const std::int32_t> stepExits) {
  switch (map.collision.kind(cell)) {
  case assets::CollisionKind::Blocked:
    return MinimapCell::Blocked;
  case assets::CollisionKind::Free:
    return MinimapCell::Walkable;
  case assets::CollisionKind::Trigger:
    break;
  }
  const auto trigger = static_cast<std::int32_t>(map.collision.value(cell));
  if (std::ranges::contains(stepExits, trigger)) {
    return MinimapCell::Exit;
  }
  const std::int32_t exit = trigger - FirstWarpTrigger;
  if (exit < 0 || exit >= WarpCount) {
    return MinimapCell::Walkable;
  }
  const assets::MapWarp* warp = map.warp(exit);
  return warp != nullptr && warp->targetMapId.has_value() ? MinimapCell::Exit
                                                          : MinimapCell::Walkable;
}

// The cell of the grid at (column, row); blocked outside the grid.
MinimapCell cellAt(const MinimapGrid& grid, int column, int row) {
  if (column < 0 || row < 0 || column >= grid.columns || row >= grid.rows) {
    return MinimapCell::Blocked;
  }
  return grid.cells[(static_cast<std::size_t>(row) * static_cast<std::size_t>(grid.columns)) +
                    static_cast<std::size_t>(column)];
}

// The smallest block of cells that holds every cell that is not blocked.
struct CellBounds {
  int minColumn = 0;
  int minRow = 0;
  int maxColumn = -1;
  int maxRow = -1;
};

std::optional<CellBounds> openCells(const MinimapGrid& grid) {
  CellBounds bounds{.minColumn = grid.columns, .minRow = grid.rows};
  for (int row = 0; row < grid.rows; ++row) {
    for (int column = 0; column < grid.columns; ++column) {
      if (cellAt(grid, column, row) != MinimapCell::Blocked) {
        bounds.minColumn = std::min(bounds.minColumn, column);
        bounds.maxColumn = std::max(bounds.maxColumn, column);
        bounds.minRow = std::min(bounds.minRow, row);
        bounds.maxRow = std::max(bounds.maxRow, row);
      }
    }
  }
  return bounds.maxColumn < 0 ? std::nullopt : std::optional{bounds};
}

// A cell of the image, from the top-left one.
struct ImageCell {
  int column = 0;
  int row = 0;
};

// Draws a cell of the minimap's image: a walkable cell or an exit fills its square, and the edge
// is drawn inside a walkable cell, on each side that touches a blocked one.
void drawCell(assets::Image& image, const MinimapGrid& grid, const MinimapStyle& style,
              const MinimapLayout& layout, ImageCell at) {
  const int gridColumn = layout.firstColumn + at.column;
  const int gridRow = layout.firstRow + at.row;
  const MinimapCell cell = cellAt(grid, gridColumn, gridRow);
  if (cell == MinimapCell::Blocked) {
    return;
  }
  const std::uint32_t fill = cell == MinimapCell::Exit ? style.exit : style.walkable;
  const bool wallLeft = cellAt(grid, gridColumn - 1, gridRow) == MinimapCell::Blocked;
  const bool wallRight = cellAt(grid, gridColumn + 1, gridRow) == MinimapCell::Blocked;
  const bool wallUp = cellAt(grid, gridColumn, gridRow - 1) == MinimapCell::Blocked;
  const bool wallDown = cellAt(grid, gridColumn, gridRow + 1) == MinimapCell::Blocked;
  const int pixels = layout.pixelsPerCell;
  for (int y = 0; y < pixels; ++y) {
    for (int x = 0; x < pixels; ++x) {
      const bool onEdge = (wallLeft && x == 0) || (wallRight && x == pixels - 1) ||
                          (wallUp && y == 0) || (wallDown && y == pixels - 1);
      putPixel(image, static_cast<std::uint32_t>((at.column * pixels) + x),
               static_cast<std::uint32_t>((at.row * pixels) + y),
               onEdge && cell != MinimapCell::Exit ? style.edge : fill);
    }
  }
}

} // namespace

MinimapGrid minimapGridOf(const assets::MapDocument& map, std::span<const std::int32_t> stepExits) {
  constexpr int Size = assets::MapCollision::Size;
  const glm::vec3 origin = assets::collisionCellMin(assets::CollisionCell{.column = 0, .row = 0});
  MinimapGrid grid{
      .columns = Size,
      .rows = Size,
      .cells = {},
      .cellSize = assets::CollisionCellSize,
      .originX = origin.x,
      .originZ = origin.z,
  };
  grid.cells.reserve(static_cast<std::size_t>(Size) * Size);
  for (int row = 0; row < Size; ++row) {
    for (int column = 0; column < Size; ++column) {
      grid.cells.push_back(
          minimapCellOf(map, assets::CollisionCell{.column = column, .row = row}, stepExits));
    }
  }
  return grid;
}

std::optional<MinimapImage> buildMinimap(const MinimapGrid& grid, const MinimapStyle& style) {
  if (grid.columns <= 0 || grid.rows <= 0 ||
      grid.cells.size() !=
          static_cast<std::size_t>(grid.columns) * static_cast<std::size_t>(grid.rows)) {
    return std::nullopt;
  }
  const std::optional<CellBounds> open = openCells(grid);
  if (!open) {
    return std::nullopt;
  }
  const int pixels = std::max(style.pixelsPerCell, 1);
  MinimapLayout layout{
      .firstColumn = open->minColumn - style.margin,
      .firstRow = open->minRow - style.margin,
      .columns = open->maxColumn - open->minColumn + 1 + (2 * style.margin),
      .rows = open->maxRow - open->minRow + 1 + (2 * style.margin),
      .pixelsPerCell = pixels,
      .cellSize = grid.cellSize,
      .originX = grid.originX,
      .originZ = grid.originZ,
  };
  assets::Image image{
      .width = static_cast<std::uint32_t>(layout.columns * pixels),
      .height = static_cast<std::uint32_t>(layout.rows * pixels),
      .pixels = {},
  };
  image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4);
  for (int row = 0; row < layout.rows; ++row) {
    for (int column = 0; column < layout.columns; ++column) {
      drawCell(image, grid, style, layout, {.column = column, .row = row});
    }
  }
  return MinimapImage{.image = std::move(image), .layout = layout};
}

MinimapPoint locateOnMinimap(const MinimapLayout& layout, float worldX, float worldZ) {
  if (layout.columns <= 0 || layout.rows <= 0 || layout.cellSize <= 0.0F) {
    return {.u = 0.0F, .v = 0.0F};
  }
  const float column =
      ((worldX - layout.originX) / layout.cellSize) - static_cast<float>(layout.firstColumn);
  const float row =
      ((worldZ - layout.originZ) / layout.cellSize) - static_cast<float>(layout.firstRow);
  return {.u = column / static_cast<float>(layout.columns),
          .v = row / static_cast<float>(layout.rows)};
}

float minimapViewRadius(const MinimapLayout& layout) {
  const float side = static_cast<float>(std::max(layout.columns, layout.rows)) * layout.cellSize;
  return std::clamp(side / 2.0F, MinimapMinViewRadius, MinimapMaxViewRadius);
}

MinimapDiscView minimapDiscView(const MinimapLayout& layout, float centreX, float centreZ,
                                float viewRadius) {
  if (layout.columns <= 0 || layout.rows <= 0 || layout.cellSize <= 0.0F) {
    return {};
  }
  const float radiusCells = viewRadius / layout.cellSize;
  return {.centre = locateOnMinimap(layout, centreX, centreZ),
          .radiusU = radiusCells / static_cast<float>(layout.columns),
          .radiusV = radiusCells / static_cast<float>(layout.rows)};
}

MinimapDiscPoint locateOnDisc(float centreX, float centreZ, float viewRadius, float worldX,
                              float worldZ, float rim) {
  if (viewRadius <= 0.0F) {
    return {};
  }
  // North-up: world +X is right and +Z is down on the disc.
  const float x = (worldX - centreX) / viewRadius;
  const float y = (worldZ - centreZ) / viewRadius;
  const float distance = std::hypot(x, y);
  if (distance <= rim) {
    return {.x = x, .y = y, .pinned = false};
  }
  return {.x = x * rim / distance, .y = y * rim / distance, .pinned = true};
}

float minimapHeading(float directionX, float directionZ) {
  // The image has +X to the right and +Z down, so up on the image is -Z.
  constexpr float DegreesPerRadian = 180.0F / std::numbers::pi_v<float>;
  return std::atan2(directionX, -directionZ) * DegreesPerRadian;
}

} // namespace dwe::ui
