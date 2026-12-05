#include <CoreLog.hpp>
#include <GroundItems.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>

#include "items/ItemSlots.hpp"

namespace dwe::game::field {

namespace {

// A cell and the eight around it.
constexpr std::array<glm::ivec2, 9> NeighbourOffsets{
    {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {0, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}};

std::int32_t stepToward(std::int32_t from, std::int32_t to) {
  return (from < to ? 1 : 0) - (from > to ? 1 : 0);
}

// The open cell of the square ring around own closest by distance.
std::optional<assets::CollisionCell>
nearestOpenOnRing(const assets::MapCollision& collision, assets::CollisionCell own,
                  std::int32_t ring, const std::function<float(assets::CollisionCell)>& distance) {
  std::optional<assets::CollisionCell> nearest;
  for (std::int32_t row = own.row - ring; row <= own.row + ring; ++row) {
    for (std::int32_t column = own.column - ring; column <= own.column + ring; ++column) {
      const assets::CollisionCell cell{.column = column, .row = row};
      const bool onRing = std::abs(row - own.row) == ring || std::abs(column - own.column) == ring;
      if (onRing && !collision.isBlocked(cell) &&
          (!nearest || distance(cell) < distance(*nearest))) {
        nearest = cell;
      }
    }
  }
  return nearest;
}

} // namespace

bool GroundItems::place(GroundItem item) {
  const std::optional<std::size_t> slot = freeSlot(ground_, rules_.groundSlots);
  if (!slot) {
    core::logDebug("[port:field_items] spawnItem (item.c:2437): the ground's {} slots are full",
                   rules_.groundSlots);
    return false;
  }
  core::logDebug("[port:field_items] spawnItem (item.c:2437): slot {} cell ({}, {})", *slot,
                 item.cell.column, item.cell.row);
  ground_[*slot] = item;
  return true;
}

bool GroundItems::spawn(assets::ItemHandle item, assets::CollisionCell cell, float height) {
  glm::vec3 position = assets::collisionCellCenter(cell);
  position.y = height;
  return place({.item = item, .cell = cell, .position = position});
}

bool dropRoom(const assets::MapCollision& collision, assets::CollisionCell cell) {
  return !collision.isBlocked({.column = cell.column - 1, .row = cell.row}) &&
         !collision.isBlocked(cell) &&
         !collision.isBlocked({.column = cell.column + 1, .row = cell.row});
}

std::optional<assets::CollisionCell> dropCell(const assets::MapCollision& collision,
                                              glm::vec3 position,
                                              std::optional<assets::CollisionCell> player) {
  const assets::CollisionCell own = assets::collisionCellAt(position);
  if (player) {
    const auto roomNear = [&](glm::ivec2 by) {
      return dropRoom(collision, {.column = own.column + by.x, .row = own.row + by.y});
    };
    const bool reachable =
        !collision.isBlocked(own) && std::ranges::any_of(NeighbourOffsets, roomNear);
    if (reachable) {
      return own;
    }
    assets::CollisionCell cell = own;
    while (cell != *player && !dropRoom(collision, cell)) {
      cell.column += stepToward(cell.column, player->column);
      cell.row += stepToward(cell.row, player->row);
    }
    return cell;
  }
  if (!collision.isBlocked(own)) {
    return own;
  }
  const auto distance = [&](assets::CollisionCell cell) {
    const glm::vec3 centre = assets::collisionCellCenter(cell);
    const float x = centre.x - position.x;
    const float z = centre.z - position.z;
    return (x * x) + (z * z);
  };
  for (std::int32_t ring = 1; ring <= DropSearchCells; ++ring) {
    if (const auto nearest = nearestOpenOnRing(collision, own, ring, distance)) {
      return nearest;
    }
  }
  return std::nullopt;
}

bool GroundItems::drop(assets::ItemHandle item, glm::vec3 position,
                       const assets::MapCollision& collision,
                       std::optional<assets::CollisionCell> player) {
  // spawnDroppedItems lays the item on the ground (y 0) where the enemy stood.
  position.y = 0.0F;
  const assets::CollisionCell own = assets::collisionCellAt(position);
  const std::optional<assets::CollisionCell> cell = dropCell(collision, position, player);
  if (cell && *cell != own) {
    core::logDebug(
        "[port:field_items] spawnDroppedItems (item.c:2403): ({}, {}) is a blocked cell; "
        "the item lies on the free cell ({}, {})",
        own.column, own.row, cell->column, cell->row);
    position = assets::collisionCellCenter(*cell);
    position.y = 0.0F;
  }
  return place({.item = item, .cell = cell.value_or(own), .position = position});
}

std::optional<std::size_t> GroundItems::offerPickup(assets::CollisionCell cell) {
  const auto found = std::ranges::find_if(ground_, [&](const std::optional<GroundItem>& item) {
    return item && inReach(rules_.reachCells, cell, item->cell);
  });
  if (found == ground_.end()) {
    offered_ = false;
    return std::nullopt;
  }
  if (std::exchange(offered_, true)) {
    return std::nullopt;
  }
  const auto slot = static_cast<std::size_t>(found - ground_.begin());
  core::logDebug("[port:field_items] checkItemPickup (tamer.c:618): slot {} in reach", slot);
  return slot;
}

void GroundItems::remove(std::size_t slot) {
  if (slot < ground_.size()) {
    core::logDebug("[port:field_items] deleteDroppedItem (item.c:2458): slot {}", slot);
    ground_[slot].reset();
  }
}

void GroundItems::replace(std::span<const std::optional<GroundItem>> ground) {
  const auto room = static_cast<std::size_t>(std::max(rules_.groundSlots, 0));
  const auto slots = std::min(ground.size(), room);
  ground_.resize(std::min(std::max(ground_.size(), slots), room));
  std::ranges::fill(ground_, std::nullopt);
  std::ranges::copy(ground.first(slots), ground_.begin());
}

std::optional<GroundItem> GroundItems::at(std::size_t slot) const {
  return slot < ground_.size() ? ground_[slot] : std::nullopt;
}

void GroundItems::clear() {
  ground_.clear();
  offered_ = false;
}

} // namespace dwe::game::field
