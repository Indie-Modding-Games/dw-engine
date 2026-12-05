#pragma once

#include <ScriptGuardedWalk.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

// The paths of a guarded walk (ScriptGuardedWalk.hpp): what each knows on its way, where they go
// when a statement ends, and how the arms of a decision join again.
namespace dwe::formats::script::guarded_walk {

// Triggers the game writes between frames, while a section runs (main.c: gameLoop runs
// tournament.c: updateTournamentRegistration every frame; script_interp.c: scriptPauseGame clears
// 44): a path never knows them. Trigger 40 is not among those: only dget.c: initTournamentSchedule
// writes it, while routine 0x12 runs (script_interp.c: tickScript). Keeping it here is
// conservative: no path knows it, so both arms of a test of it are walked.
inline constexpr std::array<std::uint16_t, 5> TriggersOfTheFrame = {37, 38, 39, 40, 44};

// What a path knows on its way.
struct PathState {
  PathGuard guard;
  // trigger -> set, or nothing for a trigger the path does not know even with `othersClear`
  std::map<std::uint16_t, std::optional<bool>> known;
  bool othersClear = false; // every trigger not in `known` is clear
  std::vector<TriggerEffect> effects;

  bool operator==(const PathState&) const = default;

  [[nodiscard]] std::optional<bool> trigger(std::uint16_t number) const;
};

using PathStates = std::vector<PathState>;

// Where the paths go when a statement ends.
struct Outcome {
  PathStates next;     // on to the statement after it
  PathStates returned; // left the subroutine by jump_return
  PathStates broke;    // left the innermost loop

  void absorb(Outcome other);
};

void appendUnique(PathStates& states, PathState state);
PathStates unique(PathStates states);

// The path `caller` followed by `inside`, a path walked from what `caller` knows but with no
// decisions and no effects: the decisions and effects of both, and what `inside` knows at its end.
PathState composed(const PathState& caller, const PathState& inside);

// Joins the arms of a decision taken by paths whose guards had the given lengths before it.
void joinOutcome(Outcome& outcome, const ScriptPlace& place, const std::set<std::size_t>& positions,
                 std::size_t arms);

// One path for many: unstructured, with the decisions and the effects all of them begin with and
// the triggers they all know alike.
PathState merged(const PathStates& states);

// The paths that call a routine the walk is in: they go on as if it returned, with a term that
// says so and knowing no trigger, since the recursion may set any. Dropping them would leave the
// decision before the call with one arm, a decision the original does not take.
PathStates cutShort(const ScriptPlace& routine, PathStates states);

// The paths after an instruction that runs game code which may write `triggers` (any, if empty):
// they go on with a term that says so and without knowing them.
PathStates forgotten(const ScriptPlace& place, const std::vector<std::uint16_t>& triggers,
                     PathStates states);

// The paths after set_trigger or unset_trigger: they know the trigger and keep the effect.
void writeTrigger(PathStates& states, std::uint16_t trigger, bool set);

} // namespace dwe::formats::script::guarded_walk
