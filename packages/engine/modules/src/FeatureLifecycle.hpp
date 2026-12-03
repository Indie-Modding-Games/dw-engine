#pragma once

#include <TickPhase.hpp>
#include <dwe/core/error.hpp>

namespace dwe::modules {

// The hooks a feature implements for the life of a game, the ones it uses: the TickScheduler calls
// them in the order the composition root added the features (onShutdown in the reverse order).
class FeatureLifecycle {
public:
  FeatureLifecycle() = default;
  virtual ~FeatureLifecycle() = default;
  FeatureLifecycle(const FeatureLifecycle&) = delete;
  FeatureLifecycle& operator=(const FeatureLifecycle&) = delete;
  FeatureLifecycle(FeatureLifecycle&&) = delete;
  FeatureLifecycle& operator=(FeatureLifecycle&&) = delete;

  virtual core::Result<void> onNewGame() { return {}; }
  virtual core::Result<void> onLoad() { return {}; }
  virtual void onTick(TickPhase /*phase*/) {}
  virtual void onShutdown() {}
};

} // namespace dwe::modules
