#pragma once

#include <FieldScriptWarps.hpp>
#include <MapChange.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::field {

class Field;

// The scripts' map changes of field/script_warps on the current map: which step cells warp now,
// and the warp a cell takes under its guards.
class ScriptWarpRouter {
public:
  ScriptWarpRouter(Field& field, ScriptWarpSetup setup);

  // Decides the map's step cells again after what their guards read changed: the field does it
  // itself when a warp it takes writes triggers; whoever else writes them (a load, the console)
  // calls it.
  void refresh();
  // The scripts' map changes read again (Field::reloadData).
  void reload(std::vector<ScriptWarp> warps);
  // The scripts' map changes of every map.
  [[nodiscard]] std::span<const ScriptWarp> all() const { return warps_; }
  // The step cells of the current map that warp: those whose script changes the map now. The
  // minimap paints them as exits.
  [[nodiscard]] std::span<const std::int32_t> stepExits() const { return stepExits_; }
  // The map one of those step cells leads to now; none for a cell that does not warp.
  [[nodiscard]] std::optional<std::string> stepTarget(std::int32_t value) const;
  // The map change the cell's script takes now, if its guards decide one and the exit is open.
  std::optional<MapChange> take(WarpVia via, std::int32_t value);
  // The warps free exploration may take from the cell.
  [[nodiscard]] std::vector<const ScriptWarp*> places(WarpVia via, std::int32_t value) const;
  // Writes the triggers a taken warp sets.
  void writeTriggersOf(const ScriptWarp& warp);

private:
  // What could not be decided or told apart, logged once.
  struct Reports {
    // The map and cell of each section whose map change could not be decided.
    std::vector<std::pair<std::string, std::int32_t>> undecided;
    // The script warps taken under the unknown policy, by index.
    std::vector<std::size_t> allowed;
    // The map and cell of each section whose warps the field could not tell apart.
    std::vector<std::pair<std::string, std::int32_t>> ambiguous;
  };

  void report(const CellWarp& cell, std::int32_t value);

  Field* field_;
  std::vector<ScriptWarp> warps_;
  GuardFacts facts_;
  TriggerWriter writeTrigger_;
  UnknownPolicy unknownPolicy_;
  MapFilter hasMap_;
  // The step cells of the current map whose map change is taken.
  std::vector<std::int32_t> stepExits_;
  Reports reports_;
};

} // namespace dwe::game::field
