#pragma once

#include <TickScheduler.hpp>
#include <dwe/session/session_system.hpp>

namespace dwe::app {

// The features' lifecycle as one of the session's systems: a new game and a loaded save reach
// every feature the scheduler holds (FeatureLifecycle::onNewGame, onLoad), in its order.
class SessionLifecycle final : public session::SessionSystem {
public:
  explicit SessionLifecycle(modules::TickScheduler& scheduler) : scheduler_(&scheduler) {}

  core::Result<void> startNewGame(session::GameSession& session) override;
  void afterLoad(session::GameSession& session) override;

private:
  modules::TickScheduler* scheduler_;
};

} // namespace dwe::app
