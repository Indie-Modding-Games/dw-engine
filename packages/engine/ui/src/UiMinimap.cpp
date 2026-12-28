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
