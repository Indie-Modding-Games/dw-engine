#include <array>
#include <cstddef>

#include "flow/MatchPhases.hpp"

namespace dwe::game::curling::flow {

namespace {

using PhaseStep = void (*)(MatchParts&, const StepInput&);

// By Phase's number.
constexpr std::array<PhaseStep, 21> Steps{
    &placeThrowers,
    &askPlayOrRules,
    &fillRacksForRules,
    &fillRacksAfterReady,
    &planDemonstrationThrow,
    &selectStone,
    &aimThrow,
    &moveCameraToStone,
    &chargePower,
    &releaseStone,
    &startSliding,
    &followStone,
    &readRings,
    &countScore,
    &showTarget,
    &chooseNextThrower,
    &startTurn,
    &planOpponentShot,
    &waitForBox,
    &showComment,
    &stayFinished,
};

} // namespace

void tickMatchState(MatchParts& match, const StepInput& input) {
  const auto state = static_cast<std::size_t>(match.turn.state);
  if (state < Steps.size()) {
    Steps.at(state)(match, input);
  }
}

void setupMatch(MatchParts& match, bool demonstration, ruleset::Random& random) {
  match.rink.setup(demonstration, random);
  match.turn.selected = 0;
  match.turn.team = 0;
  match.turn.power = 0;
}

} // namespace dwe::game::curling::flow
