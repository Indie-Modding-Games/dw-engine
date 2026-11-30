#include "player_run.hpp"

namespace dwe::app {

bool isPlayerRun(const Options& options) {
  return !options.contentGiven && !options.devAssets && !options.autotest && !options.control;
}

} // namespace dwe::app
