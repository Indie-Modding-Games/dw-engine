#include <ContentId.hpp>
#include <FairTrades.hpp>

#include <algorithm>
#include <utility>

#include "messages.hpp"

namespace dwe::game::inventory {

namespace {

std::vector<TradePrice> readPrices(assets::YamlReader& reader, const core::YamlNode& node,
                                   std::string_view key) {
  std::vector<TradePrice> prices;
  for (const core::YamlNode& entry : reader.sequence(reader.field(node, key), key)) {
    if (!reader.expectKeys(entry, "a trade price", {"item", "price"})) {
      return prices;
    }
    TradePrice price{.item = reader.text(reader.field(entry, "item")),
                     .price =
                         assets::positiveInteger(reader, entry, "price", "{} must be 1 or more")};
    if (!reader.ok()) {
      return prices;
    }
    if (auto parsed = assets::ContentId::parse(price.item); !parsed) {
      reader.fail(entry, parsed.error().message);
    } else if (tradePrice(prices, price.item)) {
      reader.fail(entry, messages::formatMessage(messages::RuleItemTwice, price.item));
    }
    prices.push_back(std::move(price));
  }
  return prices;
}

} // namespace

FairTrades readFairTrades(assets::YamlReader& reader, const core::YamlNode* node) {
  if (node == nullptr || !reader.expectKeys(*node, "fair_trades", {"sell", "merit"})) {
    return {};
  }
  return {.sell = readPrices(reader, *node, "sell"), .merit = readPrices(reader, *node, "merit")};
}

std::optional<std::int32_t> tradePrice(const std::vector<TradePrice>& prices,
                                       std::string_view item) {
  const auto found = std::ranges::find(prices, item, &TradePrice::item);
  return found == prices.end() ? std::nullopt : std::optional{found->price};
}

} // namespace dwe::game::inventory
