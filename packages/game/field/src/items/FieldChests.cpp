#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <FieldChests.hpp>

#include "items/ItemSlots.hpp"

namespace dwe::game::field {

bool FieldChests::spawn(const Chest& chest) {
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

std::optional<std::size_t> FieldChests::inReach(assets::CollisionCell cell) const {
  for (std::size_t slot = 0; slot < chests_.size(); ++slot) {
    if (const std::optional<Chest>& chest = chests_[slot];
        chest && field::inReach(rules_.reachCells, cell, chestReachCell(*chest))) {
      return slot;
    }
  }
  return std::nullopt;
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

bool FieldChests::slideTrayOut(std::size_t chest) {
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

bool FieldChests::slideTrayIn(std::size_t chest) {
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

void FieldChests::markTaken(std::size_t chest) {
  if (chest >= chests_.size()) {
    return;
  }
  if (std::optional<Chest>& placed = chests_[chest]) {
    core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1565): chest {} taken", chest);
    placed->taken = true;
  }
}

bool FieldChests::takenElsewhere(std::size_t chest) {
  if (chest >= chests_.size() || !chests_[chest] || chests_[chest]->taken) {
    return false;
  }
  chests_[chest]->taken = true;
  chests_[chest]->tray = ChestTrayOut;
  return true;
}

std::optional<Chest> FieldChests::at(std::size_t chest) const {
  return chest < chests_.size() ? chests_[chest] : std::nullopt;
}

} // namespace dwe::game::field
