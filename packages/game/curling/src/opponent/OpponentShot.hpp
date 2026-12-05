#pragma once

#include <CurlingMatchParts.hpp>
#include <CurlingTypes.hpp>
#include <RulesetRandom.hpp>

#include <cstddef>
#include <cstdint>

namespace dwe::game::curling {

// KAR_chooseOpponentShot and its helpers: the stone, the angle and the power of the opponent's
// next throw, from the stones on the ice. The first opponent shoots straight at the target when
// the way is clear, else at a stone in a ring or anywhere; the second answers the player's last
// stone.
class OpponentShot {
public:
  explicit OpponentShot(MatchParts& match);
  void choose(ruleset::Random& random);

private:
  void chooseFirst(ruleset::Random& random);
  void chooseSecond(ruleset::Random& random);
  bool planPeggedStone();
  void answerLastStone(ruleset::Random& random);
  bool shootClear(Point at);
  void shootNearCentre(ruleset::Random& random);
  [[nodiscard]] std::int32_t toward(Point at) const;
  void setShot(std::size_t plan, std::int32_t angle, Point at);
  [[nodiscard]] std::int32_t findClearShotAngle(Point at) const;
  std::int32_t aimAtStoneInRing(std::size_t team, std::int32_t ring, Point& out) const;
  [[nodiscard]] std::int32_t aimAtRandomStone(ruleset::Random& random) const;

  const CurlingRules& rules_;
  Opponent opponent_;
  AllTeams& teams_;
  Point hand_;
  const Stone& last_;
};

} // namespace dwe::game::curling
