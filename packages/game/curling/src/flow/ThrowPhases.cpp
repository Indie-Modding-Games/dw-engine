#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "flow/MatchPhases.hpp"
#include "kar_math.hpp"

// KAR_tickMatchState's throw: pick a stone, aim, set the power, let go and follow the stone.
namespace dwe::game::curling::flow {

namespace {

using kar::shortOf;

constexpr std::int32_t AiStepFrames = 0x10;
constexpr std::int32_t AiStepBack = 0xF;
constexpr std::int32_t AimStart = -0x400;
constexpr std::int32_t AimRightLimit = -0x18F;
constexpr std::int32_t AimLeftLimit = -0x5B6;
constexpr std::int32_t AiTurn = 0xA;
constexpr std::int32_t ThrowFrames = 3;
constexpr std::int32_t ReleaseSound = 0;
// The hint groups of the throw.
constexpr std::int32_t SelectHint = 0;
constexpr std::int32_t AimHint = 1;
constexpr std::int32_t PowerHint = 2;
// The throwers' animations.
constexpr std::int32_t PlayerAim = 0x23;
constexpr std::int32_t PlayerThrow = 0x24;
constexpr std::int32_t PlayerRelease = 0x25;
constexpr std::int32_t FirstAim = 0x1C;
constexpr std::int32_t FirstThrow = 0x1D;
constexpr std::int32_t FirstRelease = 0x1E;
constexpr std::int32_t SecondThrow = 0x1F;
constexpr std::int32_t SecondRelease = 0x20;

Team& thrower(MatchParts& match) {
  return match.rink.teams().at(static_cast<std::size_t>(match.turn.team));
}

// The opponent or the demonstration plays the turn (the player only watches).
bool computerPlays(const MatchParts& match) {
  return match.turn.team != 0 || match.box.page() != 0;
}

// KAR_beginAiming.
void beginAiming(MatchParts& match) {
  match.turn.go(Phase::Aim);
  if (match.turn.team == 0) {
    match.events.animate(Player, PlayerAim);
  } else if (match.opponent == Opponent::Penguinmon) {
    match.events.animate(Rival, FirstAim);
  }
  current(match).state = stone_state::InHand;
  match.turn.aim = AimStart;
  match.cast.face(match.turn.thrower(), 0);
}

// KAR_selectPreviousStone: the nearest unthrown stone before the selected one, if any.
void selectPreviousStone(MatchParts& match) {
  const Team& team = thrower(match);
  for (std::int32_t index = match.turn.selected - 1; index >= 0; --index) {
    if (team.stones.at(static_cast<std::size_t>(index)).state == stone_state::Waiting) {
      match.turn.selected = index;
      return;
    }
  }
}

// KAR_selectNextStone: the nearest unthrown stone after the selected one, if any.
void selectNextStone(MatchParts& match) {
  const Team& team = thrower(match);
  for (std::int32_t index = match.turn.selected + 1; std::cmp_less(index, StonesPerTeam); ++index) {
    if (team.stones.at(static_cast<std::size_t>(index)).state == stone_state::Waiting) {
      match.turn.selected = index;
      return;
    }
  }
}

// KAR_beginThrow.
void beginThrow(MatchParts& match) {
  match.turn.go(Phase::Camera);
  if (match.turn.team == 0) {
    match.events.animate(Player, PlayerThrow);
  } else if (match.opponent == Opponent::Penguinmon) {
    match.events.animate(Rival, FirstThrow);
  } else {
    match.events.animate(Rival, SecondThrow);
  }
}

// KAR_turnAimLeft / KAR_turnAimRight: the thrower turns by -delta as the aim moves by delta.
void turnAim(MatchParts& match, std::int32_t delta) {
  match.turn.aim += shortOf(delta);
  const std::int32_t who = match.turn.thrower();
  const std::int32_t facing = match.cast.facing(static_cast<std::size_t>(who)).value_or(0);
  match.cast.face(who, shortOf(facing - delta));
}

// Held Right or Left turn the aim faster each frame.
void turnRight(MatchParts& match) {
  match.turn.turnStep = match.turn.turnStep > 0 ? shortOf(match.turn.turnStep + 1) : 1;
  turnAim(match, match.turn.turnStep);
}

void turnLeft(MatchParts& match) {
  match.turn.turnStep = match.turn.turnStep < 0 ? shortOf(match.turn.turnStep - 1) : -1;
  turnAim(match, match.turn.turnStep);
}

// The opponent (or the demonstration) steps through its rack to its planned stone.
void stepToPlannedStone(MatchParts& match) {
  const Team& team = thrower(match);
  if (match.turn.counter++ < AiStepFrames) {
    return;
  }
  match.turn.counter -= AiStepBack;
  if (match.turn.selected == team.plannedStone) {
    Stone& ghost = match.rink.teams().at(ObstacleTeam).stones.at(StonesPerTeam - 1);
    ghost = current(match);
    ghost.state = stone_state::Out;
    beginAiming(match);
    match.turn.counter = 0;
    if (match.box.page() != 0) {
      match.box.setPage(1);
    }
  }
  if (team.plannedStone > match.turn.selected) {
    selectNextStone(match);
  }
}

// While the demonstration's hint is open the pad turns the aim; whether the aim may go on turning
// to the planned angle this frame.
bool padTurnsAim(MatchParts& match, const CurlingButtons& buttons) {
  if (buttons.right && match.turn.aim < AimRightLimit) {
    turnRight(match);
    return true;
  }
  if (buttons.left && match.turn.aim >= AimLeftLimit) {
    turnLeft(match);
    return true;
  }
  if (!buttons.left && !buttons.right) {
    match.turn.turnStep = 0;
  }
  return false;
}

// The opponent (or the demonstration) turns to its planned angle, then throws.
void aimAtPlan(MatchParts& match, const CurlingButtons& buttons) {
  const std::int32_t target = current(match).angle;
  if (match.box.tickHint(AimHint, buttons, match.events) && !padTurnsAim(match, buttons)) {
    return;
  }
  const std::int32_t aim = match.turn.aim;
  if (target <= aim + AiTurn && target >= aim - AiTurn) {
    beginThrow(match);
    if (match.box.page() != 0) {
      match.box.setPage(1);
    }
  } else {
    turnAim(match, target > aim ? AiTurn : -AiTurn);
  }
}

// The opponent's (or the demonstration's) gauge stops at its planned power.
void chargeToPlan(MatchParts& match, const CurlingButtons& buttons) {
  if (match.box.tickHint(PowerHint, buttons, match.events)) {
    match.turn.power = std::min(match.turn.power, thrower(match).plannedPower);
    return;
  }
  // The original reads the opponent's planned power here for the demonstration's throw too, and
  // its facing for the stone's.
  if (match.rink.teams().at(OpponentTeam).plannedPower <= match.turn.power) {
    match.turn.go(Phase::Release);
    current(match).spin = match.cast.facing(static_cast<std::size_t>(Rival)).value_or(0);
    if (match.box.page() != 0) {
      match.box.setPage(1);
    }
  }
}

} // namespace

void selectStone(MatchParts& match, const StepInput& input) {
  const CurlingButtons& buttons = input.buttons;
  if (computerPlays(match)) {
    if (match.box.tickHint(SelectHint, buttons, match.events)) {
      return;
    }
    stepToPlannedStone(match);
  } else if (buttons.confirmPressed) {
    beginAiming(match);
  } else if (buttons.upPressed) {
    selectPreviousStone(match);
  } else if (buttons.downPressed) {
    selectNextStone(match);
  }
  match.turn.turnStep = 0;
}

void aimThrow(MatchParts& match, const StepInput& input) {
  const CurlingButtons& buttons = input.buttons;
  if (computerPlays(match)) {
    aimAtPlan(match, buttons);
    return;
  }
  if (buttons.confirmPressed) {
    beginThrow(match);
  }
  if (buttons.right && match.turn.aim < AimRightLimit) {
    turnRight(match);
  }
  if (buttons.left && match.turn.aim >= AimLeftLimit) {
    turnLeft(match);
  }
  if (!buttons.left && !buttons.right) {
    match.turn.turnStep = 0;
  }
}

// tickCameraMoveTo: the camera goes to the stone (here at once).
void moveCameraToStone(MatchParts& match, const StepInput& /*input*/) {
  match.events.camera(current(match).position);
  match.turn.go(Phase::Power);
  match.turn.turnStep = 0;
}

void chargePower(MatchParts& match, const StepInput& input) {
  match.turn.power = shortOf(match.turn.power + match.rules->powerStep);
  if (match.turn.power >= match.rules->powerLimit) {
    match.turn.power = 0;
    match.turn.go(Phase::Aim);
    match.events.animate(match.turn.thrower(), StandAnimation);
  } else if (computerPlays(match)) {
    chargeToPlan(match, input.buttons);
  } else if (input.buttons.confirmPressed) {
    match.turn.go(Phase::Release);
    current(match).angle = match.turn.aim;
    current(match).spin = match.cast.facing(static_cast<std::size_t>(Player)).value_or(0);
  }
}

void releaseStone(MatchParts& match, const StepInput& /*input*/) {
  if (match.turn.team == 0) {
    match.events.animate(Player, PlayerRelease);
  } else {
    match.events.animate(Rival,
                         match.opponent == Opponent::Penguinmon ? FirstRelease : SecondRelease);
  }
  current(match).speed = shortOf(match.turn.power + match.rules->throwBonus);
  match.turn.go(Phase::Throwing);
  match.turn.counter = 0;
  match.events.emit(CurlingEvent::Kind::RollingSound, Bank, ReleaseSound);
  match.followFrom = current(match).position;
}

void startSliding(MatchParts& match, const StepInput& /*input*/) {
  if (match.turn.counter++ >= ThrowFrames) {
    match.turn.counter = 0;
    current(match).state = stone_state::Sliding;
    match.followFrom = current(match).position;
    match.turn.go(Phase::Rolling);
  }
}

// moveCameraByDiff: the camera moves by the thrown stone's step. The state runs before the stones
// move, so the camera trails the stone by a frame as in the original.
void followStone(MatchParts& match, const StepInput& /*input*/) {
  const Point at = current(match).position;
  match.events.emit(CurlingEvent::Kind::Follow, at.x - match.followFrom.x,
                    at.z - match.followFrom.z);
  match.followFrom = at;
}

} // namespace dwe::game::curling::flow
