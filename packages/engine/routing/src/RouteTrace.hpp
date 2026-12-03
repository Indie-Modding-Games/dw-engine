#pragma once

#include <RouteOutcome.hpp>
#include <dwe/ui/ui.hpp>

namespace dwe::routing {

// Sees every command the router dispatches and what became of it: the autotest and the oracle
// record them (CommandTrace).
class RouteTrace {
public:
  RouteTrace() = default;
  virtual ~RouteTrace() = default;
  RouteTrace(const RouteTrace&) = delete;
  RouteTrace& operator=(const RouteTrace&) = delete;
  RouteTrace(RouteTrace&&) = delete;
  RouteTrace& operator=(RouteTrace&&) = delete;

  virtual void routed(const ui::UiCommand& command, RouteOutcome outcome) = 0;
};

} // namespace dwe::routing
