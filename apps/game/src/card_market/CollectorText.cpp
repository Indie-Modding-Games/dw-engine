#include "CollectorText.hpp"

#include <LocalizationCatalog.hpp>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <system_error>

namespace dwe::app {

namespace {

namespace market = game::card_market;

constexpr std::string_view TakesPrefix = "collector_takes:";
constexpr std::string_view GivesPrefix = "collector_gives:";
constexpr std::string_view CollectedCardTexts = "duel_cards";
constexpr std::string_view CardNameBlock = "card_name";

const market::CollectorDef* collectorAfter(const market::CardMarketRules& rules,
                                           std::string_view tag, std::string_view prefix) {
  if (!tag.starts_with(prefix)) {
    return nullptr;
  }
  const std::string_view digits = tag.substr(prefix.size());
  std::int32_t number = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
  const bool whole = error == std::errc{} && end == digits.data() + digits.size();
  return whole ? rules.collector(number) : nullptr;
}

} // namespace

std::optional<market::CardId> collectorCard(const market::CardMarketRules& rules,
                                            std::string_view tag) {
  if (const auto* takes = collectorAfter(rules, tag, TakesPrefix)) {
    return takes->takes.front();
  }
  if (const auto* gives = collectorAfter(rules, tag, GivesPrefix)) {
    return gives->card;
  }
  return std::nullopt;
}

std::string duelCardNameKey(market::CardId card) {
  return localization::gameTextKey(CollectedCardTexts, CardNameBlock,
                                   static_cast<std::size_t>(card));
}

} // namespace dwe::app
