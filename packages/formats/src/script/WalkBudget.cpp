#include "script/WalkBudget.hpp"

#include <chrono>

namespace dwe::formats::script::guarded_walk {

namespace {

constexpr std::size_t DeadlineCheckSteps = 1024;

} // namespace

void WalkBudget::count(std::size_t WalkMonitor::* counter) const {
  if (monitor_ != nullptr) {
    ++(monitor_->*counter);
  }
}

bool WalkBudget::stopped() {
  if (monitor_ == nullptr || !monitor_->deadline) {
    return false;
  }
  if (!monitor_->stopped && ++steps_ % DeadlineCheckSteps == 0) {
    monitor_->stopped = std::chrono::steady_clock::now() > *monitor_->deadline;
  }
  return monitor_->stopped;
}

PathStates WalkBudget::bounded(PathStates states) const {
  if (states.size() <= maximumPaths_) {
    return states;
  }
  count(&WalkMonitor::merges);
  return {merged(states)};
}

bool WalkBudget::walkedTooOften(const ScriptPlace& routine) {
  return ++walks_[{routine.script, routine.instruction}] > maximumRoutineWalks_;
}

} // namespace dwe::formats::script::guarded_walk
