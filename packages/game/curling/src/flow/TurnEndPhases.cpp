#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "flow/MatchPhases.hpp"
#include "opponent/OpponentShot.hpp"

// KAR_tickMatchState's turn end: the rings read, the score tally, who throws next, the
// opponent's plan and comment, and the match's end.
namespace dwe::game::curling::flow {

namespace {

constexpr Point TargetCentre{.x = 0, .z = -0x6A4};
// The hint groups of the turn's end.
constexpr std::int32_t DemoEndHint = 3;
constexpr std::int32_t BehindHint = 4;
constexpr std::int32_t AheadHint = 5;
constexpr std::int32_t LevelHint = 6;
constexpr std::int32_t LostHint = 7;
constexpr std::int32_t WonHint = 8;
constexpr std::int32_t WinSound = 7;
constexpr std::int32_t LoseSound = 8;
// KAR_finishMatch: the throwers and the partner turn to face the camera and pose.
constexpr std::int32_t FinishFacing = 0x800;
constexpr std::int32_t PoseAnimation = 2;
constexpr auto AllThrown = static_cast<std::int32_t>(StonesPerTeam);

const Team& team(const MatchParts& match, std::size_t index) {
  return match.rink.teams().at(index);
}

Point throwerMark(const MatchParts& match) {
  return match.turn.team != 0 ? OpponentMark : PlayerMark;
}

// KAR_finishMatch.
void finishMatch(MatchParts& match) {
  if (match.turn.is(Phase::Finished)) {
    return;
  }
  match.turn.go(Phase::Finished);
  for (const std::int32_t who : {Player, Partner, Rival}) {
    match.cast.face(who, FinishFacing);
  }
  for (const std::int32_t who : {Player, Partner, Rival}) {
    match.events.animate(who, PoseAnimation);
  }
  const std::int32_t mine = team(match, PlayerTeam).score;
  if (mine > team(match, OpponentTeam).score) {
    match.result = mine >= match.rules->perfectScore ? 2 : 1;
  } else {
    match.result = 0;
  }
  match.events.emit(CurlingEvent::Kind::Finished, match.result);
}

// After the demonstration: the camera back to the thrower and the real match.
void startRealMatch(MatchParts& match, ruleset::Random& random) {
  match.events.camera(throwerMark(match));
  match.box.setPage(0);
  match.turn.go(Phase::Ready);
  setupMatch(match, false, random);
  match.turn.counter = 0;
}

// The one who threw fewer stones throws next; on a level count the opponent, unless the player
// is behind with stones left. It takes its first stone left in the rack.
void passTurn(MatchParts& match) {
  const Team& player = team(match, PlayerTeam);
  const Team& rival = team(match, OpponentTeam);
  if (player.thrown == rival.thrown) {
    match.turn.team = player.thrown == AllThrown || player.score >= rival.score ? 1 : 0;
  } else {
    match.turn.team = player.thrown < rival.thrown ? 0 : 1;
  }
  const auto& stones = team(match, static_cast<std::size_t>(match.turn.team)).stones;
  const auto waiting = std::ranges::find_if(
      stones, [](const Stone& stone) { return stone.state == stone_state::Waiting; });
  if (waiting != stones.end()) {
    match.turn.selected = static_cast<std::int32_t>(waiting - stones.begin());
  }
  match.turn.counter = 0;
  match.turn.power = 0;
  match.turn.go(Phase::Turn);
}

} // namespace

void readRings(MatchParts& match, const StepInput& /*input*/) {
  match.events.emit(CurlingEvent::Kind::SoundStop);
  match.rink.classifyRings();
  match.tally.registerThrown(match.rink, match.turn.stone());
  ++match.rink.teams().at(static_cast<std::size_t>(match.turn.team)).thrown;
  match.turn.go(Phase::Tally);
  for (std::size_t index = 0; index < ObstacleTeam; ++index) {
    Team& line = match.rink.teams().at(index);
    line.thrown = static_cast<std::int32_t>(std::ranges::count_if(
        line.stones, [](const Stone& stone) { return stone.state != stone_state::Waiting; }));
  }
}

void countScore(MatchParts& match, const StepInput& input) {
  if (match.tally.tick(input.buttons, match.rink, match.events)) {
    match.turn.go(match.box.page() != 0 ? Phase::DemoCamera : Phase::NextThrower);
  }
}

void showTarget(MatchParts& match, const StepInput& /*input*/) {
  match.events.camera(TargetCentre);
  match.turn.go(Phase::NextThrower);
}

void chooseNextThrower(MatchParts& match, const StepInput& input) {
  if (match.box.tickHint(DemoEndHint, input.buttons, match.events)) {
    return;
  }
  match.events.animate(Player, StandAnimation);
  match.events.animate(Rival, StandAnimation);
  if (match.turn.team == 0) {
    match.lastPlayerStone = current(match);
  }
  if (match.box.page() != 0) {
    startRealMatch(match, input.random);
  } else {
    passTurn(match);
  }
}

// The camera to the thrower; once every stone is thrown, the end's comment.
void startTurn(MatchParts& match, const StepInput& /*input*/) {
  match.events.camera(throwerMark(match));
  const Team& player = team(match, PlayerTeam);
  const Team& rival = team(match, OpponentTeam);
  if (player.thrown < AllThrown || rival.thrown < AllThrown) {
    match.turn.go(match.turn.team != 0 ? Phase::OpponentPlan : Phase::Select);
    return;
  }
  match.box.setPage(1);
  match.turn.go(Phase::Comment);
  const bool won = player.score > rival.score;
  match.events.sound(Bank, won ? WinSound : LoseSound);
  match.turn.counter = won ? WonHint : LostHint;
}

void planOpponentShot(MatchParts& match, const StepInput& input) {
  OpponentShot{match}.choose(input.random);
  match.turn.go(Phase::Comment);
  match.box.setPage(1);
  match.turn.power = 0;
  const std::int32_t mine = team(match, PlayerTeam).score;
  const std::int32_t theirs = team(match, OpponentTeam).score;
  match.turn.counter = mine > theirs ? AheadHint : mine == theirs ? LevelHint : BehindHint;
}

void waitForBox(MatchParts& match, const StepInput& /*input*/) {
  if (match.box.open()) {
    match.turn.go(Phase::Comment);
  }
}

// The opponent's comment before its throw, or the end's: then the match goes on or ends.
void showComment(MatchParts& match, const StepInput& input) {
  if (match.box.tickHint(match.turn.counter, input.buttons, match.events)) {
    return;
  }
  match.box.setPage(0);
  if (match.turn.counter >= LostHint) {
    finishMatch(match);
  } else {
    match.turn.go(Phase::Select);
    match.turn.counter = 0;
    match.turn.power = 0;
  }
}

void stayFinished(MatchParts& match, const StepInput& /*input*/) {
  match.turn.counter = 0;
  match.turn.power = 0;
  finishMatch(match);
}

} // namespace dwe::game::curling::flow
