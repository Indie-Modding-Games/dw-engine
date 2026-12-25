#include <CardDeck.hpp>

#include <algorithm>
#include <functional>
#include <tuple>

#include "CardTraits.hpp"

namespace dwe::game::card_duel {

namespace {

// The level a card of this one evolves into on its own; none from the armor side step or the top.
std::optional<Level> levelAfter(Level level) {
  switch (level) {
  case Level::First:
    return Level::Second;
  case Level::Second:
    return Level::Third;
  case Level::Armor:
  case Level::Third:
    return std::nullopt;
  }
  return std::nullopt;
}

bool evolvesInto(const CreatureStats& from, const CreatureStats& into) {
  return from.specialty == into.specialty && levelAfter(from.level) == into.level;
}

bool supports(const CardDef& option, const CreatureStats& creature) {
  if (const auto asked = typeAsked(option.support)) {
    return *asked == creature.specialty;
  }
  const auto strongest = std::ranges::max_element(creature.attacks);
  return raisesAttack(option.support,
                      static_cast<std::size_t>(strongest - creature.attacks.begin()));
}

// The creatures an evolve card is worth playing on or for.
Level levelFor(EvolveEffect effect) {
  switch (effect) {
  case EvolveEffect::ArmorUp:
  case EvolveEffect::ArmorDown:
    return Level::Armor;
  case EvolveEffect::SameLevel:
  case EvolveEffect::Devolve:
    return Level::Second;
  case EvolveEffect::PlusPoints:
  case EvolveEffect::SkipLevel:
  case EvolveEffect::Free:
  case EvolveEffect::Always:
    return Level::Third;
  }
  return Level::Third;
}

class PairSearch {
public:
  PairSearch(const DeckRulebook& book, const CardCounts& deck) : book_{book}, deck_{deck} {}

  template <typename Fits>
  void add(std::size_t most, PairReason reason, const Fits& fits) {
    std::vector<const CardDef*> cards;
    for (const auto& [id, copies] : book_.owned()) {
      const CardDef* card = copies > 0 ? book_.data().card(id) : nullptr;
      if (card != nullptr && fits(*card)) {
        cards.push_back(card);
      }
    }
    std::ranges::stable_sort(cards, std::ranges::greater{}, [this](const CardDef* card) {
      return std::tuple{copiesIn(deck_, card->id) > 0, card->kind == CardKind::Creature
                                                           ? creatureStrength(card->creature)
                                                           : std::int32_t{card->rewardRank}};
    });
    for (std::size_t place = 0; place < std::min(most, cards.size()); ++place) {
      pairs_.push_back({.card = cards.at(place)->id, .reason = reason});
    }
  }

  [[nodiscard]] std::size_t free() const { return PairsShown - pairs_.size(); }
  std::vector<CardPair> take() { return std::move(pairs_); }

private:
  const DeckRulebook& book_;
  const CardCounts& deck_;
  std::vector<CardPair> pairs_;
};

void addCreaturePairs(PairSearch& search, const CardDef& card) {
  const CreatureStats& stats = card.creature;
  search.add(1, PairReason::EvolvesFrom, [&](const CardDef& other) {
    return other.kind == CardKind::Creature && evolvesInto(other.creature, stats);
  });
  search.add(1, PairReason::EvolvesInto, [&](const CardDef& other) {
    return other.kind == CardKind::Creature && evolvesInto(stats, other.creature);
  });
  search.add(search.free(), PairReason::Support, [&](const CardDef& other) {
    return stats.level == Level::Armor
               ? other.kind == CardKind::Evolve && other.evolve == EvolveEffect::ArmorUp
               : other.kind == CardKind::Option && supports(other, stats);
  });
}

} // namespace

std::vector<CardPair> DeckRulebook::pairs(const CardCounts& deck, CardId id) const {
  const CardDef* card = data_->card(id);
  if (card == nullptr) {
    return {};
  }
  PairSearch search{*this, deck};
  if (card->kind == CardKind::Creature) {
    addCreaturePairs(search, *card);
    return search.take();
  }
  search.add(PairsShown, PairReason::Supports, [card](const CardDef& other) {
    return other.kind == CardKind::Creature &&
           (card->kind == CardKind::Option ? supports(*card, other.creature)
                                           : other.creature.level == levelFor(card->evolve));
  });
  return search.take();
}

} // namespace dwe::game::card_duel
