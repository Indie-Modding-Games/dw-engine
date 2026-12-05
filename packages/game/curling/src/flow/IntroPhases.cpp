#include <cstddef>
#include <cstdint>

#include "flow/MatchPhases.hpp"
#include "kar_math.hpp"

// KAR_tickMatchState's intro: the throwers to their marks, the play / rules prompt, the racks
// filling and the demonstration's planned throw.
namespace dwe::game::curling::flow {

namespace {

constexpr std::int32_t ReadyBlinks = 0x30;
constexpr std::int32_t IntroStep = 6;
constexpr std::int32_t IntroEnd = 0x169;
constexpr std::int32_t DemoPower = 0x7D0;
constexpr Point DemoAim{.x = 0x190, .z = -0xC1C};

// The racks fill as the intro counter runs; at its end the match goes on to `next`.
void advanceIntro(MatchParts& match, Phase next) {
  match.turn.counter = static_cast<std::uint16_t>(match.turn.counter + IntroStep);
  if (match.turn.counter >= IntroEnd) {
    match.turn.counter = 0;
    match.turn.go(next);
  }
}

} // namespace

void placeThrowers(MatchParts& match, const StepInput& /*input*/) {
  match.turn.counter = 0;
  match.events.animate(Player, StandAnimation);
  match.events.animate(Rival, StandAnimation);
  match.cast.face(Player, 0);
  match.cast.face(Rival, 0);
  match.turn.go(Phase::Prompt);
  match.box.setPage(0);
}

void askPlayOrRules(MatchParts& match, const StepInput& input) {
  switch (match.box.tickYesNo(input.buttons, match.events)) {
  case 1:
    match.turn.go(Phase::Ready);
    match.box.setPage(0);
    break;
  case 2:
    match.turn.go(Phase::Demo);
    match.box.setPage(0);
    setupMatch(match, true, input.random);
    break;
  default:
    break;
  }
}

void fillRacksForRules(MatchParts& match, const StepInput& /*input*/) {
  advanceIntro(match, Phase::DemoThrow);
}

void fillRacksAfterReady(MatchParts& match, const StepInput& /*input*/) {
  if (match.turn.blink >= ReadyBlinks) {
    advanceIntro(match, Phase::Select);
  }
}

void planDemonstrationThrow(MatchParts& match, const StepInput& input) {
  match.box.setPage(1);
  match.turn.go(Phase::Select);
  Team& player = match.rink.teams().at(PlayerTeam);
  player.plannedStone = kar::roll(input.random, static_cast<std::int32_t>(StonesPerTeam));
  player.plannedPower = DemoPower;
  player.stones.at(static_cast<std::size_t>(player.plannedStone)).angle =
      kar::ratan2(DemoAim.z, DemoAim.x);
}

} // namespace dwe::game::curling::flow
