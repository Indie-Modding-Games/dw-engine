#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using assets::CollisionCell;
using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

} // namespace

bool Field::touchNpcs() {
  entt::registry& registry = world_->registry();
  const auto& transform = registry.get<Transform>(player_);
  const Motion motion = registry.get<AnimationIntent>(player_).motion;
  const glm::vec2 facing = ground(assets::forwardOfYaw(transform.yaw));
  // map.c: entityCheckCollision tests the player one frame of its animation's motion ahead, so
  // pushing against an NPC touches it.
  float speed = 0.0F;
  if (motion == Motion::Run) {
    speed = rules_.player.runSpeed;
  } else if (motion == Motion::Walk) {
    speed = rules_.player.walkSpeed;
  }
  const glm::vec2 ahead =
      ground(transform.position) + (facing * (speed * rules_.transition.frameSeconds));
  const std::size_t before = npcs_.contacts().size();
  const GroundSquare player{.centre = ahead, .half = rules_.player.radius};
  npcs_.touchFromPlayer(player, facing, motion == Motion::Idle, input_.confirm);
  // The generous talk range only reaches what the original's would not: a confirm cell under or
  // ahead of the player goes before an NPC only the wider range finds (koda02's big NPC stands
  // next to the cells that run its talk, and its own section is empty).
  if (npcs_.contacts().size() == before && generousTalk_ && input_.confirm && confirmCell() == 0) {
    npcs_.touchFromPlayer(player, facing, motion == Motion::Idle, input_.confirm, true);
  }
  return npcs_.contacts().size() > before;
}

Field::Interaction Field::interaction() const {
  const entt::registry& registry = world_->registry();
  const auto& transform = registry.get<Transform>(player_);
  const glm::vec2 facing = ground(assets::forwardOfYaw(transform.yaw));
  const GroundSquare player{.centre = ground(transform.position), .half = rules_.player.radius};
  if (npcs_.canTalkTo(player, facing) || (generousTalk_ && npcs_.canTalkTo(player, facing, true))) {
    return Interaction::Talk;
  }
  return confirmCell() != 0 ? Interaction::Cell : Interaction::None;
}

// tamer.c: checkMapInteraction and map_collision.c: getTileTrigger: the exits band (110-119 in the
// original, field/triggers) warps through exit value - 110; the other values go to later systems.
// The original tests the cell every frame; this fires on stepping onto it. The cell is the one
// getTileTrigger reads (originalCellAt): on a cell's edge it is the neighbour away from 0, as where
// frzl17's exit 1 puts the player (-400, 1400), on the curling's start cell.
void Field::checkTriggers() {
  exitClosedNow_ = false;
  const glm::vec3 position = world_->registry().get<Transform>(player_).position;
  const CollisionCell cell = assets::originalCellAt(position);
  const std::int32_t value = collision_.trigger(cell).value_or(0);
  if (value != checkedCell_) {
    checkedCell_ = value;
    core::logDebug("[port:field] checkMapInteraction (tamer.c:660): map {} cell {}", mapId_, value);
  }
  // tamer.c: checkMapInteraction asks for a step cell's section every frame on it.
  if (warpViaOf(value, rules_.triggers) == WarpVia::Step &&
      !(staticWarps() && std::ranges::contains(warpingStepCells_, value))) {
    cellSections_.push_back(value);
  }
  if (value == lastTrigger_) {
    return;
  }
  lastTrigger_ = value;
  if (value == 0) {
    return;
  }
  if (const auto exit = rules_.triggers.exitOf(value)) {
    const auto warp = std::ranges::find(warps_, *exit, &assets::MapWarp::exit);
    const std::optional<std::string> target =
        warp != warps_.end() ? warp->targetMapId : std::nullopt;
    if (target) {
      MapChange change{.map = *target, .exit = warp->targetExit, .trigger = value};
      if (exitOpen(change)) {
        leave(std::move(change));
      }
      return;
    }
  }
  if (staticWarps() && warpViaOf(value, rules_.triggers) == WarpVia::Step) {
    if (auto scripted = takeScriptWarp(WarpVia::Step, value)) {
      leave(std::move(*scripted));
      return;
    }
    if (choice_ || exitClosedNow_) {
      return;
    }
  }
  triggerSteps_.push_back({.trigger = value, .cell = cell});
}

// tamer.c: checkMapInteraction runs the section of a cell of the confirm band (80-109 in the
// original, field/triggers) the player stands on when
// confirm is pressed, only while TAMER_STATE is 0 (tamer.c:685; tamerTickOverworld runs
// tamerTickWalkingState, tamer.c:455) and no script runs (IS_SCRIPT_PAUSED 1: the story drops the
// section). Here: while the tick gets this far (no fade in, not leaving). That is the same only
// because the field has none of the other states yet (6 idle, 7 item pickup, 8 training, 11
// fishing, 14 chest, 15-20 opening, ending and life loss). Before the cell, the original lets
// confirm talk to an NPC the player faces: then the cell's section loses (touchNpcs).
void Field::checkConfirm() {
  exitClosedNow_ = false;
  if (!std::exchange(input_.confirm, false) || leaving_) {
    return;
  }
  const std::int32_t value = confirmCell();
  if (value == 0) {
    return;
  }
  if (staticWarps()) {
    if (auto scripted = takeScriptWarp(WarpVia::Confirm, value)) {
      leave(std::move(*scripted));
      return;
    }
    if (exitClosedNow_) {
      return;
    }
  }
  cellSections_.push_back(value);
  confirmSection_ = value;
}

std::int32_t Field::confirmCell() const {
  const auto& transform = world_->registry().get<Transform>(player_);
  std::int32_t value = collision_.trigger(assets::originalCellAt(transform.position)).value_or(0);
  if (generousTalk_ && warpViaOf(value, rules_.triggers) != WarpVia::Confirm) {
    // The generous talk range: the sign's cell in front of the player.
    const glm::vec3 ahead =
        transform.position + (assets::forwardOfYaw(transform.yaw) * GenerousSignAhead);
    value = collision_.trigger(assets::originalCellAt(ahead)).value_or(0);
  }
  return warpViaOf(value, rules_.triggers) == WarpVia::Confirm ? value : 0;
}

} // namespace dwe::game::field
