#pragma once

#include <CurlingMatchParts.hpp>
#include <CurlingTurn.hpp>
#include <CurlingTypes.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace dwe::game::curling {

class Match {
public:
  // KAR_start: the match from the start (KAR_setupMatch(0)) against `opponent`.
  Match(const CurlingRules& rules, Opponent opponent, ruleset::Random& random);

  // One frame of the original (20 per second): KAR_tick's logic, then the stones' object tick
  // (KAR_tickStones), then where KAR_renderScene puts the stone in a hand.
  std::span<const CurlingEvent> tick(const CurlingButtons& buttons, ruleset::Random& random);

  // Whether KAR_renderScene draws stone `index` of `team` this frame: the opponent's rack shows
  // from the select phase on and only without a hint box (always while "Ready" blinks and from the
  // turn's end on), the racks fill one stone each 60 of the intro counter before the demonstration
  // throw, and a stone out (below -100) or blinking off in the tally (above 100) is not drawn.
  [[nodiscard]] bool stoneDrawn(std::size_t team, std::size_t index) const;

  // Where the stone in a hand rides (KAR_renderScene: the player's bone 9, the second opponent's
  // bone 4, the first opponent's position less 80 in x). Without a model the marks stand in.
  void setHands(Point player, Point opponent) { parts_.cast.setHands(player, opponent); }

  // Sets a scene, for tests and debug tools: these stones, the match in `phase` and `team` throwing
  // its stone `stone`. The stones out of their racks count as thrown before it, the player's first.
  void setScene(const AllTeams& teams, Phase phase, std::int32_t team, std::size_t stone);

  [[nodiscard]] Phase phase() const { return parts_.turn.phase(); }
  // The turn's registers: the state, the thrower and its stone, the aim, the power, the counter.
  [[nodiscard]] const TurnState& turn() const { return parts_.turn; }
  [[nodiscard]] const AllTeams& teams() const { return parts_.rink.teams(); }
  [[nodiscard]] Opponent opponent() const { return parts_.opponent; }
  // The facing (rotation.vy) the match gave a character (0 the player, 1 the opponent, 2 the
  // partner): both throwers 0 at the start and when they aim, turned against the aim while aiming
  // (KAR_turnAimLeft / KAR_turnAimRight), all three 0x800 at the end (KAR_finishMatch); nothing
  // until the match turns it.
  [[nodiscard]] std::optional<std::int32_t> facing(std::size_t who) const {
    return parts_.cast.facing(who);
  }
  // The aim's dotted line this frame, while the thrower aims (states 6 and 7).
  [[nodiscard]] const std::optional<AimArrow>& aimArrow() const { return parts_.arrow.arrow(); }
  // The play / rules prompt's highlighted option (0 play, 1 rules), while it is open.
  [[nodiscard]] std::optional<std::int32_t> promptOption() const {
    return parts_.box.promptOption(parts_.turn.is(Phase::Prompt));
  }
  // The hint page shown: its group and page (from 1), while a box is open.
  [[nodiscard]] std::optional<std::pair<std::int32_t, std::int32_t>> hint() const {
    return parts_.box.hint(parts_.turn.is(Phase::Prompt));
  }
  // The HUD's sprites this frame.
  [[nodiscard]] HudView hud() const;
  // Bit i set: ring i's map objects show this frame (KAR_updateRingMarkers).
  [[nodiscard]] std::uint32_t litRings() const { return parts_.litRings; }
  [[nodiscard]] bool finished() const { return parts_.turn.is(Phase::Finished); }
  // KAR_finishMatch: 2 a perfect win, 1 a win, 0 a loss.
  [[nodiscard]] std::int32_t result() const { return parts_.result; }

private:
  MatchParts parts_;
};

} // namespace dwe::game::curling
