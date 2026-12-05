#include <ScriptGuardedWalk.hpp>

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>
#include <variant>

#include "script/GuardedWalker.hpp"
#include "script/WalkTriggers.hpp"

namespace dwe::formats::script {

namespace guarded_walk {

namespace {

// After a call: the paths that returned go on after it.
Outcome afterCall(Outcome called) {
  std::ranges::move(called.returned, std::back_inserter(called.next));
  return {.next = std::move(called.next), .returned = {}, .broke = {}};
}

} // namespace

std::vector<GuardedInstruction> Walker::walk(std::uint16_t script, std::uint16_t section) {
  PathState start;
  for (const TriggerEffect& trigger : options_.knownTriggers) {
    start.known[trigger.trigger] = trigger.set;
  }
  start.othersClear = options_.othersClear;
  walkSection(script, section, {std::move(start)});
  return reports_.takeFound();
}

Outcome Walker::walkSection(std::uint16_t script, std::uint16_t section, PathStates states) {
  const auto code = lookup_(script);
  if (!code || code->listing == nullptr || code->structured == nullptr) {
    return {};
  }
  const auto entry = std::ranges::find(code->listing->sections, section, &ListingSection::id);
  const auto index =
      entry != code->listing->sections.end() ? code->listing->indexAt(entry->entry) : std::nullopt;
  if (!index) {
    return {};
  }
  return walkRoutine({.script = script, .code = *code}, *index, std::move(states));
}

Outcome Walker::walkRoutine(const Frame& frame, std::size_t entry, PathStates states) {
  const auto& routines = frame.code.structured->routines;
  const auto routine = std::ranges::find(routines, entry, &StructuredRoutine::instruction);
  const ScriptPlace place{.script = frame.script, .instruction = entry};
  if (routine == routines.end() || states.empty()) {
    return {};
  }
  reports_.noteEntered(place);
  if (std::ranges::contains(active_, place)) {
    budget_.count(&WalkMonitor::recursionCuts);
    return {.next = {}, .returned = cutShort(place, std::move(states)), .broke = {}};
  }
  if (budget_.walkedTooOften(place)) {
    budget_.count(&WalkMonitor::summarizedCalls);
    return summarized(frame, *routine, place, states);
  }
  active_.push_back(place);
  Outcome outcome = walkList(frame, routine->body, std::move(states));
  active_.pop_back();
  return outcome;
}

Outcome Walker::walkList(const Frame& frame, const StatementList& statements, PathStates states) {
  Outcome total;
  StatementSteps steps{*this, frame};
  for (const Statement& statement : statements) {
    if (states.empty() || budget_.stopped()) {
      break;
    }
    Outcome outcome =
        std::visit([&steps, &states](const auto& node) { return steps(node, std::move(states)); },
                   statement.node);
    states = bounded(std::move(outcome.next));
    outcome.next.clear();
    total.absorb(std::move(outcome));
  }
  total.next = std::move(states);
  total.returned = bounded(unique(std::move(total.returned)));
  total.broke = bounded(unique(std::move(total.broke)));
  return total;
}

Outcome Walker::walkInstruction(const Frame& frame, std::size_t index, PathStates states) {
  const ListingInstruction& instruction = frame.code.listing->instructions[index];
  const ScriptPlace place{.script = frame.script, .instruction = index};
  if (filter_(instruction)) {
    for (const PathState& state : states) {
      reports_.report(place, state);
    }
  }
  if (auto flow = walkFlow(frame, instruction, states)) {
    return std::move(*flow);
  }
  if (const auto written = triggersWrittenBy(instruction)) {
    return {.next = forgotten(place, *written, std::move(states)), .returned = {}, .broke = {}};
  }
  const bool set = instruction.op == SetTriggerOp;
  const auto number = instruction.argument(TriggerOperand);
  if ((set || instruction.op == UnsetTriggerOp) && number) {
    writeTrigger(states, static_cast<std::uint16_t>(*number), set);
  }
  return {.next = std::move(states), .returned = {}, .broke = {}};
}

// Where the paths go after an instruction that leaves the run: a call, a jump, a return or an end;
// nothing for any other instruction.
std::optional<Outcome> Walker::walkFlow(const Frame& frame, const ListingInstruction& instruction,
                                        PathStates& states) {
  switch (instruction.role) {
  case FlowRole::Call: {
    const auto target = instruction.targets.empty()
                            ? std::nullopt
                            : frame.code.listing->indexAt(instruction.targets.front());
    return target ? afterCall(walkRoutine(frame, *target, std::move(states))) : Outcome{};
  }
  case FlowRole::FileCall:
    if (!instruction.reference) {
      return Outcome{};
    }
    return afterCall(walkSection(instruction.reference->script, instruction.reference->section,
                                 std::move(states)));
  case FlowRole::FileJump:
    if (!instruction.reference) {
      return Outcome{};
    }
    return Outcome{.next = {},
                   .returned = walkSection(instruction.reference->script,
                                           instruction.reference->section, std::move(states))
                                   .returned,
                   .broke = {}};
  case FlowRole::Return:
    return Outcome{.next = {}, .returned = std::move(states), .broke = {}};
  case FlowRole::EndSection:
  case FlowRole::EndScript:
  case FlowRole::MapChange:
  case FlowRole::Data:
    return Outcome{};
  default:
    return std::nullopt;
  }
}

// A routine walked too often. Each path goes through the walk of the routine from what it knows,
// which is done once for all the paths that know the same and put after each of them: what a full
// walk of that path gives, since the walk of a routine depends on its path only by what the path
// knows and by which routines are being walked, which the recursion check leaves out. So a walk
// is kept with the routines it tried to enter, and used again only where the same ones of them
// are being walked: a routine that calls itself, as a loop does, is cut the same way on every
// use.
Outcome Walker::summarized(const Frame& frame, const StructuredRoutine& routine,
                           const ScriptPlace& place, const PathStates& states) {
  Outcome total;
  for (const PathState& caller : states) {
    const SummaryKey key{.script = place.script,
                         .instruction = place.instruction,
                         .known = caller.known,
                         .othersClear = caller.othersClear};
    const Summary& used = summaryFor(frame, routine, place, key);
    reports_.noteEntered(used.entered);
    for (const Reported& inside : used.reported) {
      reports_.report(inside.place, composed(caller, inside.state));
    }
    const auto after = [&caller](const PathStates& inside, PathStates& into) {
      for (const PathState& state : inside) {
        appendUnique(into, composed(caller, state));
      }
    };
    after(used.outcome.next, total.next);
    after(used.outcome.returned, total.returned);
    after(used.outcome.broke, total.broke);
  }
  return total;
}

// The kept walk of a routine from what a path knows, for the routines being walked now; walked if
// there is none.
const Summary& Walker::summaryFor(const Frame& frame, const StructuredRoutine& routine,
                                  const ScriptPlace& place, const SummaryKey& key) {
  const std::vector<Summary>& kept = summaries_[key];
  const auto fits = std::ranges::find_if(kept, [this](const Summary& summary) {
    return beingWalked(summary.entered) == summary.enteredBeingWalked;
  });
  if (fits != kept.end()) {
    return *fits;
  }
  PathState start;
  start.known = key.known;
  start.othersClear = key.othersClear;
  std::vector<Reported> reported;
  std::set<RoutineId> entered;
  const WalkReports::Capture outer =
      reports_.redirect({.reported = &reported, .entered = &entered});
  budget_.count(&WalkMonitor::summaryWalks);
  active_.push_back(place);
  Outcome outcome = walkList(frame, routine.body, {std::move(start)});
  active_.pop_back();
  reports_.redirect(outer);
  std::set<RoutineId> enteredBeingWalked = beingWalked(entered);
  // The walk may have kept other routines' walks, so the vector is looked up again.
  std::vector<Summary>& into = summaries_[key];
  into.push_back({.outcome = std::move(outcome),
                  .reported = std::move(reported),
                  .entered = std::move(entered),
                  .enteredBeingWalked = std::move(enteredBeingWalked)});
  return into.back();
}

// Which of these routines are being walked.
std::set<RoutineId> Walker::beingWalked(const std::set<RoutineId>& routines) const {
  std::set<RoutineId> walked;
  for (const ScriptPlace& place : active_) {
    if (routines.contains({place.script, place.instruction})) {
      walked.insert({place.script, place.instruction});
    }
  }
  return walked;
}

} // namespace guarded_walk

std::vector<GuardedInstruction> walkSection(std::uint16_t script, std::uint16_t section,
                                            const ScriptLookup& lookup,
                                            const InstructionFilter& filter,
                                            const WalkOptions& options) {
  return guarded_walk::Walker{lookup, filter, options}.walk(script, section);
}

} // namespace dwe::formats::script
