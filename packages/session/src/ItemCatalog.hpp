#pragma once

#include <CoreError.hpp>
#include <ItemEffectTable.hpp>
#include <ItemTable.hpp>
#include <ItemUseRules.hpp>

#include <optional>
#include <string>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class GameSession;

// The items as the packs and the ruleset give them: data/items, data/item_effects and the
// item_use rules of how the partner takes them.
class ItemCatalog {
public:
  // Tables already built (tests) are kept; the missing ones are read from `files` by load().
  ItemCatalog(const assets::VirtualFileSystem* files, std::optional<assets::ItemTable> items,
              std::optional<assets::ItemEffectTable> effects);

  // Reads the tables not given yet, once.
  core::Result<void> load();
  // data/items; only after load().
  [[nodiscard]] const assets::ItemTable& items() const;
  // data/item_effects, or nullptr before load().
  [[nodiscard]] const assets::ItemEffectTable* effects() const {
    return effects_ ? &*effects_ : nullptr;
  }
  [[nodiscard]] const ItemUseRules& useRules() const { return useRules_; }
  void setUseRules(ItemUseRules rules) { useRules_ = std::move(rules); }
  // The partner's favourite food as the screens show it (the favorite_food option): its species'
  // (RAISE_DATA.favoriteFood) when that item is a meal (item_use.meals). None for a species whose
  // entry names another item: the original gives the fresh forms item 0, which is no food.
  [[nodiscard]] std::optional<std::string> favoriteFood(const GameSession& session) const;

private:
  const assets::VirtualFileSystem* files_;
  std::optional<assets::ItemTable> items_;
  std::optional<assets::ItemEffectTable> effects_;
  ItemUseRules useRules_;
};

} // namespace dwe::session
