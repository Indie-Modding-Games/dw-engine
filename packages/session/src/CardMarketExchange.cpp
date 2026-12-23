#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CoreLog.hpp>

namespace dwe::session {

namespace market = game::card_market;

std::optional<std::int32_t> MarketCounter::exchangePrice(market::CardId card) const {
  const market::ShopDef* shop = market_->shop();
  if (shop == nullptr || !shop->exchange) {
    return std::nullopt;
  }
  const auto set = market_->rules().setOf(card);
  const auto rarity = market_->rules().rarityOf(card);
  if (!set || !rarity || !market_->rules().sets.at(*set).exchanged) {
    return std::nullopt;
  }
  return market_->rules().exchange.at(market::indexOf(*rarity));
}

std::optional<std::vector<std::size_t>> MarketCounter::exchange(market::CardId card) {
  const std::optional<std::int32_t> cost = exchangePrice(card);
  std::int32_t& points = market_->collection_.record_.state().points;
  if (!cost || *cost > points || !market_->active()) {
    return std::nullopt;
  }
  points -= *cost;
  market_->desc_.duels->record().addCard(card);
  core::logInfo("[card_market] card {} for {} points", card, *cost);
  return market_->collection_.giveSteps();
}

} // namespace dwe::session
