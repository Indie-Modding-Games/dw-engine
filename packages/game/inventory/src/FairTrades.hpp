#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The prices dwe corrects so that no trade can be repeated for a profit (the `fair_trades` key of
// rules/<id>/inventory.yaml; apps/docs/modules/game/inventory.md).
namespace dwe::game::inventory {

struct TradePrice {
  std::string item;
  std::int32_t price = 0;

  friend bool operator==(const TradePrice&, const TradePrice&) = default;
};

struct FairTrades {
  // What a shop pays for an item, where half its value would pay for a trade that gives it.
  std::vector<TradePrice> sell;
  // What the merit exchange asks for an item, where a pack's cards give its merit for less.
  std::vector<TradePrice> merit;
};

// Reads the key; without it no price changes.
[[nodiscard]] FairTrades readFairTrades(assets::YamlReader& reader, const core::YamlNode* node);

[[nodiscard]] std::optional<std::int32_t> tradePrice(const std::vector<TradePrice>& prices,
                                                     std::string_view item);

} // namespace dwe::game::inventory
