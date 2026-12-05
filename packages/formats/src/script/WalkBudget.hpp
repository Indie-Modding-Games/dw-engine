#pragma once

#include <ScriptGuardedWalk.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>

#include "script/WalkPaths.hpp"

namespace dwe::formats::script::guarded_walk {

// How far a guarded walk may go: how many paths go on through a statement, how often a routine is
// walked in full and the monitor's deadline, with the monitor's counts.
class WalkBudget {
public:
  explicit WalkBudget(const WalkOptions& options)
      : maximumPaths_(options.maximumPaths), maximumRoutineWalks_(options.maximumRoutineWalks),
        monitor_(options.monitor) {}

  void count(std::size_t WalkMonitor::* counter) const;

  // Whether the monitor's deadline has passed; the clock is read once every DeadlineCheckSteps
  // calls.
  bool stopped();

  // The paths, or one path for them all if there are too many.
  [[nodiscard]] PathStates bounded(PathStates states) const;

  // Counts a walk of the routine; true once it was walked in full as often as it may be.
  bool walkedTooOften(const ScriptPlace& routine);

private:
  std::size_t maximumPaths_;
  std::size_t maximumRoutineWalks_;
  WalkMonitor* monitor_;
  std::size_t steps_ = 0; // statement lists walked, for the deadline
  std::map<std::pair<std::uint16_t, std::size_t>, std::size_t> walks_; // routine -> times walked
};

} // namespace dwe::formats::script::guarded_walk
