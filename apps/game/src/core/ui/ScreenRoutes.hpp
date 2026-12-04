#pragma once

#include <dwe/core/error.hpp>

namespace dwe::app {

// Adds each screen's routes through `to` (a router, or the game's session features, which take
// them out when the game ends), in order; stops at the first that fails (a command with a second
// handler).
template <class... Screens>
core::Result<void> addScreenRoutes(auto& to, Screens&... screens) {
  core::Result<void> added;
  ((added = added ? screens.addRoutes(to) : added), ...);
  return added;
}

} // namespace dwe::app
