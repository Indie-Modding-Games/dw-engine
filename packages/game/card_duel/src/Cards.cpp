#include <CardDuelCards.hpp>

#include <algorithm>

namespace dwe::game::card_duel {

CardDuelData::CardDuelData(std::vector<CardDef> cards, std::vector<DeckDef> decks, AiCardLists ai)
    : cards_(std::move(cards)), decks_(std::move(decks)), ai_(std::move(ai)) {
  std::size_t highest = 0;
  for (const CardDef& card : cards_) {
    highest = std::max<std::size_t>(highest, card.id);
  }
  cardIndex_.assign(cards_.empty() ? 0 : highest + 1, -1);
  for (std::size_t i = 0; i < cards_.size(); ++i) {
    cardIndex_[cards_[i].id] = static_cast<std::int32_t>(i);
  }
}

const CardDef* CardDuelData::card(CardId id) const {
  if (id >= cardIndex_.size() || cardIndex_[id] < 0) {
    return nullptr;
  }
  return &cards_[static_cast<std::size_t>(cardIndex_[id])];
}

const DeckDef* CardDuelData::deck(std::uint16_t id) const {
  const auto found = std::ranges::find(decks_, id, &DeckDef::id);
  return found == decks_.end() ? nullptr : &*found;
}

} // namespace dwe::game::card_duel
