#include "script/WalkPaths.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>
#include <variant>

namespace dwe::formats::script::guarded_walk {

namespace {

// The place of the decision a term is about; nothing for a recursion or a forget, which are no
// decision of a statement.
const ScriptPlace* placeOf(const GuardTerm& term) {
  if (const auto* branch = std::get_if<BranchTerm>(&term.decision)) {
    return &branch->place;
  }
  if (const auto* choice = std::get_if<ChoiceTerm>(&term.decision)) {
    return &choice->place;
  }
  return nullptr;
}

// Whether the term at `position` of a path's guard is about the decision at `place`.
bool decidedAt(const PathState& state, std::size_t position, const ScriptPlace& place) {
  if (state.guard.terms.size() <= position) {
    return false;
  }
  const ScriptPlace* at = placeOf(state.guard.terms[position]);
  return at != nullptr && *at == place;
}

// Which arm of the decision at `position` a path took: `holds` of an IF, the arm of a choice.
std::size_t armOf(const GuardTerm& term) {
  if (const auto* branch = std::get_if<BranchTerm>(&term.decision)) {
    return branch->holds ? 1 : 0;
  }
  if (const auto* choice = std::get_if<ChoiceTerm>(&term.decision)) {
    return choice->arm;
  }
  return 0;
}

PathState without(PathState state, std::size_t position) {
  state.guard.terms.erase(state.guard.terms.begin() + static_cast<std::ptrdiff_t>(position));
  return state;
}

// A path with the decision's term taken out, and the arms the paths like it took.
using ArmGroup = std::pair<PathState, std::vector<bool>>;

void noteArm(std::vector<ArmGroup>& groups, const PathState& state, std::size_t position,
             std::size_t arms) {
  const std::size_t arm = armOf(state.guard.terms[position]);
  PathState stripped = without(state, position);
  auto group = std::ranges::find(groups, stripped, &ArmGroup::first);
  if (group == groups.end()) {
    groups.emplace_back(std::move(stripped), std::vector<bool>(arms, false));
    group = groups.end() - 1;
  }
  if (arm < arms) {
    group->second[arm] = true;
  }
}

// The paths after a decision at `place` with `arms` arms, whose term is at `position` of the paths'
// guards: paths that are the same but for that term, and that took every arm, become one path
// without it.
PathStates joinArms(PathStates states, const ScriptPlace& place, std::size_t position,
                    std::size_t arms) {
  std::vector<ArmGroup> groups;
  PathStates result;
  for (PathState& state : states) {
    if (decidedAt(state, position, place)) {
      noteArm(groups, state, position, arms);
    }
    appendUnique(result, std::move(state));
  }
  for (auto& [stripped, taken] : groups) {
    if (!std::ranges::all_of(taken, std::identity{})) {
      continue;
    }
    std::erase_if(result, [&](const PathState& state) {
      return decidedAt(state, position, place) && without(state, position) == stripped;
    });
    appendUnique(result, std::move(stripped));
  }
  return result;
}

} // namespace

std::optional<bool> PathState::trigger(std::uint16_t number) const {
  if (std::ranges::contains(TriggersOfTheFrame, number)) {
    return std::nullopt;
  }
  if (const auto found = known.find(number); found != known.end()) {
    return found->second;
  }
  return othersClear ? std::optional{false} : std::nullopt;
}

void Outcome::absorb(Outcome other) {
  std::ranges::move(other.next, std::back_inserter(next));
  std::ranges::move(other.returned, std::back_inserter(returned));
  std::ranges::move(other.broke, std::back_inserter(broke));
}

void appendUnique(PathStates& states, PathState state) {
  if (!std::ranges::contains(states, state)) {
    states.push_back(std::move(state));
  }
}

PathStates unique(PathStates states) {
  PathStates result;
  for (PathState& state : states) {
    appendUnique(result, std::move(state));
  }
  return result;
}

PathState composed(const PathState& caller, const PathState& inside) {
  PathState result = caller;
  std::ranges::copy(inside.guard.terms, std::back_inserter(result.guard.terms));
  std::ranges::copy(inside.effects, std::back_inserter(result.effects));
  result.known = inside.known;
  result.othersClear = inside.othersClear;
  result.guard.unstructured = caller.guard.unstructured || inside.guard.unstructured;
  return result;
}

void joinOutcome(Outcome& outcome, const ScriptPlace& place, const std::set<std::size_t>& positions,
                 std::size_t arms) {
  for (const std::size_t position : positions) {
    outcome.next = joinArms(std::move(outcome.next), place, position, arms);
    outcome.returned = joinArms(std::move(outcome.returned), place, position, arms);
    outcome.broke = joinArms(std::move(outcome.broke), place, position, arms);
  }
}

PathState merged(const PathStates& states) {
  PathState result = states.front();
  std::set<std::uint16_t> named;
  for (const PathState& state : states) {
    for (const auto& entry : state.known) {
      named.insert(entry.first);
    }
  }
  for (const PathState& state : states) {
    result.guard.terms.erase(std::ranges::mismatch(result.guard.terms, state.guard.terms).in1,
                             result.guard.terms.end());
    result.effects.erase(std::ranges::mismatch(result.effects, state.effects).in1,
                         result.effects.end());
  }
  std::map<std::uint16_t, std::optional<bool>> known;
  for (const std::uint16_t trigger : named) {
    const std::optional<bool> value = result.trigger(trigger);
    const bool agreed = std::ranges::all_of(
        states, [&](const PathState& state) { return state.trigger(trigger) == value; });
    known[trigger] = agreed ? value : std::nullopt;
  }
  result.known = std::move(known);
  result.othersClear = std::ranges::all_of(states, &PathState::othersClear);
  result.guard.unstructured = true;
  return result;
}

PathStates cutShort(const ScriptPlace& routine, PathStates states) {
  for (PathState& state : states) {
    state.guard.terms.push_back({RecursionTerm{.routine = routine}});
    state.known.clear();
    state.othersClear = false;
  }
  return unique(std::move(states));
}

PathStates forgotten(const ScriptPlace& place, const std::vector<std::uint16_t>& triggers,
                     PathStates states) {
  for (PathState& state : states) {
    state.guard.terms.push_back({ForgetTerm{.place = place, .triggers = triggers}});
    if (triggers.empty()) {
      state.known.clear();
      state.othersClear = false;
      continue;
    }
    for (const std::uint16_t trigger : triggers) {
      state.known[trigger] = std::nullopt;
    }
  }
  return unique(std::move(states));
}

void writeTrigger(PathStates& states, std::uint16_t trigger, bool set) {
  for (PathState& state : states) {
    state.known[trigger] = set;
    state.effects.push_back({.trigger = trigger, .set = set});
  }
}

} // namespace dwe::formats::script::guarded_walk
