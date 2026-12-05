#include <ScriptWarps.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include "script/WarpWalk.hpp"

namespace dwe::formats::script {

namespace {

std::vector<std::uint16_t> setTriggers(const std::vector<TriggerEffect>& state) {
  std::vector<std::uint16_t> set;
  for (const TriggerEffect& trigger : state) {
    if (trigger.set) {
      set.push_back(trigger.trigger);
    }
  }
  std::ranges::sort(set);
  return set;
}

// The triggers set at each end of the entered script's EnterSection, run from one load; the load's
// own state when the section never ends.
void addEnds(const ScriptLookup& lookup, const GuardedInstruction& found,
             const warp_walk::Load& load, std::vector<std::vector<std::uint16_t>>& ends) {
  const WalkOptions entered{.knownTriggers = found.state, .othersClear = true};
  const auto finished =
      walkSection(load.script, EnterSection, lookup, &warp_walk::endsSection, entered);
  if (finished.empty()) {
    ends.push_back(setTriggers(found.state));
  }
  for (const GuardedInstruction& end : finished) {
    ends.push_back(setTriggers(end.state));
  }
}

// The triggers every end sets, but the unknown ones; agreed when all ends set the same.
void agreeOn(NewGameTriggers& result, const std::vector<std::vector<std::uint16_t>>& ends) {
  result.set = ends.front();
  for (const auto& set : ends) {
    result.agreed = result.agreed && set == ends.front();
    std::vector<std::uint16_t> shared;
    std::ranges::set_intersection(result.set, set, std::back_inserter(shared));
    result.set = std::move(shared);
  }
  std::erase_if(result.set, [&](std::uint16_t trigger) {
    return std::ranges::binary_search(result.unknown, trigger);
  });
}

core::Result<void> checkNewGame(const NewGameTriggers& newGame, std::uint8_t spawnCell) {
  if (warpViaOf(spawnCell) != WarpVia::Step) {
    return core::fail(std::format("cell {} is not a step cell", spawnCell));
  }
  if (!newGame.agreed) {
    return core::fail("the new game's paths do not agree on the triggers they set");
  }
  if (newGame.unknown.size() > MaximumOpeningUnknowns) {
    return core::fail(std::format("{} triggers are unknown, more than the {} tried each way",
                                  newGame.unknown.size(), MaximumOpeningUnknowns));
  }
  return {};
}

// The new game's triggers, with the unknown ones set as the bits of `mask` say.
WalkOptions stateFor(const NewGameTriggers& newGame, std::size_t mask) {
  WalkOptions state{.knownTriggers = {}, .othersClear = true};
  for (const std::uint16_t trigger : newGame.set) {
    state.knownTriggers.push_back({.trigger = trigger, .set = true});
  }
  for (std::size_t i = 0; i < newGame.unknown.size(); ++i) {
    state.knownTriggers.push_back({.trigger = newGame.unknown[i], .set = ((mask >> i) & 1U) != 0});
  }
  return state;
}

// The opening the spawn cell's section makes in one state of the unknown triggers.
core::Result<NewGameOpening> openingIn(const NewGameTriggers& newGame, std::uint8_t spawnCell,
                                       const ScriptLookup& lookup, const WalkOptions& state) {
  const auto changes = findMapChanges(newGame.script, spawnCell, lookup, state);
  if (changes.size() != 1 || !changes.front().screen ||
      warp_walk::hasGuard(changes.front().path.guard)) {
    return core::fail(
        std::format("section {} makes no single map change to a screen that the new game's "
                    "triggers decide",
                    spawnCell));
  }
  const MapChange& change = changes.front();
  NewGameOpening opening{.exit = NewGameExit,
                         .section = spawnCell,
                         .screen = static_cast<std::uint16_t>(*change.screen),
                         .screenExit = change.exit.value_or(0),
                         .sets = {}};
  for (const TriggerEffect& effect : change.path.effects) {
    // The field starts after the opening with the new game's triggers and `sets` set, so it would
    // keep one the path clears.
    if (!effect.set && std::ranges::binary_search(newGame.set, effect.trigger)) {
      return core::fail(std::format("section {} clears trigger {}, which the new game sets",
                                    spawnCell, effect.trigger));
    }
    std::erase(opening.sets, effect.trigger);
    if (effect.set) {
      opening.sets.push_back(effect.trigger);
    }
  }
  std::ranges::sort(opening.sets);
  return opening;
}

} // namespace

std::optional<NewGameTriggers> findNewGameTriggers(const ScriptLookup& lookup) {
  const WalkOptions newGame{.knownTriggers = {}, .othersClear = true};
  const auto loads =
      walkSection(MapHeadScript, NewGameSection, lookup, &warp_walk::loadsScript, newGame);
  std::optional<NewGameTriggers> result;
  std::vector<std::vector<std::uint16_t>> ends;
  for (const GuardedInstruction& found : loads) {
    const auto load = warp_walk::loadOf(lookup, found);
    if (!load) {
      continue;
    }
    if (!result) {
      result = NewGameTriggers{.map = load->map,
                               .script = load->script,
                               .set = {},
                               .agreed = true,
                               .unknown = {},
                               .opening = {}};
    }
    addEnds(lookup, found, *load, ends);
  }
  if (!result) {
    return result;
  }
  result->unknown.assign(StartingPartnerRaisedTriggers.begin(),
                         StartingPartnerRaisedTriggers.end());
  std::ranges::sort(result->unknown);
  if (!ends.empty()) {
    agreeOn(*result, ends);
  }
  return result;
}

core::Result<NewGameOpening> findNewGameOpening(const NewGameTriggers& newGame,
                                                std::uint8_t spawnCell,
                                                const ScriptLookup& lookup) {
  if (auto checked = checkNewGame(newGame, spawnCell); !checked) {
    return std::unexpected{std::move(checked.error())};
  }
  // The walk takes every trigger it is not told about as clear, so the unknown ones are tried each
  // way: the opening is certain only if it is the same in all.
  std::optional<NewGameOpening> found;
  for (std::size_t mask = 0; mask < (std::size_t{1} << newGame.unknown.size()); ++mask) {
    auto opening = openingIn(newGame, spawnCell, lookup, stateFor(newGame, mask));
    if (!opening) {
      return opening;
    }
    if (found && *found != *opening) {
      return core::fail(std::format("section {} changes with the unknown triggers", spawnCell));
    }
    found = std::move(*opening);
  }
  if (!found) {
    return core::fail(std::format("section {} was not walked", spawnCell));
  }
  return std::move(*found);
}

} // namespace dwe::formats::script
