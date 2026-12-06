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

struct GroundItem {
  assets::ItemHandle item;
  assets::CollisionCell cell;
  glm::vec3 position{};
};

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

// The items lying on the ground of the map the player is on.
class GroundItems {
public:
  explicit GroundItems(FieldItemRules rules) : rules_{rules} {}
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

  // The ground items, by slot; an empty slot holds nothing.
  [[nodiscard]] std::span<const std::optional<GroundItem>> slots() const { return ground_; }
  // The item in a slot; none for a slot past the list (a map load emptied it while a notice held
  // the slot).
  [[nodiscard]] std::optional<GroundItem> at(std::size_t slot) const;

  // The item the player picks up standing on `cell` (checkItemPickup): the first in reach, once;
  // it is offered again only after the player stood out of reach of every item.
  [[nodiscard]] std::optional<std::size_t> offerPickup(assets::CollisionCell cell);

  // Takes an item off the ground (deleteDroppedItem).
  void remove(std::size_t slot);

  // The ground as the co-op host has it on this map (#357): exactly these items in these slots
  // (slots past the ground's room are dropped), and nothing of this game's own. The ground keeps
  // its length, so a slot a notice holds stays a slot after the host's list lost its item.
  void replace(std::span<const std::optional<GroundItem>> ground);

  void clear();

private:
  bool place(GroundItem item);

  FieldItemRules rules_;
  std::vector<std::optional<GroundItem>> ground_;
  // tamer.c: HAS_PICKED_UP_ITEM.
  bool offered_ = false;
};

} // namespace dwe::game::field
