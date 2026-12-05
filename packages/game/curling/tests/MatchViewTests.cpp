#include <Curling.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "CurlingTestSupport.hpp"

using namespace dwe::game::curling;
using namespace dwe::game::curling::testing;

namespace {

bool anyStoneDrawn(const Match& match) {
  for (std::size_t team = 0; team < Teams; ++team) {
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      if (match.stoneDrawn(team, index)) {
        return true;
      }
    }
  }
  return false;
}

} // namespace

TEST_CASE("stoneModelObject: KARRING's object by team and type, spiked stones plain in hand") {
  // KAR_setupMatch: type * 3 + KAR_D_8005AB80 {2, 1, 0}; KAR_beginAiming links a spiked stone to
  // its team's type 0 until KAR_tickStones pegs it (MAIN_D_80134A4C {11, 10, 9}).
  const auto object = [](std::size_t team, std::int32_t type, std::int32_t state) {
    Stone stone;
    stone.type = type;
    stone.state = state;
    return stoneModelObject(team, stone);
  };
  CHECK(object(PlayerTeam, 0, Waiting) == 2);
  CHECK(object(OpponentTeam, 0, Waiting) == 1);
  CHECK(object(ObstacleTeam, 0, Sliding) == 0);
  CHECK(object(OpponentTeam, 2, Waiting) == 7);
  CHECK(object(PlayerTeam, 1, Sliding) == 5);
  CHECK(object(PlayerTeam, 3, Waiting) == 11);
  CHECK(object(PlayerTeam, 3, 0) == 2);
  CHECK(object(OpponentTeam, 3, Sliding) == 1);
  CHECK(object(PlayerTeam, 3, 2) == 11);
  CHECK(object(OpponentTeam, 3, 3) == 10);
  CHECK(object(ObstacleTeam, 3, Sliding) == 9);
  for (std::size_t team = 0; team < Teams; ++team) {
    for (std::int32_t type = 0; type < 4; ++type) {
      CHECK(object(team, type, Waiting) < StoneModelObjects);
    }
  }
}

TEST_CASE("stoneDrawn: the racks fill one stone each ten frames after the start, then all show") {
  // KAR_renderScene: before the demonstration throw a stone i shows once the intro counter
  // (6 a frame in state 3) reaches i * 60 + 60; the opponent's rack shows while "Ready" blinks.
  const CurlingRules rules = originalRules();
  Random random{7};
  Match match{rules, Opponent::Penguinmon, random};
  std::array<std::int32_t, StonesPerTeam> firstShown{};
  firstShown.fill(-1);
  std::int32_t readyFrames = 0;
  playToSelect(match, random, [&](std::span<const CurlingEvent> /*events*/) {
    if (match.phase() == Phase::Prompt || match.phase() == Phase::Placing) {
      CHECK_FALSE(anyStoneDrawn(match));
    }
    if (match.phase() != Phase::Ready) {
      return;
    }
    ++readyFrames;
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      if (firstShown.at(index) < 0 && match.stoneDrawn(PlayerTeam, index)) {
        firstShown.at(index) = readyFrames;
        CHECK(match.stoneDrawn(OpponentTeam, index));
      }
    }
  });
  for (std::size_t index = 1; index < StonesPerTeam; ++index) {
    CAPTURE(index);
    REQUIRE(firstShown.at(index - 1) > 0);
    CHECK(firstShown.at(index) - firstShown.at(index - 1) == 10);
  }
  // Picking a stone: both racks show; a stone out of play does not.
  for (std::size_t index = 0; index < StonesPerTeam; ++index) {
    CHECK(match.stoneDrawn(PlayerTeam, index));
    CHECK(match.stoneDrawn(OpponentTeam, index));
  }
  auto teams = match.teams();
  teams.at(ObstacleTeam).stones.at(4).state = Out;
  match.setScene(teams, Phase::Select, PlayerTeam, 0);
  CHECK_FALSE(match.stoneDrawn(ObstacleTeam, 4));
}

TEST_CASE("hud: the scores' glyphs, the hand, the power chevrons and the start sign") {
  // KAR_renderScores: tens and units, the minus glyph for the tens under zero.
  CHECK(scoreGlyphs(0) == std::array<std::int32_t, 2>{0, 0});
  CHECK(scoreGlyphs(7) == std::array<std::int32_t, 2>{0, 7});
  CHECK(scoreGlyphs(12) == std::array<std::int32_t, 2>{1, 2});
  CHECK(scoreGlyphs(-3) == std::array<std::int32_t, 2>{MinusGlyph, 3});
  // KAR_renderPowerMeter: a chevron each 250, ten at most (measured: 1500 shows six).
  CHECK(powerChevrons(0) == 0);
  CHECK(powerChevrons(249) == 0);
  CHECK(powerChevrons(250) == 1);
  CHECK(powerChevrons(1500) == 6);
  CHECK(powerChevrons(2499) == 9);
  CHECK(powerChevrons(4000) == 10);

  const CurlingRules rules = originalRules();
  Random random{7};
  Match match{rules, Opponent::Penguinmon, random};
  CHECK_FALSE(match.hud().secondOpponent);
  // KAR_renderReadyPrompt: frames 8 to 15, 24 to 31 and 40 to 47 of state 3 show the sign.
  std::int32_t readyFrames = 0;
  std::int32_t shown = 0;
  playToSelect(match, random, [&](std::span<const CurlingEvent> /*events*/) {
    const HudView view = match.hud();
    CHECK(view.cursor.has_value() == (match.phase() == Phase::Select));
    CHECK_FALSE(view.gauge);
    if (match.phase() == Phase::Ready) {
      ++readyFrames;
      shown += view.ready ? 1 : 0;
    } else {
      CHECK_FALSE(view.ready);
    }
  });
  CHECK(readyFrames > 48);
  CHECK(shown == 24);
  // KAR_renderStoneCursor: the hand on the thrower's selected stone while picking.
  auto teams = match.teams();
  teams.at(PlayerTeam).score = -2;
  teams.at(OpponentTeam).score = 11;
  match.setScene(teams, Phase::Select, OpponentTeam, 3);
  HudView view = match.hud();
  REQUIRE(view.cursor);
  CHECK(view.cursor->team == 1);
  CHECK(view.cursor->row == 3);
  CHECK(view.scores.at(0) == std::array<std::int32_t, 2>{MinusGlyph, 2});
  CHECK(view.scores.at(1) == std::array<std::int32_t, 2>{1, 1});
  // KAR_renderPowerMeter: the gauge in states 8 and 9 only.
  match.setScene(teams, Phase::Power, PlayerTeam, 0);
  view = match.hud();
  CHECK_FALSE(view.cursor);
  REQUIRE(view.gauge);
  CHECK(view.gauge->team == 0);
  CHECK(view.gauge->chevrons == 0);
  match.setScene(teams, Phase::Release, OpponentTeam, 0);
  REQUIRE(match.hud().gauge);
  match.setScene(teams, Phase::Rolling, OpponentTeam, 0);
  CHECK_FALSE(match.hud().gauge);

  Match second{rules, Opponent::MetalMamemon, random};
  CHECK(second.hud().secondOpponent);
}
