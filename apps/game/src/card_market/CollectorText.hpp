#pragma once

#include <CardMarketRules.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

// The card a code of a collector's line names: "collector_takes:<script>" is the first card it
// takes and "collector_gives:<script>" the one it gives; nullopt for any other code.
[[nodiscard]] std::optional<game::card_market::CardId>
collectorCard(const game::card_market::CardMarketRules& rules, std::string_view tag);

// The key of the name the card shows.
[[nodiscard]] std::string duelCardNameKey(game::card_market::CardId card);

} // namespace dwe::app
