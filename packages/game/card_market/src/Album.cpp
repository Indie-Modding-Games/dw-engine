#include <CardMarketAlbum.hpp>

#include <algorithm>

namespace dwe::game::card_market {

std::int32_t copiesOf(const OwnedCards& owned, CardId card) {
  const auto found = owned.find(card);
  return found != owned.end() ? found->second : 0;
}

Progress rarityProgress(const CardSet& set, Rarity rarity, const OwnedCards& owned) {
  const std::vector<CardId>& cards = set.of(rarity);
  return {.owned = static_cast<std::int32_t>(std::ranges::count_if(
              cards, [&owned](CardId card) { return copiesOf(owned, card) > 0; })),
          .total = static_cast<std::int32_t>(cards.size())};
}

Progress setProgress(const CardSet& set, const OwnedCards& owned) {
  Progress sum;
  for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
    const Progress part = rarityProgress(set, static_cast<Rarity>(rarity), owned);
    sum.owned += part.owned;
    sum.total += part.total;
  }
  return sum;
}

Progress packProgress(const CardMarketRules& rules, const PackDef& pack, const OwnedCards& owned) {
  Progress sum;
  for (const std::size_t set : pack.sets) {
    const Progress part = setProgress(rules.sets.at(set), owned);
    sum.owned += part.owned;
    sum.total += part.total;
  }
  return sum;
}

Progress albumProgress(const CardMarketRules& rules, const OwnedCards& owned) {
  Progress sum;
  for (const CardSet& set : rules.sets) {
    const Progress part = setProgress(set, owned);
    sum.owned += part.owned;
    sum.total += part.total;
  }
  return sum;
}

Progress stepProgress(const CardMarketRules& rules, const AlbumStep& step,
                      const OwnedCards& owned) {
  if (step.set) {
    return setProgress(rules.sets.at(*step.set), owned);
  }
  return {.owned = std::min(albumProgress(rules, owned).owned, step.cards), .total = step.cards};
}

std::int32_t placeIn(const CardSet& set, CardId card) {
  std::int32_t before = 0;
  for (std::size_t rarity = Rarities; rarity-- > 0;) {
    const auto& cards = set.cards.at(rarity);
    const auto found = std::ranges::find(cards, card);
    before += static_cast<std::int32_t>(std::ranges::distance(cards.begin(), found));
    if (found != cards.end()) {
      return before + 1;
    }
  }
  return 0;
}

std::optional<std::size_t> prizePack(const CardMarketRules& rules, const AlbumStep& step,
                                     const OwnedCards& owned) {
  if (!step.prize.packOfAnother) {
    return step.prize.pack;
  }
  std::optional<std::size_t> chosen;
  std::int32_t most = -1;
  for (std::size_t number = 0; number < rules.packs.size(); ++number) {
    const PackDef& pack = rules.packs[number];
    if (pack.original || pack.sets.size() != 1 || pack.sets.front() == step.set) {
      continue;
    }
    const std::int32_t missing = setProgress(rules.sets.at(pack.sets.front()), owned).missing();
    if (missing > most) {
      most = missing;
      chosen = number;
    }
  }
  return chosen;
}

std::vector<SpareCopies> spareCopies(const CardMarketRules& rules, const OwnedCards& owned) {
  std::vector<SpareCopies> spares;
  const auto add = [&](CardId card, std::size_t rarity) {
    if (const std::int32_t extra = copiesOf(owned, card) - rules.spares.keep; extra > 0) {
      spares.push_back({.card = card, .rarity = static_cast<Rarity>(rarity), .count = extra});
    }
  };
  for (const CardSet& set : rules.sets) {
    for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
      for (const CardId card : set.cards.at(rarity)) {
        add(card, rarity);
      }
    }
  }
  return spares;
}

} // namespace dwe::game::card_market
