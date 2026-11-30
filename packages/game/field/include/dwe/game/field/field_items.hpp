#pragma once

#include <dwe/assets/item_table.hpp>
#include <dwe/assets/map_document.hpp>

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The items lying on the field's ground and the map's chests (item.c: spawnItem,
// spawnDroppedItems, pickupItem; map_object.c: spawnChest; tamer.c: checkItemPickup,
// checkChestCollision). They belong to the map the player is on: a map change clears them
// (map.c: changeMap, map_object.c: unloadMapParts), and the map's scripts spawn them again.
namespace dwe::game::field {

struct FieldItemRules {
  // How many items the ground and the chests hold at once; a spawn past them is lost.
  std::int32_t groundSlots = 0;
  std::int32_t chestSlots = 0;
  // An item or a chest is in reach of the player within this many cells, on each axis.
  std::int32_t reachCells = 0;
};

struct GroundItem {
  assets::ItemHandle item;
  assets::CollisionCell cell;
  glm::vec3 position{};
};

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

// The cell a dropped item at `position` lies on: its own when free; else the free cell nearest to
// it, ring by ring around it (the nearest centre within a ring); nothing when no free cell lies
// within DropSearchCells. Given the player's cell, an original bug is fixed (battle moves skip the
// map's collision, so a beaten enemy can stand inside a wall, its drop out of reach): a drop on a
// blocked cell, or with no cell to stand on within one of it, moves cell by cell toward the
// player to the first one with room to stand (dropRoom), at worst the player's own.
inline constexpr std::int32_t DropSearchCells = 8;
[[nodiscard]] std::optional<assets::CollisionCell>
dropCell(const assets::MapCollision& collision, glm::vec3 position,
         std::optional<assets::CollisionCell> player = std::nullopt);

// Whether the player has room to stand on a cell: it and the cells to its left and right are free
// (the body is two cells wide and one deep).
[[nodiscard]] bool dropRoom(const assets::MapCollision& collision, assets::CollisionCell cell);

// The cell a chest is opened from (map_object.c: spawnChest): four cells in front of its own, by
// its rotation (0: four rows on, 0x800: four rows back, 0x400: four columns back, 0xc00: four
// columns on; any other rotation, its own cell). Its own cell and the ones around it are closed
// (setImpassableSquare), so the player reaches it only from the front.
[[nodiscard]] assets::CollisionCell chestReachCell(const Chest& chest);

class FieldItems {
public:
  explicit FieldItems(FieldItemRules rules) : rules_{rules} {}

  [[nodiscard]] const FieldItemRules& rules() const { return rules_; }
  void setRules(FieldItemRules rules) { rules_ = rules; }

  // An item a script lays on a cell (spawnItem), at the player's height; false when the ground is
  // full.
  bool spawn(assets::ItemHandle item, assets::CollisionCell cell, float height);

  // An item dropped at a place, as a beaten enemy's (spawnDroppedItems); false when the ground is
  // full. The original lays it where the enemy stood, which its battle collision keeps on a free
  // cell; a place on a blocked cell of `collision` (a wall) moves to the centre of the nearest free
  // cell (dropCell), so the item never lies out of reach.
  bool drop(assets::ItemHandle item, glm::vec3 position, const assets::MapCollision& collision,
            std::optional<assets::CollisionCell> player = std::nullopt);

  // A chest a script places (spawnChest); false when there is no room for it.
  bool spawnChest(const Chest& chest);

  // The ground items, by slot; an empty slot holds nothing.
  [[nodiscard]] std::span<const std::optional<GroundItem>> ground() const { return ground_; }
  [[nodiscard]] std::span<const std::optional<Chest>> chests() const { return chests_; }
  // The item in a ground slot and the chest in a chest slot; none for a slot past the list (a map
  // load emptied it while a notice held the slot).
  [[nodiscard]] std::optional<GroundItem> groundAt(std::size_t slot) const;
  [[nodiscard]] std::optional<Chest> chestAt(std::size_t chest) const;

  // The item the player picks up standing on `cell` (checkItemPickup): the first in reach, once;
  // it is offered again only after the player stood out of reach of every item.
  [[nodiscard]] std::optional<std::size_t> offerPickup(assets::CollisionCell cell);

  // The chest in reach of the player standing on `cell` (checkChestCollision): within reachCells of
  // its chestReachCell.
  [[nodiscard]] std::optional<std::size_t> chestInReach(assets::CollisionCell cell) const;

  // Takes an item off the ground (deleteDroppedItem).
  void remove(std::size_t slot);

  // Marks a chest taken.
  void markTaken(std::size_t chest);
  // A chest another co-op player took (its trigger came set from the session, #357): taken, with
  // its drawer out at once, as spawnChest shows a taken chest. False when it was taken already.
  bool takenElsewhere(std::size_t chest);

  // The ground as the co-op host has it on this map (#357): exactly these items in these slots
  // (slots past the ground's room are dropped), and nothing of this game's own. The ground keeps
  // its length, so a slot a notice holds stays a slot after the host's list lost its item.
  void replaceGround(std::span<const std::optional<GroundItem>> ground);

  // One original frame of a chest's drawer sliding out (map_object.c: tickOpenChestTray) or back in
  // (tickCloseChestTray); true once it is all the way out or in. A slot without a chest is done.
  bool slideTrayOut(std::size_t chest);
  bool slideTrayIn(std::size_t chest);

  // The map the items belong to: on another map, nothing stays (map.c: changeMap clears them).
  // Who spawns or looks for an item names the map first.
  void enterMap(std::string_view mapId);
  // A map load, numbered by its loader: map.c: changeMap runs clearDroppedItems on every load, the
  // map the player is on included (a script's warp back onto it, script_interp.c: warp_to), before
  // the map's head script spawns its items again. Nothing of an earlier load stays. Whether this
  // is a new load (the first call for it).
  bool loadMap(std::string_view mapId, std::uint32_t load);

  // Nothing stays (item.c: initializeDroppedItems frees the 11 dropped-item slots when the game
  // starts; a new FieldItems starts empty as well).
  void clear();

private:
  [[nodiscard]] bool inReach(assets::CollisionCell player, assets::CollisionCell item) const;
  bool place(GroundItem item);

  FieldItemRules rules_;
  std::vector<std::optional<GroundItem>> ground_;
  std::vector<std::optional<Chest>> chests_;
  std::string mapId_;
  std::optional<std::uint32_t> load_;
  // tamer.c: HAS_PICKED_UP_ITEM.
  bool offered_ = false;
};

} // namespace dwe::game::field
