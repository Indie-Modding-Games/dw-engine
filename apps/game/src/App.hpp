#pragma once

#include "options.hpp"

namespace dwe::app {

// The game's run: opens its core (the platform, the window, the content and the UI), builds the
// game on it, runs the loop and closes it all; the process's exit code.
class App {
public:
  [[nodiscard]] static int run(const Options& requested);
};

} // namespace dwe::app
