#include <TickScheduler.hpp>

#include <ranges>

namespace dwe::modules {

void TickScheduler::add(FeatureLifecycle& feature) {
  features_.push_back(&feature);
}

void TickScheduler::tick() {
  for (const TickPhase phase : TickPhases) {
    run(phase);
  }
}

void TickScheduler::present() {
  run(TickPhase::Present);
}

core::Result<void> TickScheduler::newGame() {
  for (FeatureLifecycle* feature : features_) {
    if (auto started = feature->onNewGame(); !started) {
      return started;
    }
  }
  return {};
}

core::Result<void> TickScheduler::load() {
  for (FeatureLifecycle* feature : features_) {
    if (auto loaded = feature->onLoad(); !loaded) {
      return loaded;
    }
  }
  return {};
}

void TickScheduler::shutdown() {
  for (FeatureLifecycle* feature : std::views::reverse(features_)) {
    feature->onShutdown();
  }
}

void TickScheduler::run(TickPhase phase) {
  for (FeatureLifecycle* feature : features_) {
    feature->onTick(phase);
  }
  if (phase == TickPhase::Events) {
    events_->drain();
  }
}

} // namespace dwe::modules
