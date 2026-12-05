#pragma once

#include <ScriptGuardedWalk.hpp>

#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "script/WalkPaths.hpp"

namespace dwe::formats::script::guarded_walk {

using RoutineId = std::pair<std::uint16_t, std::size_t>; // a routine's script and first instruction

// An instruction the filter took on a summarized routine's walk, and the path there.
struct Reported {
  ScriptPlace place;
  PathState state;

  bool operator==(const Reported&) const = default;
};

// Where a guarded walk's reports go: the instructions it found or, while a routine is summarized,
// the capture of that routine's walk with the routines it entered.
class WalkReports {
public:
  struct Capture {
    std::vector<Reported>* reported = nullptr;
    std::set<RoutineId>* entered = nullptr;
  };

  void report(const ScriptPlace& place, const PathState& state);
  void noteEntered(const ScriptPlace& routine);
  void noteEntered(const std::set<RoutineId>& routines);

  // Sends the reports to `capture` from now on; gives the capture they went to before.
  Capture redirect(Capture capture) { return std::exchange(capture_, capture); }

  std::vector<GuardedInstruction> takeFound() { return std::move(found_); }

private:
  Capture capture_;
  std::vector<GuardedInstruction> found_;
};

} // namespace dwe::formats::script::guarded_walk
