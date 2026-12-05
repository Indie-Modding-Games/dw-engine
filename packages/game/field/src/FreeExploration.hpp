#pragma once

#include <FieldScriptWarps.hpp>
#include <MapChange.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::field {

class Field;

// Free exploration (ScriptWarpSetup::explore): the scripts' map changes go wherever they can go,
// and a cell with more than one place asks the player. Also who runs the map's cells.
class FreeExploration {
public:
  FreeExploration(Field& field, bool explore) : field_(&field), explore_(explore) {}

  // Free exploration, which the player can turn on and off while playing; the map's cells are
  // decided again at once.
  void setExplore(bool explore);
  [[nodiscard]] bool explores() const { return explore_; }
  // Whether the story runs the sections of this map's cells (it set up the map's script): then
  // field/script_warps only serves free exploration. Off, the static graph stands in for the
  // story.
  void setStoryCells(bool storyCells);
  [[nodiscard]] bool storyCells() const { return storyCells_; }
  // Whether field/script_warps takes the cells' map changes.
  [[nodiscard]] bool staticWarps() const { return explore_ || !storyCells_; }
  // Free exploration's place for the cell: the one it opens, or nothing (a choice may wait).
  std::optional<MapChange> explore(WarpVia via, std::int32_t value, const CellWarp& cell);
  // Free exploration's choice waiting for the player; nothing moves while it waits.
  [[nodiscard]] const std::optional<DestinationChoice>& choice() const { return choice_; }
  // Answers the choice: a place of it is taken (with the triggers its warp sets), nothing stays on
  // the cell (a step cell then asks no more until the next map). Without a choice, or with a place
  // it does not have, nothing happens.
  void choose(std::optional<std::size_t> place);
  // A script's map change leaves the choice unanswered.
  void dropChoice() { choice_.reset(); }
  // The choice and its warps forgotten (they point at the old map or the old warps).
  void forgetChoice();
  // A new map: no choice, and every step cell asks again.
  void enter();

private:
  std::optional<MapChange> takeExplored(const ScriptWarp& warp, const ScriptWarp* vanilla,
                                        std::int32_t value);

  Field* field_;
  bool explore_;
  bool storyCells_ = false;
  // The step cells of the current map where the player chose to stay: free exploration asks there
  // no more until the next map, and the cell goes the original's way.
  std::vector<std::int32_t> stayed_;
  std::optional<DestinationChoice> choice_;
  // The warp of each place of the choice, and the one the original's conditions take.
  std::vector<const ScriptWarp*> choiceWarps_;
  const ScriptWarp* choiceVanilla_ = nullptr;
};

} // namespace dwe::game::field
