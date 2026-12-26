#include <CardDeck.hpp>

#include <algorithm>
#include <functional>
#include <optional>
#include <tuple>

#include "CardTraits.hpp"

namespace dwe::game::card_duel {

namespace {

// The kinds a deck shares its places among: the four levels, the options and the evolve cards.
constexpr std::size_t OptionGroup = LevelCount;
constexpr std::size_t EvolveGroup = LevelCount + 1;
constexpr std::size_t GroupCount = LevelCount + 2;

std::size_t groupOf(const CardDef& card) {
  switch (card.kind) {
  case CardKind::Creature:
    return static_cast<std::size_t>(card.creature.level);
  case CardKind::Option:
    return OptionGroup;
  case CardKind::Evolve:
    return EvolveGroup;
  }
  return OptionGroup;
}

// Better cards compare greater; the lower number wins a tie.
using Score = std::tuple<std::int32_t, bool, std::int32_t, std::int32_t>;

class AutoDeck {
public:
  AutoDeck(const DeckRulebook& book, CardCounts deck)
      : book_{book}, fill_{book.rules().fill}, deck_{std::move(deck)}, types_{chooseTypes()} {
    std::ranges::copy(fill_.levels, targets_.begin());
    targets_.at(OptionGroup) = fill_.options;
    targets_.at(EvolveGroup) = fill_.evolves;
    for (const auto& [id, copies] : deck_) {
      if (const CardDef* card = book_.data().card(id)) {
        count(*card, copies);
      }
    }
  }

  CardCounts run() {
    auto places = static_cast<std::int32_t>(DeckSize) - cardsIn(deck_);
    for (; places > 0; --places) {
      const CardDef* card = next();
      if (card == nullptr) {
        break;
      }
      ++deck_[card->id];
      count(*card, 1);
    }
    return std::move(deck_);
  }

private:
  void count(const CardDef& card, std::int32_t copies) {
    held_.at(groupOf(card)) += copies;
    if (card.kind == CardKind::Creature) {
      heldTypes_.at(card.creature.specialty) += copies;
    }
  }

  // The deck's own types, then the ones with the strongest cards owned.
  [[nodiscard]] std::vector<std::uint8_t> chooseTypes() const {
    std::vector<std::uint8_t> types = deckTypes(book_.data(), deck_);
    std::array<std::int32_t, SpecialtyCount> strength{};
    for (const auto& [id, copies] : book_.owned()) {
      const CardDef* card = book_.data().card(id);
      if (card != nullptr && card->kind == CardKind::Creature) {
        strength.at(card->creature.specialty) +=
            book_.usable(id) * creatureStrength(card->creature);
      }
    }
    while (types.size() < fill_.types.size()) {
      std::optional<std::uint8_t> best;
      for (std::uint8_t type = 0; type < SpecialtyCount; ++type) {
        if (!std::ranges::contains(types, type) && strength.at(type) > 0 &&
            (!best || strength.at(type) > strength.at(*best))) {
          best = type;
        }
      }
      if (!best) {
        break;
      }
      types.push_back(*best);
    }
    types.resize(std::min(types.size(), fill_.types.size()));
    return types;
  }

  // The best card of the group furthest from its share; a group no share asks for comes last.
  [[nodiscard]] const CardDef* next() const {
    std::array<const CardDef*, GroupCount> found{};
    std::array<Score, GroupCount> scores{};
    for (const auto& [id, copies] : book_.owned()) {
      if (copiesIn(deck_, id) >= book_.usable(id)) {
        continue;
      }
      const CardDef& card = *book_.data().card(id);
      const std::size_t group = groupOf(card);
      const Score score = scoreOf(card);
      if (found.at(group) == nullptr || score > scores.at(group)) {
        found.at(group) = &card;
        scores.at(group) = score;
      }
    }
    std::optional<std::size_t> chosen;
    for (std::size_t group = 0; group < GroupCount; ++group) {
      if (found.at(group) != nullptr && (!chosen || further(group, *chosen))) {
        chosen = group;
      }
    }
    return chosen ? found.at(*chosen) : nullptr;
  }

  [[nodiscard]] bool further(std::size_t group, std::size_t other) const {
    if (targets_.at(group) == 0 || targets_.at(other) == 0) {
      return targets_.at(group) > targets_.at(other);
    }
    return held_.at(group) * targets_.at(other) < held_.at(other) * targets_.at(group);
  }

  [[nodiscard]] Score scoreOf(const CardDef& card) const {
    const std::int32_t copies = copiesIn(deck_, card.id);
    const std::int32_t tie = -std::int32_t{card.id};
    switch (card.kind) {
    case CardKind::Creature:
      return {typeScore(card.creature.specialty), copies < fill_.copies,
              creatureStrength(card.creature), tie};
    case CardKind::Option: {
      const auto asked = typeAsked(card.support);
      const bool fits = !asked || (!types_.empty() && *asked == types_.front());
      return {fits ? 1 : 0, copies < fill_.copies, card.rewardRank, tie};
    }
    case CardKind::Evolve:
      return {std::ranges::contains(fill_.evolveEffects, card.evolve) ? 1 : 0, copies == 0,
              card.rewardRank, tie};
    }
    return {};
  }

  // The deck's type furthest from its share before the other ones, and those before the rest.
  [[nodiscard]] std::int32_t typeScore(std::uint8_t type) const {
    const auto own = std::ranges::find(types_, type);
    if (own == types_.end()) {
      return 0;
    }
    const auto place = static_cast<std::size_t>(own - types_.begin());
    std::int32_t score = static_cast<std::int32_t>(types_.size());
    for (std::size_t other = 0; other < types_.size(); ++other) {
      const std::int32_t mine = heldTypes_.at(type) * fill_.types.at(other);
      const std::int32_t theirs = heldTypes_.at(types_.at(other)) * fill_.types.at(place);
      score -= theirs < mine || (theirs == mine && other < place) ? 1 : 0;
    }
    return score;
  }

  const DeckRulebook& book_;
  const AutoDeckRules& fill_;
  CardCounts deck_;
  std::vector<std::uint8_t> types_;
  std::array<std::int32_t, GroupCount> targets_{};
  std::array<std::int32_t, GroupCount> held_{};
  std::array<std::int32_t, SpecialtyCount> heldTypes_{};
};

} // namespace

CardCounts DeckRulebook::complete(CardCounts deck) const {
  return AutoDeck{*this, std::move(deck)}.run();
}

} // namespace dwe::game::card_duel
