#pragma once

#include <EventBus.hpp>
#include <FeatureLifecycle.hpp>
#include <dwe/core/error.hpp>

#include <vector>

namespace dwe::modules {

// Runs the game loop's phases over the features in the order the composition root added them, so
// the order is written in one place (Composition.cpp) instead of in the loop. Each phase ends by
// delivering the domain events published so far, so an event published in a phase is handled
// before the next phase of the same tick starts.
class TickScheduler {
public:
  explicit TickScheduler(EventBus& events) : events_(&events) {}

  void add(FeatureLifecycle& feature);

  // One fixed tick: Input, Network, Simulation and Events.
  void tick();
  // Once per drawn frame, after the ticks: Present.
  void present();

  // Stops at the first feature that fails and returns its error.
  core::Result<void> newGame();
  core::Result<void> load();
  void shutdown();

private:
  void run(TickPhase phase);

  EventBus* events_;
  std::vector<FeatureLifecycle*> features_;
};

} // namespace dwe::modules
