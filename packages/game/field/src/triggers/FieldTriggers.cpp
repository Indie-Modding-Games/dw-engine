#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldTriggers.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace dwe::game::field {

namespace {

// The warp of a trigger of the exits band that leads to another map, if any.
const assets::MapWarp* exitWarpOf(const Field& field, std::int32_t trigger) {
  const auto exit = field.rules().triggers.exitOf(trigger);
  if (!exit) {
    return nullptr;
  }
  const auto& table = field.terrain().warps();
  const auto warp = std::ranges::find(table, *exit, &assets::MapWarp::exit);
  return warp != table.end() && warp->targetMapId ? &*warp : nullptr;
}

} // namespace

void CellEvents::clear() {
  steps_.clear();
  sections_.clear();
  confirm_.reset();
}

void CellEvents::confirm(std::int32_t value) {
  sections_.push_back(value);
  confirm_ = value;
}

FieldTriggers::FieldTriggers(Field& field, ScriptWarpSetup scriptWarps)
    : field_(&field), exploration_(field, scriptWarps.explore),
      warps_(field, std::move(scriptWarps)), exits_(field), talk_(field) {}

void FieldTriggers::enter(glm::vec3 spawn) {
  exploration_.enter();
  events_.clearSteps();
  // The original has no guard against warping again at once; its spawns are never on triggers.
  // Remembering the value under the spawn makes a trigger fire only when stepped onto.
  rememberCell(spawn);
}

void FieldTriggers::rememberCell(glm::vec3 position) {
  lastTrigger_ =
      field_->terrain().collision().trigger(assets::originalCellAt(position)).value_or(0);
}

bool FieldTriggers::warpsOn(std::int32_t trigger) const {
  return exitWarpOf(*field_, trigger) != nullptr ||
         std::ranges::contains(warps_.stepExits(), trigger);
}

std::optional<std::string> triggerTargetOf(const Field& field, std::int32_t trigger) {
  const FieldTriggers& triggers = field.triggers();
  std::optional<std::string> target;
  if (const assets::MapWarp* warp = exitWarpOf(field, trigger)) {
    target = warp->targetMapId;
  } else if (std::ranges::contains(triggers.warps().stepExits(), trigger)) {
    target = triggers.warps().stepTarget(trigger);
  }
  return target && triggers.exits().lets(*target) ? target : std::nullopt;
}

// tamer.c: checkMapInteraction and map_collision.c: getTileTrigger: the exits band (110-119 in the
// original, field/triggers) warps through exit value - 110; the other values go to later systems.
// The original tests the cell every frame; this fires on stepping onto it. The cell is the one
// getTileTrigger reads (originalCellAt): on a cell's edge it is the neighbour away from 0, as where
// frzl17's exit 1 puts the player (-400, 1400), on the curling's start cell.
void FieldTriggers::checkTriggers() {
  exits_.startCheck();
  const TriggerBands& bands = field_->rules().triggers;
  const assets::CollisionCell cell =
      assets::originalCellAt(field_->actors().host().state().position);
  const std::int32_t value = field_->terrain().collision().trigger(cell).value_or(0);
  if (value != checkedCell_) {
    checkedCell_ = value;
    core::logDebug("[port:field] checkMapInteraction (tamer.c:660): map {} cell {}",
                   field_->terrain().mapId(), value);
  }
  const bool step = warpViaOf(value, bands) == WarpVia::Step;
  // tamer.c: checkMapInteraction asks for a step cell's section every frame on it.
  if (step && !(exploration_.staticWarps() && std::ranges::contains(warps_.stepExits(), value))) {
    events_.section(value);
  }
  if (value == std::exchange(lastTrigger_, value) || value == 0) {
    return;
  }
  if (const assets::MapWarp* warp = exitWarpOf(*field_, value)) {
    MapChange change{.map = *warp->targetMapId, .exit = warp->targetExit, .trigger = value};
    if (exits_.open(change)) {
      field_->transition().leave(std::move(change));
    }
    return;
  }
  if (exploration_.staticWarps() && step) {
    if (auto scripted = warps_.take(WarpVia::Step, value)) {
      field_->transition().leave(std::move(*scripted));
      return;
    }
    if (exploration_.choice() || exits_.closedNow()) {
      return;
    }
  }
  events_.step({.trigger = value, .cell = cell});
}

// tamer.c: checkMapInteraction runs the section of a cell of the confirm band (80-109 in the
// original, field/triggers) the player stands on when
// confirm is pressed, only while TAMER_STATE is 0 (tamer.c:685; tamerTickOverworld runs
// tamerTickWalkingState, tamer.c:455) and no script runs (IS_SCRIPT_PAUSED 1: the story drops the
// section). Here: while the tick gets this far (no fade in, not leaving). That is the same only
// because the field has none of the other states yet (6 idle, 7 item pickup, 8 training, 11
// fishing, 14 chest, 15-20 opening, ending and life loss). Before the cell, the original lets
// confirm talk to an NPC the player faces: then the cell's section loses (TalkReach::touchNpcs).
void FieldTriggers::checkConfirm() {
  exits_.startCheck();
  if (!std::exchange(field_->actors().host().input().confirm, false) ||
      field_->transition().mapChangePending()) {
    return;
  }
  const CharacterState player = field_->actors().host().state();
  if (const FigureOnMap* faced = field_->stage().figures().faced(player.position, player.yaw)) {
    events_.confirm(faced->figure.section);
    return;
  }
  const std::int32_t value = talk_.confirmCell();
  if (value == 0) {
    return;
  }
  if (exploration_.staticWarps()) {
    if (auto scripted = warps_.take(WarpVia::Confirm, value)) {
      field_->transition().leave(std::move(*scripted));
      return;
    }
    if (exits_.closedNow()) {
      return;
    }
  }
  events_.confirm(value);
}

} // namespace dwe::game::field
