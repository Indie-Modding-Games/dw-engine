#include <CardMarketRules.hpp>

#include <algorithm>
#include <numeric>

namespace dwe::game::card_market {

namespace {

template <class Range, class Key, class Projection>
std::optional<std::size_t> positionOf(const Range& range, const Key& key, Projection projection) {
  const auto found = std::ranges::find(range, key, projection);
  if (found == range.end()) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - range.begin());
}

} // namespace

std::size_t CardSet::size() const {
  return std::accumulate(cards.begin(), cards.end(), std::size_t{0},
                         [](std::size_t sum, const auto& ids) { return sum + ids.size(); });
}

std::int32_t PackRoll::size() const {
  return std::accumulate(slots.begin(), slots.end(), 1,
                         [](std::int32_t sum, const PackSlot& slot) { return sum + slot.count; });
}

const ShopDef* CardMarketRules::shop(std::int32_t id) const {
  const auto found = positionOf(shops, id, &ShopDef::id);
  return found ? &shops[*found] : nullptr;
}

const CollectorDef* CardMarketRules::collector(std::int32_t id) const {
  const auto found = positionOf(collectors, id, &CollectorDef::id);
  return found ? &collectors[*found] : nullptr;
}

const ShopDef* CardMarketRules::shopAt(std::string_view map) const {
  const auto found = positionOf(shops, map, &ShopDef::map);
  return found && !map.empty() ? &shops[*found] : nullptr;
}

std::optional<std::size_t> CardMarketRules::packNumber(std::string_view id) const {
  return positionOf(packs, id, &PackDef::id);
}

std::optional<std::size_t> CardMarketRules::setNumber(std::string_view id) const {
  return positionOf(sets, id, &CardSet::id);
}

std::optional<std::size_t> CardMarketRules::setOf(CardId card) const {
  for (std::size_t set = 0; set < sets.size(); ++set) {
    if (std::ranges::any_of(sets[set].cards,
                            [card](const auto& ids) { return std::ranges::contains(ids, card); })) {
      return set;
    }
  }
  return std::nullopt;
}

std::optional<Rarity> CardMarketRules::rarityOf(CardId card) const {
  for (const CardSet& set : sets) {
    for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
      if (std::ranges::contains(set.cards.at(rarity), card)) {
        return static_cast<Rarity>(rarity);
      }
    }
  }
  return std::nullopt;
}

std::size_t CardMarketRules::cardCount() const {
  return std::accumulate(sets.begin(), sets.end(), std::size_t{0},
                         [](std::size_t sum, const CardSet& set) { return sum + set.size(); });
}

} // namespace dwe::game::card_market
