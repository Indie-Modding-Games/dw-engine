#pragma once

#include <CommandId.hpp>
#include <RouteOutcome.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

namespace dwe::app {

// A controller's route table asked by a port instead of the router: the co-op, online, versus and
// battle parts each keep their table and the port that stands for them runs it. As in the router,
// a hold runs before a handler.
namespace route_run {

[[nodiscard]] constexpr std::uint16_t numberOf(contract::CommandId id) {
  return static_cast<std::uint16_t>(std::to_underlying(id));
}

template <class Row>
inline constexpr bool IsHold = std::remove_cvref_t<Row>::Kind == routing::RouteKind::Hold;

// The handler row's run, while no row before it took the command.
template <class Row, class Controller>
void runHandler(const Row& row, Controller& controller, std::uint16_t command,
                const ui::UiValue& value, routing::RouteOutcome& outcome) {
  if constexpr (!IsHold<Row>) {
    if (outcome == routing::RouteOutcome::Unrouted && row.Command == command) {
      outcome = row.invoke(controller, value);
    }
  }
}

} // namespace route_run

// Whether the controller's table has a row for the command, whatever its conditions.
template <routing::RouteController C>
[[nodiscard]] constexpr bool routeHas(contract::CommandId id) {
  return std::apply(
      [&](const auto&... row) { return ((row.Command == route_run::numberOf(id)) || ...); },
      C::routes());
}

// Whether a row of the controller's table takes the command now: a handler or a hold whose
// conditions allow it.
template <routing::RouteController C>
[[nodiscard]] bool routeTakes(const C& controller, contract::CommandId id) {
  return std::apply(
      [&](const auto&... row) {
        return ((row.Command == route_run::numberOf(id) && row.allows(controller)) || ...);
      },
      C::routes());
}

// Runs the controller's row for the command: a hold that allows it holds it, else the handler runs
// if its conditions allow it. Unrouted when the table has no row for it.
template <routing::RouteController C>
routing::RouteOutcome routeCommand(C& controller, contract::CommandId id,
                                   const ui::UiValue& value) {
  const auto command = route_run::numberOf(id);
  const auto table = C::routes();
  const bool held = std::apply(
      [&](const auto&... row) {
        return ((route_run::IsHold<decltype(row)> && row.Command == command &&
                 row.allows(controller)) ||
                ...);
      },
      table);
  if (held) {
    return routing::RouteOutcome::Held;
  }
  routing::RouteOutcome outcome = routing::RouteOutcome::Unrouted;
  std::apply(
      [&](const auto&... row) {
        (route_run::runHandler(row, controller, command, value, outcome), ...);
      },
      table);
  return outcome;
}

// Runs the command on the first of the controllers whose table takes it now; Unrouted when none
// does.
template <routing::RouteController... Controllers>
routing::RouteOutcome routeToFirst(contract::CommandId id, const ui::UiValue& value,
                                   Controllers&... controllers) {
  routing::RouteOutcome outcome = routing::RouteOutcome::Unrouted;
  const auto run = [&](auto& controller) {
    if (outcome == routing::RouteOutcome::Unrouted && routeTakes(controller, id)) {
      outcome = routeCommand(controller, id, value);
    }
  };
  (run(controllers), ...);
  return outcome;
}

} // namespace dwe::app
