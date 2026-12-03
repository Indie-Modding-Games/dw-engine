#include "SessionLifecycle.hpp"

#include <dwe/core/log.hpp>

namespace dwe::app {

core::Result<void> SessionLifecycle::startNewGame(session::GameSession& /*session*/) {
  return scheduler_->newGame();
}

void SessionLifecycle::afterLoad(session::GameSession& /*session*/) {
  if (auto loaded = scheduler_->load(); !loaded) {
    core::logError("composition: a feature could not take the loaded save: {}",
                   loaded.error().message);
  }
}

} // namespace dwe::app
