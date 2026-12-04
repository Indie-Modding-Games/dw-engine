#pragma once

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "field/battle/BattleGlide.hpp"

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
};

struct ItemSpritesState {
  std::vector<GroundItemSprite> groundItems;
  std::optional<HeldItemSprite> heldItem;
  std::optional<FlyingItemSprite> flyingItem;
  PoseGlide flyingGlide;
  // The billboard textures of the items' image by palette, and of the shadow (nullopt as the key),
  // or nothing for one that failed to load.
  std::map<std::optional<std::uint8_t>, std::optional<std::size_t>> groundItemTextures;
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
  // The item the player holds out, drawn until replaced; nullopt for none.
  void setHeldItem(std::optional<HeldItemSprite> item) { state_.heldItem = item; }
  // The item flying through the air, drawn until replaced; nullopt for none.
  // With smooth motion the item glides to each new place over a battle frame (PoseGlide).
  void setFlyingItem(std::optional<FlyingItemSprite> item);
  // The ground items' billboards.
  void drawGroundItems();
  std::optional<std::size_t> groundItemTexture(std::optional<std::uint8_t> palette);

private:
  FieldCore& core_;
  ActorPoses& actorPoses_;
  TechniqueEffects& techniqueEffects_;
  StatusBillboards& statusBillboards_;
  BattleVisualModels& battleVisualModels_;
  ItemSpritesState& state_;
};

} // namespace dwe::app
