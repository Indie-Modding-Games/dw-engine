#include <Curling.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "flow/MatchPhases.hpp"

// The match (kar.c: KAR_start, KAR_tick and the render calls that read the match's state); the
// state machine is in flow/, the stones in rink/ and the opponent in opponent/.
namespace dwe::game::curling {

namespace {

// KAR_renderReadyPrompt's blink.
constexpr std::int32_t ReadyBlinks = 0x30;
constexpr std::int32_t ReadyTop = 0x31;
constexpr std::int32_t RackShowStep = 0x3C;
constexpr std::int32_t HeldOffset = 0x50;
// KAR_handleAimScroll: the turn step past which Left and Right also scroll, and the pixels a frame
// across and along the rink.
constexpr std::int32_t ScrollTurnStep = 10;
constexpr std::int32_t ScrollAcross = 8;
constexpr std::int32_t ScrollAlong = 10;

// KAR_handleAimScroll: while the player aims, Up and Down scroll the view; Left and Right too once
// the aim turns fast (ten frames held) or a hint is open.
void handleAimScroll(MatchParts& match, const CurlingButtons& buttons) {
  const TurnState& turn = match.turn;
  if (!turn.is(Phase::Aim) || turn.team != 0) {
    return;
  }
  std::int32_t dx = 0;
  if (turn.turnStep >= ScrollTurnStep || turn.turnStep <= -ScrollTurnStep ||
      match.box.page() != 0) {
    dx += (buttons.left ? -ScrollAcross : 0) + (buttons.right ? ScrollAcross : 0);
  }
  const std::int32_t dy = (buttons.up ? -ScrollAlong : 0) + (buttons.down ? ScrollAlong : 0);
  if (dx != 0 || dy != 0) {
    match.events.emit(CurlingEvent::Kind::Scroll, dx, dy);
  }
}

// KAR_updateRingMarkers: a ring lights while a sliding stone of either team is over it, and in the
// tally while the counted stone shows in the ring it newly scored in.
std::uint32_t ringMarkers(const MatchParts& match) {
  if (match.turn.is(Phase::Rolling)) {
    return match.rink.ringsUnderSlidingStones();
  }
  if (match.turn.is(Phase::Tally)) {
    return match.tally.litRing(match.rink);
  }
  return 0;
}

// KAR_renderReadyPrompt's counter.
void blinkReady(TurnState& turn) {
  if (!turn.is(Phase::Ready)) {
    turn.blink = 0;
  } else if (turn.blink++ >= ReadyTop) {
    turn.blink = ReadyBlinks;
  }
}

// KAR_renderScene's tests before it places a stone in a hand.
bool shownThisFrame(const MatchParts& match, std::size_t team, std::size_t index) {
  const std::int32_t state = match.turn.state;
  if (team == OpponentTeam && state != static_cast<std::int32_t>(Phase::Ready) &&
      state < static_cast<std::int32_t>(Phase::Turn) &&
      (match.box.page() != 0 || state < static_cast<std::int32_t>(Phase::Select))) {
    return false;
  }
  return state >= static_cast<std::int32_t>(Phase::DemoThrow) ||
         match.turn.counter >= (static_cast<std::int32_t>(index) * RackShowStep) + RackShowStep;
}

// KAR_renderScene: a stone in a hand rides it (the stones it does not draw are not moved). It
// keeps no spin, but beside the first opponent: a thrown stone slides turned as that one faced
// when it let go, the others straight.
void placeHeldStone(MatchParts& match) {
  for (std::size_t team = 0; team < Teams; ++team) {
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      Stone& stone = match.rink.stone({.team = team, .index = index});
      if (stone.state != stone_state::InHand || !shownThisFrame(match, team, index)) {
        continue;
      }
      if (match.turn.team == 0) {
        stone.position = match.cast.playerHand();
        stone.spin = 0;
      } else if (match.opponent == Opponent::Penguinmon) {
        stone.position = {.x = OpponentMark.x - HeldOffset, .z = OpponentMark.z};
      } else {
        stone.position = match.cast.opponentHand();
        stone.spin = 0;
      }
    }
  }
}

} // namespace

Match::Match(const CurlingRules& rules, Opponent opponent, ruleset::Random& random)
    : parts_{.rules = &rules, .opponent = opponent, .rink = Rink{rules}} {
  // KAR_D_80063914 starts with the overlay's leftover bytes: a positive state, type 0 and ring
  // 0x52.
  parts_.lastPlayerStone.state = stone_state::Sliding;
  parts_.lastPlayerStone.ring = 0x52;
  flow::setupMatch(parts_, false, random);
}

