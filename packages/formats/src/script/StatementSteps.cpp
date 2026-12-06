#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <utility>

#include "script/GuardedWalker.hpp"
#include "script/WalkTriggers.hpp"

namespace dwe::formats::script::guarded_walk {

namespace {

// The guard lengths of the paths before a decision: where its term goes in each.
std::set<std::size_t> positionsOf(const PathStates& states) {
  std::set<std::size_t> positions;
  for (const PathState& state : states) {
    positions.insert(state.guard.terms.size());
  }
  return positions;
}

} // namespace

Outcome StatementSteps::operator()(const RunStatement& run, PathStates states) {
  Outcome total;
  for (std::size_t index = run.first; index < run.first + run.count && !states.empty(); ++index) {
    Outcome step = walker_->walkInstruction(*frame_, index, std::move(states));
    states = walker_->bounded(unique(std::move(step.next)));
    step.next.clear();
    total.absorb(std::move(step));
  }
  total.next = std::move(states);
  return total;
}

// The paths whose tests give an arm go down it; the others go down both, each with the term of
// the arm.
Outcome StatementSteps::operator()(const IfStatement& branch, PathStates states) {
  const ScriptPlace place{.script = frame_->script, .instruction = branch.condition.instruction};
  const auto tests = testsBefore(frame_->code.listing->instructions[branch.condition.instruction],
                                 branch.condition.entry);
  PathStates whenTrue;
  PathStates whenFalse;
  std::set<std::size_t> positions;
  for (PathState& state : states) {
    if (const auto known = knownResult(tests, state)) {
      (*known ? whenTrue : whenFalse).push_back(std::move(state));
      continue;
    }
    positions.insert(state.guard.terms.size());
    PathState otherwise = state;
    state.guard.terms.push_back({BranchTerm{.place = place, .tests = tests, .holds = true}});
    otherwise.guard.terms.push_back({BranchTerm{.place = place, .tests = tests, .holds = false}});
    whenTrue.push_back(std::move(state));
    whenFalse.push_back(std::move(otherwise));
  }
  Outcome outcome = walker_->walkList(*frame_, branch.whenTrue, std::move(whenTrue));
  outcome.absorb(walker_->walkList(*frame_, branch.whenFalse, std::move(whenFalse)));
  joinOutcome(outcome, place, positions, 2);
  return outcome;
}

Outcome StatementSteps::operator()(const ChoiceStatement& choice, const PathStates& states) {
  const ScriptPlace place{.script = frame_->script, .instruction = choice.instruction};
  const bool selection =
      frame_->code.listing->instructions[choice.instruction].role == FlowRole::Selection;
  Outcome outcome;
  for (std::size_t arm = 0; arm < choice.arms.size(); ++arm) {
    PathStates taken = states;
    for (PathState& state : taken) {
      state.guard.terms.push_back({ChoiceTerm{.place = place, .arm = arm, .selection = selection}});
    }
    outcome.absorb(walker_->walkList(*frame_, choice.arms[arm], std::move(taken)));
  }
  joinOutcome(outcome, place, positionsOf(states), choice.arms.size());
  return outcome;
}

// A loop's body is walked once, its paths unstructured. After it come the paths that broke out:
// with the decisions they had before the loop, and unstructured if they were before it or took a
// decision inside it. Paths with as many decisions before the loop, and alike unstructured, are
// walked together.
Outcome StatementSteps::operator()(const LoopStatement& loop, const PathStates& states) {
  std::map<std::pair<std::size_t, bool>, PathStates> byDecisions;
  for (const PathState& state : states) {
    PathState inside = state;
    inside.guard.unstructured = true;
    byDecisions[{state.guard.terms.size(), state.guard.unstructured}].push_back(std::move(inside));
  }
  Outcome total;
  for (auto& [group, inside] : byDecisions) {
    const auto [decisions, wasUnstructured] = group;
    Outcome body = walker_->walkList(*frame_, loop.body, std::move(inside));
    std::ranges::move(body.returned, std::back_inserter(total.returned));
    for (PathState& left : body.broke) {
      const bool decidedInside = left.guard.terms.size() > decisions;
      left.guard.terms.resize(decisions);
      left.guard.unstructured = wasUnstructured || decidedInside;
      appendUnique(total.next, std::move(left));
    }
  }
  return total;
}

Outcome StatementSteps::operator()(const BreakStatement& /*leave*/, PathStates states) {
  return {.next = {}, .returned = {}, .broke = std::move(states)};
}

Outcome StatementSteps::operator()(const TailCallStatement& call, PathStates states) {
  return walker_->walkRoutine(*frame_, call.instruction, std::move(states));
}

// Every state runs once, unstructured; a state's end chooses the next one, so no path leaves but
// by an exit.
Outcome StatementSteps::operator()(const StateMachineStatement& machine, PathStates states) {
  for (PathState& state : states) {
    state.guard.unstructured = true;
  }
  Outcome total;
  for (const MachineState& machineState : machine.states) {
    Outcome outcome = walker_->walkList(*frame_, machineState.body, states);
    std::ranges::move(outcome.returned, std::back_inserter(total.returned));
  }
  return total;
}

Outcome StatementSteps::operator()(const SetStateStatement& /*next*/,
                                   const PathStates& /*states*/) {
  return {};
}

} // namespace dwe::formats::script::guarded_walk
