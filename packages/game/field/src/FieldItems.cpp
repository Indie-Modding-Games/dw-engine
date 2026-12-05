#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <FieldItems.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <utility>

namespace dwe::game::field {

namespace {

// The first free slot of a list that may hold `limit`, growing it up to the limit.
template <typename T>
std::optional<std::size_t> freeSlot(std::vector<std::optional<T>>& slots, std::int32_t limit) {
  const auto found =
      std::ranges::find_if(slots, [](const std::optional<T>& slot) { return !slot.has_value(); });
  if (found != slots.end()) {
    return static_cast<std::size_t>(found - slots.begin());
  }
  if (std::cmp_greater_equal(slots.size(), std::max(limit, 0))) {
    return std::nullopt;
  }
  slots.emplace_back();
  return slots.size() - 1;
}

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

bool FieldItems::place(GroundItem item) {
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

bool FieldItems::spawn(assets::ItemHandle item, assets::CollisionCell cell, float height) {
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

bool FieldItems::drop(assets::ItemHandle item, glm::vec3 position,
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

bool FieldItems::spawnChest(const Chest& chest) {
  const std::optional<std::size_t> slot = freeSlot(chests_, rules_.chestSlots);
  if (!slot) {
    core::logDebug("[port:field_items] spawnChest (map_object.c:841): the {} chest slots are full",
                   rules_.chestSlots);
    return false;
  }
  core::logDebug("[port:field_items] spawnChest (map_object.c:841): slot {} trigger {} taken {}",
                 *slot, chest.trigger, chest.taken);
  chests_[*slot] = chest;
  // spawnChest: a chest whose trigger is set shows its drawer out.
  chests_[*slot]->tray = chest.taken ? ChestTrayOut : 0;
  return true;
}

bool FieldItems::inReach(assets::CollisionCell player, assets::CollisionCell item) const {
  return std::abs(player.column - item.column) <= rules_.reachCells &&
         std::abs(player.row - item.row) <= rules_.reachCells;
}

std::optional<std::size_t> FieldItems::offerPickup(assets::CollisionCell cell) {
  const auto found = std::ranges::find_if(ground_, [&](const std::optional<GroundItem>& item) {
    return item && inReach(cell, item->cell);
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

std::optional<std::size_t> FieldItems::chestInReach(assets::CollisionCell cell) const {
  for (std::size_t slot = 0; slot < chests_.size(); ++slot) {
    if (const std::optional<Chest>& chest = chests_[slot];
        chest && inReach(cell, chestReachCell(*chest))) {
      return slot;
    }
  }
  return std::nullopt;
}

void FieldItems::remove(std::size_t slot) {
  if (slot < ground_.size()) {
    core::logDebug("[port:field_items] deleteDroppedItem (item.c:2458): slot {}", slot);
    ground_[slot].reset();
  }
}

glm::vec3 chestPlace(const Chest& chest) {
  // spawnChest: location = (column * 100 - 4950, 0, 4950 - row * 100), the cell's centre, which in
  // world space is (column - 50) * 100 + 50 on both axes (assets::collisionCellAt).
  const assets::CollisionCell cell = assets::collisionCellAt(chest.position);
  constexpr float Cell = 100.0F;
  constexpr std::int32_t Middle = 50;
  return {static_cast<float>(cell.column - Middle) * Cell + Cell / 2.0F, 0.0F,
          static_cast<float>(cell.row - Middle) * Cell + Cell / 2.0F};
}

assets::CollisionCell chestReachCell(const Chest& chest) {
  // spawnChest: tileY += 4 for 0, -= 4 for 0x800; tileX -= 4 for 0x400, += 4 for 0xc00. The
  // original's rows and the world's are numbered alike (assets::collisionCellAt).
  constexpr std::int32_t Ahead = 4;
  constexpr std::int32_t Quarter = core::OriginalAnglePerTurn / 4;
  assets::CollisionCell cell = assets::collisionCellAt(chest.position);
  switch (chest.rotation) {
  case 0:
    cell.row += Ahead;
    break;
  case 2 * Quarter:
    cell.row -= Ahead;
    break;
  case Quarter:
    cell.column -= Ahead;
    break;
  case 3 * Quarter:
    cell.column += Ahead;
    break;
  default:
    break;
  }
  return cell;
}

bool FieldItems::slideTrayOut(std::size_t chest) {
  if (chest >= chests_.size() || !chests_[chest]) {
    return true;
  }
  // map_object.c: tickOpenChestTray: vz -= 20, done (at -160) once past -159.
  std::int32_t& tray = chests_[chest]->tray;
  tray -= ChestTrayStep;
  if (tray <= ChestTrayOut) {
    tray = ChestTrayOut;
    return true;
  }
  return false;
}

bool FieldItems::slideTrayIn(std::size_t chest) {
  if (chest >= chests_.size() || !chests_[chest]) {
    return true;
  }
  // map_object.c: tickCloseChestTray: vz += 20, done (at 0) once it reaches 0.
  std::int32_t& tray = chests_[chest]->tray;
  tray += ChestTrayStep;
  if (tray >= 0) {
    tray = 0;
    return true;
  }
  return false;
}

void FieldItems::markTaken(std::size_t chest) {
  if (chest >= chests_.size()) {
    return;
  }
  if (std::optional<Chest>& placed = chests_[chest]) {
    core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1565): chest {} taken", chest);
    placed->taken = true;
  }
}

bool FieldItems::takenElsewhere(std::size_t chest) {
  if (chest >= chests_.size() || !chests_[chest] || chests_[chest]->taken) {
    return false;
  }
  chests_[chest]->taken = true;
  chests_[chest]->tray = ChestTrayOut;
  return true;
}

void FieldItems::replaceGround(std::span<const std::optional<GroundItem>> ground) {
  const auto room = static_cast<std::size_t>(std::max(rules_.groundSlots, 0));
  const auto slots = std::min(ground.size(), room);
  ground_.resize(std::min(std::max(ground_.size(), slots), room));
  std::ranges::fill(ground_, std::nullopt);
  std::ranges::copy(ground.first(slots), ground_.begin());
}

std::optional<GroundItem> FieldItems::groundAt(std::size_t slot) const {
  return slot < ground_.size() ? ground_[slot] : std::nullopt;
}

std::optional<Chest> FieldItems::chestAt(std::size_t chest) const {
  return chest < chests_.size() ? chests_[chest] : std::nullopt;
}

void FieldItems::enterMap(std::string_view mapId) {
  if (mapId != mapId_) {
    mapId_ = mapId;
    clear();
  }
}

bool FieldItems::loadMap(std::string_view mapId, std::uint32_t load) {
  if (mapId == mapId_ && load == load_) {
    return false;
  }
  mapId_ = mapId;
  load_ = load;
  clear();
  return true;
}

void FieldItems::clear() {
  // map_object.c: emptyChests (unloadMapParts, as the map goes) and clearChests (a new game, the
  // ice sanctuary's crystals): every chest slot free again. The taken flag they leave behind is
  // never read: spawnChest sets it again from the chest's trigger.
  core::logDebug("[port:field_items] changeMap (map.c:5335): ground and chests cleared");
  ground_.clear();
  chests_.clear();
  offered_ = false;
}

} // namespace dwe::game::field
