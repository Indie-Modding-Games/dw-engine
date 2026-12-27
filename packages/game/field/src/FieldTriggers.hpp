#pragma once

#include <CoreMath.hpp>
#include <ExitGate.hpp>
#include <FreeExploration.hpp>
#include <MapChange.hpp>
#include <ScriptWarpRouter.hpp>
#include <TalkReach.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

class Field;

// What the player's cells asked for in the last tick.
class CellEvents {
public:
  void clear();
  void clearSteps() { steps_.clear(); }
  // The sections of the map's script the player's cell asks for in the last tick (tamer.c:
  // checkMapInteraction): a step cell (51-79) every tick the player stands on it, a confirm cell
  // (80-109) when confirm is pressed on it, both only while the player moves freely. The story
  // drops them while a script runs. A cell whose map change field/script_warps takes
  // (FreeExploration::setStoryCells) asks for none.
  [[nodiscard]] std::span<const std::int32_t> cellSections() const { return sections_; }
  // The confirm cell among them, when confirm was pressed on one in the last tick: it asks only on
  // that tick, which the story keeps for its next frame (session::FrameCells).
  [[nodiscard]] std::optional<std::int32_t> confirmSection() const { return confirm_; }
  // The trigger cells the player stepped onto during the last tick.
  [[nodiscard]] std::span<const TriggerStep> triggerSteps() const { return steps_; }
  void section(std::int32_t value) { sections_.push_back(value); }
  void confirm(std::int32_t value);
  void step(TriggerStep step) { steps_.push_back(step); }

private:
  std::vector<std::int32_t> sections_;
  std::optional<std::int32_t> confirm_;
  std::vector<TriggerStep> steps_;
};

// The map's trigger cells under the player: exits, the scripts' cells and their map changes.
class FieldTriggers {
public:
  FieldTriggers(Field& field, ScriptWarpSetup scriptWarps);

  // A new map: the cell under `spawn` fires only once stepped onto again.
  void enter(glm::vec3 spawn);
  // The trigger under `position` fires only once stepped onto again (the player was placed).
  void rememberCell(glm::vec3 position);
  // tamer.c: checkMapInteraction and map_collision.c: getTileTrigger: the cell the player stepped
  // onto.
  void checkTriggers();
  // tamer.c: checkMapInteraction: the confirm cell under the player when confirm is pressed.
  void checkConfirm();
  // Whether stepping on a cell with this trigger changes the map now: an exit of the map's warp
  // table with a destination (cells 110-119), or a step cell (51-79) whose script map change is
  // decided taken. Click-to-move and the autotest's walks keep off these cells unless one is where
  // they go.
  [[nodiscard]] bool warpsOn(std::int32_t trigger) const;
  // Whether a walk must keep off the cells with this trigger: those that warp (warpsOn), except the
  // ones of the trigger the player stands on, which fire nothing until stepped onto again (after
  // staying in free exploration's chooser, or on a spawn on a warp).
  [[nodiscard]] bool keepsOff(std::int32_t trigger) const {
    return trigger != lastTrigger_ && warpsOn(trigger);
  }
  [[nodiscard]] auto& events(this auto& self) { return self.events_; }
  [[nodiscard]] auto& warps(this auto& self) { return self.warps_; }
  [[nodiscard]] auto& exploration(this auto& self) { return self.exploration_; }
  [[nodiscard]] auto& exits(this auto& self) { return self.exits_; }
  [[nodiscard]] auto& talk(this auto& self) { return self.talk_; }

private:
  Field* field_;
  std::int32_t lastTrigger_ = 0;
  // The cell the player stood on at the last check, for the port log.
  std::int32_t checkedCell_ = 0;
  CellEvents events_;
  FreeExploration exploration_;
  ScriptWarpRouter warps_;
  ExitGate exits_;
  TalkReach talk_;
};

// The map a cell with this trigger takes the player to now; none when it takes them nowhere or its
// way is shut.
[[nodiscard]] std::optional<std::string> triggerTargetOf(const Field& field, std::int32_t trigger);

} // namespace dwe::game::field
