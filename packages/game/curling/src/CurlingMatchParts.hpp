#pragma once

#include <CurlingAimLine.hpp>
#include <CurlingCast.hpp>
#include <CurlingEventLog.hpp>
#include <CurlingPromptBox.hpp>
#include <CurlingRink.hpp>
#include <CurlingScoreTally.hpp>
#include <CurlingTurn.hpp>
#include <CurlingTypes.hpp>

#include <cstdint>

namespace dwe::game::curling {

// The match's parts, each with its own data and behaviour; the phase steps of KAR_tickMatchState
// play them together.
struct MatchParts {
  const CurlingRules* rules = nullptr;
  Opponent opponent = Opponent::Penguinmon;
  TurnState turn{};
  Rink rink;
  PromptBox box{};
  ScoreTally tally{};
  AimLine arrow{};
  Cast cast{};
  EventLog events{};
  // The player's last thrown stone as the second opponent reads it (KAR_D_80063914).
  Stone lastPlayerStone{};
  // Where the thrown stone was on the frame before, for the camera that follows it
  // (KAR_D_800638F4).
  Point followFrom{};
  std::int32_t result = 0;
  std::uint32_t litRings = 0;
};

} // namespace dwe::game::curling
