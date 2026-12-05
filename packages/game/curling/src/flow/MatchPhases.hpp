#pragma once

#include <CurlingMatchParts.hpp>
#include <CurlingTypes.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>

// KAR_tickMatchState as one named step per state of the match (Phase), grouped by the part of
// the turn they play: the intro, the throw and the turn's end.
namespace dwe::game::curling::flow {

// What a phase step reads this frame.
struct StepInput {
  const CurlingButtons& buttons;
  ruleset::Random& random;
};

// KAR_tickMatchState: the step of the match's state this frame.
void tickMatchState(MatchParts& match, const StepInput& input);
// KAR_setupMatch: the stones on the ice and in the racks, the player first to pick a stone.
void setupMatch(MatchParts& match, bool demonstration, ruleset::Random& random);

// The intro (IntroPhases.cpp): states 0 to 4.
void placeThrowers(MatchParts& match, const StepInput& input);
void askPlayOrRules(MatchParts& match, const StepInput& input);
void fillRacksForRules(MatchParts& match, const StepInput& input);
void fillRacksAfterReady(MatchParts& match, const StepInput& input);
void planDemonstrationThrow(MatchParts& match, const StepInput& input);

// The throw (ThrowPhases.cpp): states 5 to 0xB.
void selectStone(MatchParts& match, const StepInput& input);
void aimThrow(MatchParts& match, const StepInput& input);
void moveCameraToStone(MatchParts& match, const StepInput& input);
void chargePower(MatchParts& match, const StepInput& input);
void releaseStone(MatchParts& match, const StepInput& input);
void startSliding(MatchParts& match, const StepInput& input);
void followStone(MatchParts& match, const StepInput& input);

// The turn's end (TurnEndPhases.cpp): states 0xC to 0x14.
void readRings(MatchParts& match, const StepInput& input);
void countScore(MatchParts& match, const StepInput& input);
void showTarget(MatchParts& match, const StepInput& input);
void chooseNextThrower(MatchParts& match, const StepInput& input);
void startTurn(MatchParts& match, const StepInput& input);
void planOpponentShot(MatchParts& match, const StepInput& input);
void waitForBox(MatchParts& match, const StepInput& input);
void showComment(MatchParts& match, const StepInput& input);
void stayFinished(MatchParts& match, const StepInput& input);

// The stone the thrower holds or last threw.
[[nodiscard]] inline Stone& current(MatchParts& match) {
  return match.rink.stone(match.turn.stone());
}

// The animations (startAnimation) by character and the ones every thrower plays.
inline constexpr std::int32_t Player = 0;
inline constexpr std::int32_t Rival = 1;
inline constexpr std::int32_t Partner = 2;
inline constexpr std::int32_t StandAnimation = 0;
// The minigame's sound bank.
inline constexpr std::int32_t Bank = 8;

} // namespace dwe::game::curling::flow
