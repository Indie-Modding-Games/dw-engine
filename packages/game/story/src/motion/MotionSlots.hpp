#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>

#include "motion/ScriptActorsPort.hpp"
#include "motion/ScriptMoves.hpp"

namespace dwe::game::story::motion {

class MoveTicker;

// The move slots of the characters, the camera and the map objects: each holds its move until the
// move is done (script_interp.c: SCRIPT_MOVEMENT, tickScriptedMovements).
class MotionSlots {
public:
  // The port must outlive the slots.
  explicit MotionSlots(ScriptCharactersPort& characters) : characters_{&characters} {}

  // The slot of a character on the map, logged when it is not there.
  [[nodiscard]] std::optional<std::int64_t> slotFor(std::string_view order,
                                                    std::int64_t character) const;
  void fill(std::int64_t slot, std::int64_t character, Move move);
  [[nodiscard]] bool holds(std::int64_t slot) const { return slots_.contains(slot); }
  [[nodiscard]] bool empty() const { return slots_.empty(); }
  // A script starts: every slot empties, and the characters they held walk on their clips.
  void release();
  // One frame: ticks each slot in order and empties the ones whose move is done.
  void tick(MoveTicker& ticker);

private:
  ScriptCharactersPort* characters_;
  std::map<std::int64_t, MotionSlot> slots_;
};

} // namespace dwe::game::story::motion
