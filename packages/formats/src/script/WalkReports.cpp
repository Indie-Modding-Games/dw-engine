#include "script/WalkReports.hpp"

#include <algorithm>

namespace dwe::formats::script::guarded_walk {

void WalkReports::report(const ScriptPlace& place, const PathState& state) {
  if (capture_.reported != nullptr) {
    Reported reported{.place = place, .state = state};
    if (!std::ranges::contains(*capture_.reported, reported)) {
      capture_.reported->push_back(std::move(reported));
    }
    return;
  }
  GuardedInstruction found{
      .place = place, .guard = state.guard, .effects = state.effects, .state = {}};
  for (const auto& [trigger, set] : state.known) {
    if (set) {
      found.state.push_back({.trigger = trigger, .set = *set});
    }
  }
  if (!std::ranges::contains(found_, found)) {
    found_.push_back(std::move(found));
  }
}

void WalkReports::noteEntered(const ScriptPlace& routine) {
  if (capture_.entered != nullptr) {
    capture_.entered->insert({routine.script, routine.instruction});
  }
}

void WalkReports::noteEntered(const std::set<RoutineId>& routines) {
  if (capture_.entered != nullptr) {
    capture_.entered->insert(routines.begin(), routines.end());
  }
}

} // namespace dwe::formats::script::guarded_walk
