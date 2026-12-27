#include <ControlName.hpp>
#include <ControlRebinding.hpp>
#include <RebindableActions.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <utility>
#include <variant>

namespace dwe::input {
namespace {

constexpr char ActionSeparator = ' ';
constexpr char ControlSeparator = ',';
constexpr char Assign = '=';

bool holds(const ActionMap& map, std::string_view action, const Binding& control) {
  return std::ranges::contains(map.bindings(action), control);
}

// The two share a control by default, and both hold this one: the same one still, or one they moved
// to together.
bool shareTogether(const ActionMap& defaults, const ActionMap& map, std::string_view first,
                   std::string_view second, const Binding& control) {
  const auto common = [&](const Binding& usual) {
    const bool moved = usual != control && (holds(map, first, usual) || holds(map, second, usual));
    return sideOf(usual) == sideOf(control) && holds(defaults, second, usual) && !moved;
  };
  return std::ranges::any_of(defaults.bindings(first), common);
}

void setSide(ActionMap& map, std::string_view action, ControlSide side,
             const std::vector<Binding>& controls) {
  const ControlSide other =
      side == ControlSide::Gamepad ? ControlSide::KeyboardMouse : ControlSide::Gamepad;
  const std::vector<Binding> kept = bindingsOf(map, action, other);
  map.clear(action);
  for (const std::vector<Binding>& list : {controls, kept}) {
    for (const Binding& control : list) {
      map.bind(action, control);
    }
  }
}

// The control goes first among the action's of its side, in place of the one that was.
void putFirst(ActionMap& map, std::string_view action, const Binding& control) {
  std::vector<Binding> controls = bindingsOf(map, action, sideOf(control));
  if (!std::ranges::contains(controls, control) && !controls.empty()) {
    controls.erase(controls.begin());
  }
  std::erase(controls, control);
  controls.insert(controls.begin(), control);
  setSide(map, action, sideOf(control), controls);
}

void exchange(ActionMap& map, std::string_view action, const Binding& one, const Binding& other) {
  std::vector<Binding> controls = bindingsOf(map, action, sideOf(one));
  for (Binding& control : controls) {
    control = control == one ? other : control == other ? one : control;
  }
  setSide(map, action, sideOf(one), controls);
}

std::vector<Binding> readControls(std::string_view text, ControlSide side) {
  std::vector<Binding> controls;
  for (const auto part : std::views::split(text, ControlSeparator)) {
    const std::optional<Binding> control = controlNamed(std::string_view{part});
    if (control && sideOf(*control) == side && !std::ranges::contains(controls, *control)) {
      controls.push_back(*control);
    }
  }
  return controls;
}

} // namespace

ControlSide sideOf(const Binding& binding) {
  return std::holds_alternative<KeyBinding>(binding) ||
                 std::holds_alternative<MouseBinding>(binding)
             ? ControlSide::KeyboardMouse
             : ControlSide::Gamepad;
}

std::vector<Binding> bindingsOf(const ActionMap& map, std::string_view action, ControlSide side) {
  std::vector<Binding> controls;
  std::ranges::copy_if(map.bindings(action), std::back_inserter(controls),
                       [side](const Binding& control) { return sideOf(control) == side; });
  return controls;
}

ControlRebinding::ControlRebinding() : defaults_{defaultActionMap()}, map_{defaults_} {}

std::vector<std::string> ControlRebinding::holdersOf(const ActionMap& map, std::string_view action,
                                                     const Binding& control) const {
  const ActionUse* use = actionUse(action);
  std::vector<std::string> holders;
  if (use == nullptr) {
    return holders;
  }
  for (const ActionUse& other : actionUses()) {
    const bool sameDirection = !use->direction.empty() && use->direction == other.direction;
    if (other.action != action && !sameDirection && use->places.meets(other.places) &&
        holds(map, other.action, control) &&
        !shareTogether(defaults_, map, action, other.action, control)) {
      holders.emplace_back(other.action);
    }
  }
  return holders;
}

std::vector<std::string> ControlRebinding::clashesOf(const ActionMap& map,
                                                     std::string_view action) const {
  std::vector<std::string> clashes;
  for (const Binding& control : map.bindings(action)) {
    std::ranges::copy(holdersOf(map, action, control), std::back_inserter(clashes));
  }
  return clashes;
}

std::optional<ActionMap> ControlRebinding::swapped(std::string_view action, const Binding& control,
                                                   std::vector<std::string>& holders) const {
  const std::vector<Binding> mine = bindingsOf(map_, action, sideOf(control));
  if (mine.empty()) {
    return std::nullopt;
  }
  ActionMap map = map_;
  exchange(map, action, mine.front(), control);
  putFirst(map, action, control);
  std::vector<std::string> moved{std::string{action}};
  // What clashes with an action that moved had one of the two controls: it moves with it.
  for (std::vector<std::string> next = holders; !next.empty();) {
    const std::string holder = std::move(next.back());
    next.pop_back();
    if (std::ranges::contains(moved, holder)) {
      continue;
    }
    if (!isRebindable(holder)) {
      return std::nullopt;
    }
    if (holds(map_, holder, control) && !std::ranges::contains(holders, holder)) {
      holders.push_back(holder);
    }
    exchange(map, holder, mine.front(), control);
    moved.push_back(holder);
    std::ranges::copy(clashesOf(map, holder), std::back_inserter(next));
  }
  const auto clear = [&](std::string_view changed) { return clashesOf(map, changed).empty(); };
  return std::ranges::all_of(moved, clear) ? std::optional{std::move(map)} : std::nullopt;
}

RebindOutcome ControlRebinding::rebind(std::string_view action, const Binding& control, bool swap) {
  if (!isRebindable(action)) {
    return {.kind = RebindOutcome::Kind::Kept};
  }
  RebindOutcome outcome{.holders = holdersOf(map_, action, control)};
  if (outcome.holders.empty()) {
    putFirst(map_, action, control);
    return outcome;
  }
  if (!std::ranges::all_of(outcome.holders, isRebindable)) {
    outcome.kind = RebindOutcome::Kind::Kept;
    return outcome;
  }
  std::optional<ActionMap> exchanged = swapped(action, control, outcome.holders);
  outcome.swappable = exchanged.has_value();
  if (swap && exchanged) {
    map_ = std::move(*exchanged);
  } else {
    outcome.kind = RebindOutcome::Kind::Taken;
  }
  return outcome;
}

void ControlRebinding::reset(std::string_view action) {
  std::vector<std::string> pending{std::string{action}};
  while (!pending.empty()) {
    const std::string next = std::move(pending.back());
    pending.pop_back();
    if (!isRebindable(next)) {
      continue;
    }
    map_.clear(next);
    for (const Binding& control : defaults_.bindings(next)) {
      map_.bind(next, control);
    }
    std::ranges::copy_if(clashesOf(map_, next), std::back_inserter(pending),
                         [this](const std::string& other) { return changed(other); });
  }
}

void ControlRebinding::resetAll() {
  map_ = defaults_;
}

bool ControlRebinding::changed(std::string_view action) const {
  return std::ranges::any_of(
      std::array{ControlSide::KeyboardMouse, ControlSide::Gamepad}, [&](ControlSide side) {
        return bindingsOf(map_, action, side) != bindingsOf(defaults_, action, side);
      });
}

bool ControlRebinding::anyChanged() const {
  return std::ranges::any_of(actionUses(),
                             [this](const ActionUse& use) { return changed(use.action); });
}

std::string ControlRebinding::changes(ControlSide side) const {
  std::string text;
  for (const ActionUse& use : actionUses()) {
    const std::vector<Binding> controls = bindingsOf(map_, use.action, side);
    if (controls == bindingsOf(defaults_, use.action, side)) {
      continue;
    }
    if (!text.empty()) {
      text += ActionSeparator;
    }
    text.append(use.action);
    for (std::size_t at = 0; at < controls.size(); ++at) {
      text += at == 0 ? Assign : ControlSeparator;
      text += controlName(controls[at]);
    }
  }
  return text;
}

void ControlRebinding::apply(ControlSide side, std::string_view changes) {
  for (const auto part : std::views::split(changes, ActionSeparator)) {
    const std::string_view change{part};
    const std::size_t assign = change.find(Assign);
    if (assign == std::string_view::npos || !isRebindable(change.substr(0, assign))) {
      continue;
    }
    const std::vector<Binding> controls = readControls(change.substr(assign + 1), side);
    if (!controls.empty()) {
      setSide(map_, change.substr(0, assign), side, controls);
    }
  }
  settle();
}

void ControlRebinding::settle() {
  for (const ActionUse& use : actionUses()) {
    if (changed(use.action) && !clashesOf(map_, use.action).empty()) {
      reset(use.action);
    }
  }
}

} // namespace dwe::input
