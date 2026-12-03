#pragma once

#include <cstdint>

namespace dwe::routing {

// What became of a UI command: no route takes it; a condition refused it; the UI's value did not
// convert to the handler's argument, which consumes it without calling the handler; a screen holds
// it (a talk keeps the pause menu shut); or the handler ran.
enum class RouteOutcome : std::uint8_t {
  Unrouted,
  Refused,
  Invalid,
  Held,
  Handled,
};

// Whether the command is done with; otherwise it goes on to the handlers that have no route yet.
[[nodiscard]] constexpr bool consumed(RouteOutcome outcome) {
  return outcome == RouteOutcome::Invalid || outcome == RouteOutcome::Held ||
         outcome == RouteOutcome::Handled;
}

} // namespace dwe::routing
