#pragma once

#include <CoreError.hpp>
#include <FieldItems.hpp>
#include <ItemTable.hpp>
#include <MapDocument.hpp>
#include <Ruleset.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

// The ruleset section of the rare items (an engine improvement, off by default: the option
// rare_items; apps/docs/modules/game/evolution.md, «Rare evolution items»).
inline constexpr std::string_view RareItemsSection = "rare_items";

// Where the rare items may lie on a map: the cells its head script lays its random items on.
struct RareItemMap {
  std::vector<assets::CollisionCell> spots;
  // The story trigger after which the head lays no items any more; none: it always does.
  std::optional<std::int32_t> unlessTrigger;
};

// The rare items: on each spot of a map, as the map loads, `chancePercent` in 100 that one item of
// the pool lies there instead of what the head script rolls for it.
struct RareItemRules {
  std::int32_t chancePercent = 0;
  // Item ids of data/items.
  std::vector<std::string> pool;
  std::map<std::string, RareItemMap, std::less<>> maps;
};

// Reads the rare_items section; errors name the file and line.
core::Result<RareItemRules> readRareItemRules(const ruleset::Section& section);

// A rare item the roll laid on a spot.
struct RareItemDrop {
  assets::ItemHandle item;
  assets::CollisionCell cell;
};

// Rolls the spots of a map: each one, in order, has `chancePercent` in 100 (Random::chance) of one
// of the `eligible` items, picked evenly; a picked item leaves the pool, so a load lays each item
// once at most. Nothing eligible draws nothing.
[[nodiscard]] std::vector<RareItemDrop> rollRareItems(std::span<const assets::CollisionCell> spots,
                                                      std::int32_t chancePercent,
                                                      std::vector<assets::ItemHandle> eligible,
                                                      ruleset::Random& random);

// The rare items of the field (the option rare_items, off by default). They need a ruleset with a
// rare_items section: without one, turning them on lays nothing.
class RareItems {
public:
  // The ground items, the inventory and the story must outlive it.
  RareItems(game::field::FieldItems* items, const InventoryAdapter* inventory,
            const StoryAdapter* story);

  void setEnabled(bool enabled) { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const { return enabled_; }
  [[nodiscard]] const std::optional<RareItemRules>& rules() const { return rules_; }
  // Reads the rare_items section; without one there are no rare items.
  core::Result<void> readRules(const ruleset::Ruleset& rules);

  // A new load of a map: with the rare items on, the map's spots roll (rollRareItems) and the hits
  // lie at `height`, the height the player stands at, as the script's items do. An item lies only
  // while the bag holds none of it and none lies on the ground: once used it can come again.
  void lay(std::string_view mapId, float height, ruleset::Random& random);
  // Whether a rare item of this load lies on the cell.
  [[nodiscard]] bool liesOn(assets::CollisionCell cell) const;

private:
  // Whether an item may lie as a rare item: the bag holds none and none lies on the ground.
  [[nodiscard]] bool eligible(assets::ItemHandle item) const;

  game::field::FieldItems* items_;
  const InventoryAdapter* inventory_;
  const StoryAdapter* story_;
  std::optional<RareItemRules> rules_;
  bool enabled_ = false;
  // The spots of this load where a rare item lies.
  std::vector<assets::CollisionCell> cells_;
};

} // namespace dwe::session
