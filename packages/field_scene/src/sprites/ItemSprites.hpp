#pragma once

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/BattleGlide.hpp"

namespace dwe::app {

class ActorPoses;
class BattleVisualModels;
struct FieldCore;
class StatusBillboards;
class TechniqueEffects;

// An item lying on the field's ground (item.c: spawnItem, spawnDroppedItems): its world point and
// its icon, the cell of its number in the items' image with its palette (ItemEntry::index,
// iconPalette).
struct GroundItemSprite {
  glm::vec3 position{0.0F};
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
};
// An item in the player's hand (game_menu.c: renderFeedingItem): its icon at one of the player's
// model nodes, without a shadow.
struct HeldItemSprite {
  std::uint32_t node = 0;
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
};
// An item flying through the air (main.c: renderThrownItem, the item the player throws in battle):
// its icon at a world point, without a shadow.
struct FlyingItemSprite {
  glm::vec3 position{0.0F};
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
  // Tells this item from the others in the air (a co-op battle has one per player), so each keeps
  // its own glide.
  std::uint16_t key = 0;
};

// The drawings that stand in for the items' image: the same cells, each `side` pixels, in full
// colour.
struct ItemDrawings {
  std::string_view image;
  std::int32_t side = 0;

  bool operator==(const ItemDrawings&) const = default;
};

struct ItemSpritesState {
  std::vector<GroundItemSprite> groundItems;
  std::optional<HeldItemSprite> heldItem;
  std::vector<FlyingItemSprite> flyingItems;
  std::map<std::uint16_t, PoseGlide> flyingGlides;
  // The billboard textures of the items' image by palette, and of the shadow (nullopt as the key),
  // or nothing for one that failed to load.
  std::map<std::optional<std::uint8_t>, std::optional<std::size_t>> groundItemTextures;
  // The drawings asked for, or nothing for the disc's icons, and the billboard textures of those
  // shown so far.
  std::optional<ItemDrawings> drawings;
  std::map<std::string_view, std::optional<std::size_t>> drawnTextures;
};

class ItemSprites {
public:
  ItemSprites(FieldCore& core, ActorPoses& actorPoses, TechniqueEffects& techniqueEffects,
              StatusBillboards& statusBillboards, BattleVisualModels& battleVisualModels,
              ItemSpritesState& state)
      : core_(core), actorPoses_(actorPoses), techniqueEffects_(techniqueEffects),
        statusBillboards_(statusBillboards), battleVisualModels_(battleVisualModels),
        state_(state) {}
  // The items on the ground, drawn as their icons over their shadows (item.c: renderDroppedItem)
  // until replaced. The images load on first use; one that fails is logged and not drawn.
  void setGroundItems(std::vector<GroundItemSprite> items) {
    state_.groundItems = std::move(items);
  }
  // Draws the items' icons from these drawings; nullopt for the disc's. One that fails to load is
  // logged and the disc's are drawn.
  void setDrawings(std::optional<ItemDrawings> drawings) { state_.drawings = drawings; }
  // The item the player holds out, drawn until replaced; nullopt for none.
  void setHeldItem(std::optional<HeldItemSprite> item) { state_.heldItem = item; }
  // The item flying through the air, drawn until replaced; nullopt for none.
  // With smooth motion the item glides to each new place over a battle frame (PoseGlide).
  void setFlyingItem(std::optional<FlyingItemSprite> item);
  // Every item in the air at once, drawn until replaced (co-op: one thrown by each player).
  void setFlyingItems(std::vector<FlyingItemSprite> items);
  // The ground items' billboards.
  void drawGroundItems();
  std::optional<std::size_t> groundItemTexture(std::optional<std::uint8_t> palette);

private:
  std::optional<std::size_t> drawnTexture();

  FieldCore& core_;
  ActorPoses& actorPoses_;
  TechniqueEffects& techniqueEffects_;
  StatusBillboards& statusBillboards_;
  BattleVisualModels& battleVisualModels_;
  ItemSpritesState& state_;
};

} // namespace dwe::app
