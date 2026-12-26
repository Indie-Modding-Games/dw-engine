#include <CardDeck.hpp>
#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CoreLog.hpp>
#include <InventoryAdapter.hpp>

#include <algorithm>

namespace dwe::session {

namespace market = game::card_market;
namespace duel = game::card_duel;

std::int32_t MarketCollectors::spare(market::CardId card) const {
  const CardMarketDesc& desc = market_->desc_;
  std::int32_t kept = 1;
  if (const auto& deck = desc.duels->record().deck()) {
    kept = std::max(kept, duel::copiesIn(duel::countCards(*deck), card));
  }
  if (desc.decks != nullptr) {
    for (const duel::NamedDeck& deck : desc.decks->shelf().decks()) {
      kept = std::max(kept, duel::copiesIn(deck.cards, card));
    }
  }
  return market::copiesOf(market_->collection_.owned(), card) - kept;
}

CollectorOffer MarketCollectors::offer(std::int32_t collector) const {
  const market::CollectorDef* wants =
      market_->active() ? market_->rules().collector(collector) : nullptr;
  if (wants == nullptr) {
    return CollectorOffer::Nothing;
  }
  const market::OwnedCards& owned = market_->collection_.owned();
  if (std::ranges::any_of(wants->takes, [&owned](market::CardId card) {
        return market::copiesOf(owned, card) == 0;
      })) {
    return CollectorOffer::Nothing;
  }
  if (std::ranges::any_of(wants->takes, [this](market::CardId card) { return spare(card) < 1; })) {
    return CollectorOffer::Needed;
  }
  if (market_->collection_.state().collectors.contains(collector)) {
    return CollectorOffer::Later;
  }
  return wants->card && market::copiesOf(owned, *wants->card) >= CardDuelRecord::MaxCopies
             ? CollectorOffer::Full
             : CollectorOffer::Ready;
}

bool MarketCollectors::trade(std::int32_t collector) {
  if (offer(collector) != CollectorOffer::Ready) {
    return false;
  }
  const market::CollectorDef& wants = *market_->rules().collector(collector);
  for (const market::CardId card : wants.takes) {
    market_->collection_.remove(card, 1);
  }
  if (wants.bits > 0) {
    market_->desc_.inventory->inventory().addMoney(wants.bits);
  }
  if (wants.card) {
    market_->desc_.duels->record().addCard(*wants.card);
  }
  if (wants.days > 0) {
    market_->collection_.record_.state().collectors[collector] = wants.days;
  }
  core::logInfo("[card_market] collector {} took {} duel cards", collector, wants.takes.size());
  return true;
}

void MarketCollectors::startNewDays(std::int32_t days) {
  auto& waits = market_->collection_.record_.state().collectors;
  for (auto& [collector, left] : waits) {
    left -= days;
  }
  std::erase_if(waits, [](const auto& row) { return row.second <= 0; });
}

} // namespace dwe::session