std::span<const CurlingEvent> Match::tick(const CurlingButtons& buttons, ruleset::Random& random) {
  MatchParts& match = parts_;
  match.events.clear();
  match.box.advance();
  // KAR_tick.
  flow::tickMatchState(match, {.buttons = buttons, .random = random});
  const auto thrower = static_cast<std::size_t>(match.turn.thrower());
  match.arrow.update(match.turn, match.cast.facing(thrower).value_or(0),
                     flow::current(match).position);
  handleAimScroll(match, buttons);
  match.litRings = ringMarkers(match);
  blinkReady(match.turn);
  // KAR_checkStonesStopped.
  if (match.turn.is(Phase::Rolling) && match.rink.settle()) {
    match.turn.go(Phase::Rings);
  }
  // The stones' object tick (KAR_tickStones), gone once the match is over (KAR_finishMatch).
  if (!finished()) {
    match.rink.tick(match.turn, match.events);
  }
  placeHeldStone(match);
  return match.events.events();
}

bool Match::stoneDrawn(std::size_t team, std::size_t index) const {
  if (team >= Teams || index >= StonesPerTeam || !shownThisFrame(parts_, team, index)) {
    return false;
  }
  // GsSortObject4J skips a stone below -100 (out) or above 100 (blinking off).
  const std::int32_t state = parts_.rink.stone({.team = team, .index = index}).state;
  return state >= -stone_state::Blinking && state <= stone_state::Blinking;
}

void Match::setScene(const AllTeams& teams, Phase phase, std::int32_t team, std::size_t stone) {
  parts_.rink.teams() = teams;
  parts_.turn.go(phase);
  parts_.turn.team = team;
  parts_.turn.selected = static_cast<std::int32_t>(stone);
  // The stones out of their racks count as thrown before this one, the player's first.
  std::size_t order = 0;
  for (std::size_t line = 0; line < ObstacleTeam; ++line) {
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      const bool throwing = std::cmp_equal(line, team) && index == stone;
      if (!throwing && teams.at(line).stones.at(index).state != stone_state::Waiting &&
          order < (StonesPerTeam * 2) + 1) {
        parts_.tally.record(order++, {.team = line, .index = index});
      }
    }
  }
  parts_.turn.counter = 0;
  parts_.turn.power = 0;
  parts_.box.setPage(0);
}

std::array<std::int32_t, 2> scoreGlyphs(std::int32_t score) {
  // KAR_renderScores: lo = score % 10, hi = score / 10 (C's truncation), the minus under zero.
  const std::int32_t units = score % 10;
  const std::int32_t tens = score < 0 ? MinusGlyph : score / 10;
  return {tens, units < 0 ? -units : units};
}

std::int32_t powerChevrons(std::int32_t power) {
  // KAR_renderPowerMeter: chevron i (1 to 10) shows when 250 i <= power.
  std::int32_t chevrons = 0;
  for (std::int32_t step = 1; step <= PowerChevrons; ++step) {
    if (PowerChevronStep * step <= power) {
      chevrons = step;
    }
  }
  return chevrons;
}

HudView Match::hud() const {
  const TurnState& turn = parts_.turn;
  HudView view;
  view.scores = {scoreGlyphs(teams().at(PlayerTeam).score),
                 scoreGlyphs(teams().at(OpponentTeam).score)};
  if (turn.is(Phase::Select)) {
    view.cursor = HudView::Cursor{.team = turn.thrower(), .row = turn.selected};
  }
  if (turn.is(Phase::Power) || turn.is(Phase::Release)) {
    view.gauge = HudView::Gauge{.team = turn.thrower(), .chevrons = powerChevrons(turn.power)};
  }
  view.ready = turn.readyShown();
  view.secondOpponent = parts_.opponent == Opponent::MetalMamemon;
  return view;
}

std::size_t stoneModelObject(std::size_t team, const Stone& stone) {
  constexpr std::array<std::size_t, Teams> TeamModels{2, 1, 0};
  constexpr std::size_t Looks = 3;
  const std::size_t model = TeamModels.at(std::min(team, Teams - 1));
  const bool takenInHand =
      team != ObstacleTeam && stone.type == PeggedType &&
      (stone.state == stone_state::InHand || stone.state == stone_state::Sliding);
  if (takenInHand || stone.type < 0 || stone.type > PeggedType) {
    return model;
  }
  return (static_cast<std::size_t>(stone.type) * Looks) + model;
}

} // namespace dwe::game::curling
