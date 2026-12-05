#pragma once

#include <FieldItemRules.hpp>
#include <ItemTable.hpp>
#include <MapDocument.hpp>

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

// The chest's drawer (map_object.c: trayLocation.vz, the second object of ETCNA/TAKA.TMD, linked
// to the chest): how far out along the chest's own -z it is, in the original's units. It is shut
// at 0 and all the way out at ChestTrayOut, and slides ChestTrayStep an original frame.
inline constexpr std::int32_t ChestTrayOut = -160;
inline constexpr std::int32_t ChestTrayStep = 20;

struct Chest {
  assets::ItemHandle item;
  glm::vec3 position{};
  // The original's Y rotation, 4096 a turn.
  std::int32_t rotation = 0;
  // The story trigger that marks it taken.
  std::int32_t trigger = 0;
  bool taken = false;
  // The drawer, from 0 (shut) to ChestTrayOut; spawnChest leaves a taken chest's drawer out.
  std::int32_t tray = 0;
};

// Where a chest stands (map_object.c: spawnChest): the centre of the cell under its position, on
// the ground (y 0), whatever point the script gave.
[[nodiscard]] glm::vec3 chestPlace(const Chest& chest);

// The cell a chest is opened from (map_object.c: spawnChest): four cells in front of its own, by
// its rotation (0: four rows on, 0x800: four rows back, 0x400: four columns back, 0xc00: four
// columns on; any other rotation, its own cell). Its own cell and the ones around it are closed
// (setImpassableSquare), so the player reaches it only from the front.
[[nodiscard]] assets::CollisionCell chestReachCell(const Chest& chest);

// The chests a map's scripts placed.
class FieldChests {
public:
  explicit FieldChests(FieldItemRules rules) : rules_{rules} {}
  void setRules(FieldItemRules rules) { rules_ = rules; }

  // A chest a script places (spawnChest); false when there is no room for it.
  bool spawn(const Chest& chest);

  [[nodiscard]] std::span<const std::optional<Chest>> slots() const { return chests_; }
  // The chest in a slot; none for a slot past the list.
  [[nodiscard]] std::optional<Chest> at(std::size_t chest) const;

  // The chest in reach of the player standing on `cell` (checkChestCollision): within reachCells of
  // its chestReachCell.
  [[nodiscard]] std::optional<std::size_t> inReach(assets::CollisionCell cell) const;

  // Marks a chest taken.
  void markTaken(std::size_t chest);
  // A chest another co-op player took (its trigger came set from the session, #357): taken, with
  // its drawer out at once, as spawnChest shows a taken chest. False when it was taken already.
  bool takenElsewhere(std::size_t chest);

  // One original frame of a chest's drawer sliding out (map_object.c: tickOpenChestTray) or back in
  // (tickCloseChestTray); true once it is all the way out or in. A slot without a chest is done.
  bool slideTrayOut(std::size_t chest);
  bool slideTrayIn(std::size_t chest);

  void clear() { chests_.clear(); }

private:
  FieldItemRules rules_;
  std::vector<std::optional<Chest>> chests_;
};

} // namespace dwe::game::field
