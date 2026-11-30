#pragma once

#include "options.hpp"

namespace dwe::app {

// Whether this is a player's run: no autotest, control channel, dev assets or --content.
[[nodiscard]] bool isPlayerRun(const Options& options);

} // namespace dwe::app
