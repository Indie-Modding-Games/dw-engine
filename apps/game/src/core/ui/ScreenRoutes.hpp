#pragma once

#include <CommandRouter.hpp>
#include <dwe/core/error.hpp>

namespace dwe::app {

// Adds each screen's routes to the router, in order; stops at the first that fails (a command
// with a second handler).
template <class... Screens>
core::Result<void> addScreenRoutes(routing::CommandRouter& router, Screens&... screens) {
  core::Result<void> added;
  ((added = added ? screens.addRoutes(router) : added), ...);
  return added;
}

} // namespace dwe::app
