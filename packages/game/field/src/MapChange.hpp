#pragma once

#include <FieldScriptWarps.hpp>
#include <MapDocument.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::field {

// The player stepped on a warp: the app loads `map` and calls Field::enterMap with `exit`.
struct MapChange {
  std::string map;
  std::int32_t exit = 0;
  // The collision value that fired it (110 + exit of the old map, or the cell of a script's map
  // change).
  std::int32_t trigger = 0;
  // The section of the new map's script a script's warp_to runs on arrival (script_interp.c:
  // scriptInstruction46to58), when the field takes that warp; nothing for an exit or none.
  std::optional<std::int32_t> arrivalSection = std::nullopt;
};

// Whether an exit of map `from` may take the player to map `to` now (the story lock of
// packages/session). A closed one keeps the player on the map.
using ExitFilter = std::function<bool(std::string_view from, std::string_view to)>;

// The player stepped onto a trigger cell that is not a warp (scripts, the toilet): for later
// systems.
struct TriggerStep {
  std::int32_t trigger = 0;
  assets::CollisionCell cell;
};

// How the field takes the map changes of the scripts (field/script_warps).
struct ScriptWarpSetup {
  // NOLINTNEXTLINE(readability-redundant-member-init): the default lets designated initializers leave it out.
  std::vector<ScriptWarp> warps = {};
  // What their guards read, live.
  // NOLINTNEXTLINE(readability-redundant-member-init): the default lets designated initializers leave it out.
  GuardFacts facts = {};
  // Where the triggers a taken warp sets go; without it they go nowhere.
  TriggerWriter writeTrigger = nullptr;
  // What the field does with a recursion or a trigger it is told it cannot know.
  UnknownPolicy unknownPolicy = VanillaUnknownPolicy;
  // Free exploration: the scripts' map changes go wherever they can go, whatever their guards (off:
  // the original's conditions, untouched).
  bool explore = false;
  // The maps the field can enter, for free exploration's places; empty: every map.
  MapFilter hasMap = nullptr;
};

// Free exploration's choice on a cell whose scripts go to more than one place, or on a step cell
// whose one place the story keeps closed: the app shows it, and the player picks one
// (Field::chooseDestination) or stays.
struct DestinationChoice {
  std::string map; // where the player stands
  std::int32_t cell = 0;
  std::vector<MapChange> places;
  // The place the original's conditions take now, if any: what the choice starts on.
  std::optional<std::size_t> vanilla;
};

} // namespace dwe::game::field
