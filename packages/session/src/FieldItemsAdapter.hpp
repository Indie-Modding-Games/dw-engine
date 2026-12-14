#pragma once

#include <CoreError.hpp>
#include <FieldItemPickups.hpp>
#include <FieldItemPlacement.hpp>
#include <FieldItems.hpp>
#include <FieldItemsRules.hpp>
#include <MapDocument.hpp>
#include <RareItems.hpp>
#include <RulesetRandom.hpp>
#include <SessionSystem.hpp>
#include <StoryItem.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

// Glues the field's ground items and chests to the bag and the story: what the player picks up goes
// to the bag, and a chest taken sets its story trigger. They are not saved: the map's scripts spawn
// them again when the player comes back (FieldItems::enterMap clears them on another map), and the
// chest's trigger says it was taken.
class FieldItemsAdapter final : public SessionSystem {
public:
  // The inventory and the story must outlive the adapter.
  FieldItemsAdapter(InventoryAdapter& inventory, StoryAdapter& story);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  // Reads the field_items section; without one, nothing lies on the ground.
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void afterLoad(GameSession& session) override;

  // The field's sounds; none without a field_items section.
  [[nodiscard]] const std::optional<FieldItemsRules>& rules() const { return rules_; }

  template <class Self>
  [[nodiscard]] auto& items(this Self& self) {
    return std::forward_like<Self&>(self.items_);
  }
  template <class Self>
  [[nodiscard]] auto& rare(this Self& self) {
    return std::forward_like<Self&>(self.rare_);
  }
  template <class Self>
  [[nodiscard]] auto& pickups(this Self& self) {
    return std::forward_like<Self&>(self.pickups_);
  }

  // A map load (FieldItems::loadMap), before its head script runs; a new load lays the rare items
  // (RareItems::lay).
  void loadMap(std::string_view mapId, std::uint32_t load, float height, ruleset::Random& random);

  // A chest a script places (map_object.c: spawnChest): taken already if its trigger is set.
  // `mapId` is the map the player is on; false when there is no such item or no room.
  bool spawnChest(std::string_view mapId, const StoryItem& item, glm::vec3 position,
                  std::int32_t rotation, std::int32_t trigger);

  // An item a script lays on a cell of the map the player is on (item.c: spawnItem), by the
  // original's item number or an item's id; false when there is no such item or no room on the
  // ground. A spot where a rare item lies keeps it: the script's item does not come (true). A
  // `daily` item, once taken, stays out until the next in-game day (DailyPickups::laid).
  bool spawnItem(std::string_view mapId, const StoryItem& item, assets::CollisionCell cell,
                 float height, bool daily = false);

  // An item a beaten enemy left where it stood on the map the player is on (item.c:
  // spawnDroppedItems), by the item's id, on a free cell of the map's `collision`
  // (game::field::dropCell, toward the player's cell when given); false when there is no such item
  // or no room on the ground.
  bool dropItem(std::string_view mapId, std::string_view item, glm::vec3 position,
                const assets::MapCollision& collision,
                std::optional<assets::CollisionCell> player = std::nullopt);

private:
  InventoryAdapter* inventory_;
  StoryAdapter* story_;
  game::field::FieldItems items_{{}};
  std::optional<FieldItemsRules> rules_;
  RareItems rare_;
  FieldItemPlacement placement_;
  FieldItemPickups pickups_;
};

} // namespace dwe::session
