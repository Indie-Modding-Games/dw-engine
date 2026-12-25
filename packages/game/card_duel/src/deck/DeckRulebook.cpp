#include <CardDeck.hpp>

#include <algorithm>
#include <functional>
#include <numeric>

namespace dwe::game::card_duel {

std::int32_t copiesIn(const CardCounts& cards, CardId card) {
  const auto held = cards.find(card);
  return held != cards.end() ? held->second : 0;
}

std::int32_t cardsIn(const CardCounts& cards) {
  return std::accumulate(cards.begin(), cards.end(), 0,
                         [](std::int32_t sum, const auto& held) { return sum + held.second; });
}

std::array<CardId, DeckSize> cardList(const CardCounts& deck) {
  std::array<CardId, DeckSize> cards{};
  std::size_t place = 0;
  for (const auto& [card, copies] : deck) {
    for (std::uint8_t copy = 0; copy < copies && place < DeckSize; ++copy) {
      cards.at(place++) = card;
    }
  }
  return cards;
}

CardCounts countCards(std::span<const CardId> cards) {
  CardCounts counts;
  for (const CardId card : cards) {
    ++counts[card];
  }
  return counts;
}

std::int32_t creatureStrength(const CreatureStats& creature) {
  return std::accumulate(creature.attacks.begin(), creature.attacks.end(),
                         std::int32_t{creature.hp});
}

std::vector<std::uint8_t> deckTypes(const CardDuelData& data, const CardCounts& deck) {
  std::array<std::int32_t, SpecialtyCount> counts{};
  for (const auto& [id, copies] : deck) {
    const CardDef* card = data.card(id);
    if (card != nullptr && card->kind == CardKind::Creature) {
      counts.at(card->creature.specialty) += copies;
    }
  }
  std::vector<std::uint8_t> types;
  for (std::uint8_t type = 0; type < SpecialtyCount; ++type) {
    if (counts.at(type) > 0) {
      types.push_back(type);
    }
  }
  std::ranges::stable_sort(types, std::ranges::greater{},
                           [&counts](std::uint8_t type) { return counts.at(type); });
  return types;
}

std::int32_t DeckRulebook::usable(CardId card) const {
  return data_->card(card) != nullptr ? std::min(copiesIn(*owned_, card), rules_->maxCopies) : 0;
}

std::int32_t DeckRulebook::missing(const CardCounts& deck, CardId card) const {
  const std::int32_t held = data_->card(card) != nullptr ? copiesIn(*owned_, card) : 0;
  return std::max(copiesIn(deck, card) - held, 0);
}

DeckCheck DeckRulebook::check(const CardCounts& deck) const {
  std::int32_t creatures = 0;
  for (const auto& [id, copies] : deck) {
    if (const std::int32_t lacking = missing(deck, id); lacking > 0) {
      return {.fault = DeckFault::NotOwned, .card = id, .count = lacking};
    }
    if (copies > rules_->maxCopies) {
      return {.fault = DeckFault::TooManyCopies, .card = id, .count = rules_->maxCopies};
    }
    creatures += data_->card(id)->kind == CardKind::Creature ? copies : 0;
  }
  const std::int32_t cards = cardsIn(deck);
  constexpr auto Size = static_cast<std::int32_t>(DeckSize);
  if (cards > Size) {
    return {.fault = DeckFault::TooMany, .count = cards - Size};
  }
  if (cards < Size) {
    return {.fault = DeckFault::TooFew, .count = Size - cards};
  }
  if (creatures < rules_->minCreatures) {
    return {.fault = DeckFault::NoCreature, .count = rules_->minCreatures - creatures};
  }
  return {};
}

DeckCheck DeckRulebook::checkAdd(const CardCounts& deck, CardId card) const {
  const std::int32_t copies = copiesIn(deck, card) + 1;
  if (copies > rules_->maxCopies) {
    return {.fault = DeckFault::TooManyCopies, .card = card, .count = rules_->maxCopies};
  }
  if (copies > usable(card)) {
    return {.fault = DeckFault::NotOwned, .card = card, .count = 1};
  }
  if (cardsIn(deck) >= static_cast<std::int32_t>(DeckSize)) {
    return {.fault = DeckFault::TooMany, .card = card, .count = 1};
  }
  return {};
}

} // namespace dwe::game::card_duel
