#pragma once

#include <ScriptGuardedWalk.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "script/WalkBudget.hpp"
#include "script/WalkPaths.hpp"
#include "script/WalkReports.hpp"

namespace dwe::formats::script::guarded_walk {

struct Frame {
  std::uint16_t script = 0;
  WalkableScript code;
};

// The kept walk of a routine from what a path knows.
struct Summary {
  Outcome outcome;
  std::vector<Reported> reported;
  std::set<RoutineId> entered; // the routines its walk tried to enter, with the kept walks it used
  std::set<RoutineId> enteredBeingWalked; // which of them were being walked when it was walked
};

// A routine and what the path into it knows.
struct SummaryKey {
  std::uint16_t script = 0;
  std::size_t instruction = 0;
  std::map<std::uint16_t, std::optional<bool>> known;
  bool othersClear = false;

  auto operator<=>(const SummaryKey&) const = default;
};

// The walk of walkSection: the routines, calls and instructions on every path.
class Walker {
public:
  Walker(ScriptLookup lookup, InstructionFilter filter, WalkOptions options)
      : lookup_(std::move(lookup)), filter_(std::move(filter)), options_(std::move(options)),
        budget_(options_) {}

  std::vector<GuardedInstruction> walk(std::uint16_t script, std::uint16_t section);

  Outcome walkSection(std::uint16_t script, std::uint16_t section, PathStates states);
  Outcome walkRoutine(const Frame& frame, std::size_t entry, PathStates states);
  Outcome walkList(const Frame& frame, const StatementList& statements, PathStates states);
  // Runs one instruction on every path: a call walks its routine once for all of them.
  Outcome walkInstruction(const Frame& frame, std::size_t index, PathStates states);
  [[nodiscard]] PathStates bounded(PathStates states) const {
    return budget_.bounded(std::move(states));
  }

private:
  std::optional<Outcome> walkFlow(const Frame& frame, const ListingInstruction& instruction,
                                  PathStates& states);
  Outcome summarized(const Frame& frame, const StructuredRoutine& routine, const ScriptPlace& place,
                     const PathStates& states);
  const Summary& summaryFor(const Frame& frame, const StructuredRoutine& routine,
                            const ScriptPlace& place, const SummaryKey& key);
  [[nodiscard]] std::set<RoutineId> beingWalked(const std::set<RoutineId>& routines) const;

  ScriptLookup lookup_;
  InstructionFilter filter_;
  WalkOptions options_;
  WalkBudget budget_;
  WalkReports reports_;
  std::map<SummaryKey, std::vector<Summary>> summaries_;
  std::vector<ScriptPlace> active_; // the routines being walked, against recursion
};

// The walk of each kind of structured statement: how its paths split, go down its arms and join
// again.
class StatementSteps {
public:
  StatementSteps(Walker& walker, const Frame& frame) : walker_(&walker), frame_(&frame) {}

  Outcome operator()(const RunStatement& run, PathStates states);
  Outcome operator()(const IfStatement& branch, PathStates states);
  Outcome operator()(const ChoiceStatement& choice, const PathStates& states);
  Outcome operator()(const LoopStatement& loop, const PathStates& states);
  Outcome operator()(const BreakStatement& leave, PathStates states);
  Outcome operator()(const TailCallStatement& call, PathStates states);
  Outcome operator()(const StateMachineStatement& machine, PathStates states);
  Outcome operator()(const SetStateStatement& next, const PathStates& states);

private:
  Walker* walker_;
  const Frame* frame_;
};

} // namespace dwe::formats::script::guarded_walk
