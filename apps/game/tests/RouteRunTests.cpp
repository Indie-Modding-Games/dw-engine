#include <CommandId.hpp>
#include <RouteOutcome.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "routes/CommandValues.hpp"
#include "routes/RouteRun.hpp"

namespace dwe::app {
namespace {

using contract::CommandId;
using routing::RouteOutcome;

// A part behind a port: its trade answer runs while it trades, and its versus action is held
// while it waits.
class TradeTable {
public:
  static constexpr std::string_view Name = "trade_table";

  static constexpr auto routes() {
    using routing::as;
    using routing::on;
    using routing::when;
    return routing::commands(on<CommandId::CoopTradeAnswer>(
                                 &TradeTable::answer, when<&TradeTable::trading>, as<FlagValue>),
                             on<CommandId::VersusAction>(&TradeTable::act, as<TextValue>),
                             routing::hold<CommandId::VersusAction>(when<&TradeTable::waiting>));
  }

  void answer(bool yes) { answers.push_back(yes); }
  void act(const std::string& action) { actions.push_back(action); }
  [[nodiscard]] bool trading() const { return open; }
  [[nodiscard]] bool waiting() const { return held; }

  bool open = false;
  bool held = false;
  std::vector<bool> answers;
  std::vector<std::string> actions;
};

class AnswerTable {
public:
  static constexpr std::string_view Name = "answer_table";

  static constexpr auto routes() {
    return routing::commands(
        routing::on<CommandId::CoopTradeAnswer>(&AnswerTable::answer, routing::as<FlagValue>));
  }

  void answer(bool yes) { answers.push_back(yes); }

  std::vector<bool> answers;
};

TEST_CASE("a port runs its part's table: the handler its condition lets, a hold first") {
  TradeTable table;
  CHECK(routeHas<TradeTable>(CommandId::CoopTradeAnswer));
  CHECK_FALSE(routeHas<TradeTable>(CommandId::CoopTradeAdd));
  CHECK_FALSE(routeTakes(table, CommandId::CoopTradeAnswer));
  CHECK(routeCommand(table, CommandId::CoopTradeAnswer, true) == RouteOutcome::Refused);
  table.open = true;
  CHECK(routeTakes(table, CommandId::CoopTradeAnswer));
  CHECK(routeCommand(table, CommandId::CoopTradeAnswer, true) == RouteOutcome::Handled);
  CHECK(routeCommand(table, CommandId::CoopTradeAnswer, {}) == RouteOutcome::Handled);
  CHECK(table.answers == std::vector{true, false});
  CHECK(routeCommand(table, CommandId::VersusAction, 1.0) == RouteOutcome::Invalid);
  table.held = true;
  CHECK(routeCommand(table, CommandId::VersusAction, std::string{"up"}) == RouteOutcome::Held);
  CHECK(table.actions.empty());
  CHECK(routeCommand(table, CommandId::CoopTradeAdd, std::string{"meat"}) ==
        RouteOutcome::Unrouted);
}

TEST_CASE("a port's command goes to the first of its parts that takes it now") {
  TradeTable trade;
  AnswerTable other;
  CHECK(routeToFirst(CommandId::CoopTradeAnswer, true, trade, other) == RouteOutcome::Handled);
  CHECK(trade.answers.empty());
  CHECK(other.answers == std::vector{true});
  trade.open = true;
  CHECK(routeToFirst(CommandId::CoopTradeAnswer, true, trade, other) == RouteOutcome::Handled);
  CHECK(trade.answers == std::vector{true});
  CHECK(other.answers.size() == 1);
  CHECK(routeToFirst(CommandId::CoopTradeCancel, {}, trade, other) == RouteOutcome::Unrouted);
}

} // namespace
} // namespace dwe::app
