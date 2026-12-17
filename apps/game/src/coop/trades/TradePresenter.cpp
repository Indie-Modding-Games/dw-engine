#include "TradePresenter.hpp"

#include <NameKeys.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/PlayerName.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view TradeRowList = "trade.row";
// The column titles the original draws over the menu (renderMojyaTradeMenu: MAIN_D_801307CC).
constexpr std::string_view LabelBlock = "script_menu_trade_label";

std::int32_t tradeLineOf(const session::ItemTraderLines& lines, TradePhase phase) {
  switch (phase) {
  case TradePhase::Greeting:
    return lines.greeting;
  case TradePhase::Confirm:
    return lines.confirm;
  case TradePhase::Choice:
    return lines.choices;
  case TradePhase::Thanks:
    return lines.thanks;
  case TradePhase::BagFull:
    return lines.bagFull;
  case TradePhase::Farewell:
    return lines.farewell;
  case TradePhase::Closed:
  case TradePhase::List:
  case TradePhase::Amount:
    break;
  }
  return lines.ask;
}

} // namespace

std::string_view tradePhaseName(TradePhase phase) {
  constexpr std::array<std::string_view, 9> Names{"closed",   "greeting", "list",
                                                  "confirm",  "choice",   "thanks",
                                                  "bag_full", "farewell", "amount"};
  const auto at = static_cast<std::size_t>(std::to_underlying(phase));
  return at < Names.size() ? Names.at(at) : "?";
}

screens::ScreenSettings tradeSettings(const TradeView& view, const TradeVisit& visit) {
  const session::ItemTrader& trader = view.trader;
  const session::ItemTraderLines& lines = trader.rules().lines;
  const screens::NameKeys names{view.species, &trader.items(), nullptr};
  const std::int32_t line = tradeLineOf(lines, visit.phase);
  const std::string& speaker = trader.visit() ? trader.visit()->traderSpecies : std::string{};
  const auto offered = trader.deal().offered();
  screens::ScreenSettings out{
      {.name = "trade.phase", .value = std::string{tradePhaseName(visit.phase)}},
      // showMapheadSelection(..., 0xfd, ...): the yes-or-no is the player's.
      {.name = "trade.speaker",
       .value = visit.phase == TradePhase::Choice ? std::string{}
                : speaker.empty()                 ? std::string{}
                                                  : names.species(speaker)},
      {.name = "trade.player",
       .value =
           visit.phase == TradePhase::Choice ? playerDisplayName(view.session) : std::string{}},
      {.name = "trade.line_key", .value = trader.lineKey(line)},
      {.name = "trade.offered_key", .value = offered ? names.item(*offered) : std::string{}},
      {.name = "trade.label_key", .value = screens::mainLabelKey(LabelBlock, 0)},
      {.name = "trade.choice", .value = static_cast<double>(visit.choice)},
      {.name = "trade.cursor", .value = static_cast<double>(visit.cursor.row)},
      // The bulk trade: the count while it is picked, then the count the yes trades.
      {.name = "trade.amount.value",
       .value = static_cast<double>(visit.phase == TradePhase::Amount ? visit.amount.value
                                                                      : visit.count)},
      {.name = "trade.amount.most", .value = static_cast<double>(visit.amount.most)},
  };
  const std::vector<session::TradeRow> rows = trader.rows();
  out.push_back({.name = "trade.total", .value = static_cast<double>(rows.size())});
  for (std::size_t i = 0; i < rows.size(); ++i) {
    out.push_back({.name = screens::listEntryName(TradeRowList, i, "give"),
                   .value = names.item(rows[i].give)});
    out.push_back(
        {.name = screens::listEntryName(TradeRowList, i, "get"), .value = names.item(rows[i].get)});
    out.push_back(
        {.name = screens::listEntryName(TradeRowList, i, "owned"), .value = rows[i].owned});
    out.push_back(
        {.name = screens::listEntryName(TradeRowList, i, "traded"), .value = rows[i].traded});
  }
  return out;
}

} // namespace dwe::app
