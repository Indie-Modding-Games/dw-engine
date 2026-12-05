#include "opponent/OpponentShot.hpp"

#include <array>

#include "kar_math.hpp"

namespace dwe::game::curling {

namespace {

using kar::alongX;
using kar::alongZ;
using kar::distance;
using kar::ratan2;
using kar::roll;
using kar::shortOf;
using stone_state::Waiting;

// The spots the opponent aims at.
constexpr Point TargetCentre{.x = 0, .z = -0x6A4};
constexpr Point LeftRing{.x = -0x190, .z = -0x8FC};
constexpr Point RightRing{.x = 0x190, .z = -0x8FC};
constexpr Point DeepCentre{.x = 0, .z = -0x960};
constexpr Point DeepLeft{.x = -0x190, .z = -0x960};
constexpr Point FarBack{.x = -0x190, .z = -0xC1C};
constexpr std::int32_t BankPower = 0x960;
constexpr std::int32_t NoStone = 6;
constexpr std::int32_t AimJitter = 100;
// KAR_D_8005B418: the stone types each shot plan tries, in order.
constexpr std::array<std::array<std::int32_t, 4>, 2> ShotPlans{{{1, 0, 2, 3}, {3, 2, 0, 1}}};
// KAR_findClearShotAngle: the first opponent looks along its line 30 units at a time, the second
// 10; a stone closer than 151 blocks it. Assumption: a line that never gets past the target stops
// after this many steps (the original would loop for ever; its targets are always past it).
constexpr std::int32_t FirstLookStep = 30;
constexpr std::int32_t SecondLookStep = 10;
constexpr std::int32_t Blocked = 0x97;
constexpr std::int32_t LookLimit = 4096;
// KAR_aimBankShot: the stone's edge and the left wall's mirror.
constexpr std::int32_t StoneRadius = 150;
constexpr std::int32_t WallMirror = 0x2D5;
constexpr std::int32_t Hundred = 100;
constexpr std::uint32_t Keep = 98;

std::int32_t findUnusedStoneOfType(const Team& rival, std::int32_t type) {
  for (std::size_t index = 0; index < StonesPerTeam; ++index) {
    if (rival.stones.at(index).state == Waiting && rival.stones.at(index).type == type) {
      return static_cast<std::int32_t>(index);
    }
  }
  return -1;
}

// KAR_computeThrowPower: the power whose slide, friction on, covers the way from the opponent's
// mark to `at`.
std::int32_t computeThrowPower(const CurlingRules& rules, Opponent opponent, std::int32_t weight,
                               Point at) {
  const std::int32_t way = distance(OpponentMark.x - shortOf(at.x), OpponentMark.z - shortOf(at.z));
  const auto heavy = static_cast<std::uint32_t>(weight);
  std::uint32_t covered = 0;
  std::uint32_t speed = heavy;
  std::uint32_t value = speed * Hundred;
  while (covered < static_cast<std::uint32_t>(way)) {
    covered += speed / heavy;
    value = value * Hundred / Keep;
    speed = value / Hundred;
  }
  const std::size_t who = opponent == Opponent::Penguinmon ? 0 : 1;
  speed -= static_cast<std::uint32_t>(rules.opponentPowerOffsets.at(who));
  return static_cast<std::int32_t>(speed);
}

// KAR_aimBankShot: off the left wall into `at`'s side of the stone.
std::int32_t aimBankShot(const Stone& stone, Point at, Point hand) {
  const std::int32_t angle = ratan2(stone.position.z - at.z, stone.position.x - at.x);
  std::int32_t cx = stone.position.x + alongX(StoneRadius, angle);
  const std::int32_t cz = stone.position.z + alongZ(StoneRadius, angle);
  const std::int32_t past = cx + WallMirror;
  cx = -WallMirror - past;
  return ratan2(cz - hand.z, cx - hand.x);
}

// The first stone on the ice closer than a stone's width to (x, z).
const Stone* blockingStone(const AllTeams& teams, std::int32_t x, std::int32_t z) {
  for (const Team& team : teams) {
    for (const Stone& stone : team.stones) {
      if (stone.state > 0 && distance(x - stone.position.x, z - stone.position.z) < Blocked) {
        return &stone;
      }
    }
  }
  return nullptr;
}

} // namespace

OpponentShot::OpponentShot(MatchParts& match)
    : rules_{*match.rules}, opponent_{match.opponent}, teams_{match.rink.teams()},
      hand_{match.cast.opponentHand()}, last_{match.lastPlayerStone} {}

void OpponentShot::choose(ruleset::Random& random) {
  if (opponent_ == Opponent::Penguinmon) {
    chooseFirst(random);
  } else {
    chooseSecond(random);
  }
}

void OpponentShot::chooseFirst(ruleset::Random& random) {
  Team& rival = teams_.at(OpponentTeam);
  std::int32_t angle = findClearShotAngle(TargetCentre);
  if (angle != -1) {
    setShot(1, angle, TargetCentre);
    return;
  }
  Point at;
  // Ahead, it first knocks its own stone off the left ring (ring 4 + 0x10).
  if (teams_.at(PlayerTeam).score > rival.score) {
    angle = aimAtStoneInRing(OpponentTeam, ring_code::Opponent | 4, at);
    if (angle != -1) {
      setShot(0, angle, at);
      return;
    }
  }
  angle = aimAtStoneInRing(PlayerTeam, 2, at);
  if (angle != -1) {
    setShot(0, angle, at);
    return;
  }
  angle = findClearShotAngle(DeepLeft);
  if (angle != -1) {
    setShot(1, angle, DeepCentre);
    return;
  }
  setShot(0, aimAtRandomStone(random), DeepCentre);
  rival.plannedPower = BankPower;
}

void OpponentShot::chooseSecond(ruleset::Random& random) {
  if (teams_.at(OpponentTeam).thrown == 0) {
    if (!shootClear(LeftRing) && !shootClear(TargetCentre)) {
      shootNearCentre(random);
    }
    return;
  }
  if (!planPeggedStone()) {
    answerLastStone(random);
  }
}

// A spiked stone left in the rack goes straight at the target when the way is clear; whether it
// was planned.
bool OpponentShot::planPeggedStone() {
  Team& rival = teams_.at(OpponentTeam);
  for (std::size_t index = 0; index < StonesPerTeam; ++index) {
    const Stone& stone = rival.stones.at(index);
    if (stone.state != Waiting) {
      continue;
    }
    if (stone.type == PeggedType) {
      rival.plannedStone = static_cast<std::int32_t>(index);
      if (!shootClear(TargetCentre)) {
        rival.plannedStone = NoStone;
      }
      break;
    }
    rival.plannedStone = NoStone;
  }
  return rival.plannedStone != NoStone;
}

// The second opponent's answer to the player's last stone.
void OpponentShot::answerLastStone(ruleset::Random& random) {
  if (last_.type == PeggedType) {
    shootNearCentre(random);
    return;
  }
  if (last_.type < 0 || last_.type > PeggedType) {
    return;
  }
  if (last_.ring == ring_code::Minus || last_.ring == 0) {
    static_cast<void>(findClearShotAngle(LeftRing));
    setShot(1, toward(LeftRing), LeftRing);
  } else if (last_.state < 0) {
    shootNearCentre(random);
  } else if (roll(random, 2) != 0) {
    if (!shootClear(LeftRing)) {
      setShot(0, toward(last_.position),
              {.x = shortOf(last_.position.x), .z = shortOf(last_.position.z)});
    }
  } else {
    setShot(0, aimBankShot(last_, RightRing, hand_), RightRing);
    teams_.at(OpponentTeam).plannedPower = BankPower;
  }
}

// A straight shot at `at` when nothing blocks the way; whether it was planned.
bool OpponentShot::shootClear(Point at) {
  const std::int32_t angle = toward(at);
  if (angle != findClearShotAngle(at)) {
    return false;
  }
  setShot(1, angle, at);
  return true;
}

// At the target's centre, a little off one way or the other by the stones thrown.
void OpponentShot::shootNearCentre(ruleset::Random& random) {
  const std::int32_t angle = toward(TargetCentre);
  const std::int32_t jitter = roll(random, AimJitter);
  const bool odd = teams_.at(OpponentTeam).thrown % 2 != 0;
  setShot(0, odd ? angle + jitter : angle - jitter, TargetCentre);
}

std::int32_t OpponentShot::toward(Point at) const {
  return ratan2(at.z - shortOf(hand_.z), at.x - shortOf(hand_.x));
}

// KAR_setOpponentShot: the plan's first stone type still unthrown, its angle and the power that
// reaches `at`. The original reads an unset stone when none is left; here the shot stays as it
// was.
void OpponentShot::setShot(std::size_t plan, std::int32_t angle, Point at) {
  Team& rival = teams_.at(OpponentTeam);
  for (const std::int32_t type : ShotPlans.at(plan)) {
    const std::int32_t index = findUnusedStoneOfType(rival, type);
    if (index < 0) {
      continue;
    }
    rival.plannedStone = index;
    Stone& stone = rival.stones.at(static_cast<std::size_t>(index));
    stone.angle = angle;
    rival.plannedPower = shortOf(computeThrowPower(rules_, opponent_, stone.weight, at));
    return;
  }
}

// KAR_findClearShotAngle: the angle from the thrower to `at`; the first opponent gives -1 when a
// stone blocks the way, the second aims at the blocking stone from `at` instead.
std::int32_t OpponentShot::findClearShotAngle(Point at) const {
  const bool first = opponent_ == Opponent::Penguinmon;
  const Point from = first ? OpponentMark : hand_;
  std::int32_t px = shortOf(from.x);
  std::int32_t pz = shortOf(from.z);
  const std::int32_t x = shortOf(at.x);
  const std::int32_t z = shortOf(at.z);
  const std::int32_t angle = ratan2(z - pz, x - px);
  const std::int32_t step = first ? FirstLookStep : SecondLookStep;
  for (std::int32_t looked = 0; z < pz && looked < LookLimit; ++looked) {
    px = shortOf(px + shortOf(alongX(step, angle)));
    pz = shortOf(pz + shortOf(alongZ(step, angle)));
    if (const Stone* blocker = blockingStone(teams_, px, pz)) {
      return first ? -1 : ratan2(blocker->position.z - z, blocker->position.x - x);
    }
  }
  return angle;
}

std::int32_t OpponentShot::aimAtStoneInRing(std::size_t team, std::int32_t ring, Point& out) const {
  for (const Stone& stone : teams_.at(team).stones) {
    if (stone.state < stone_state::Pegged && stone.ring == ring) {
      const std::int32_t angle = findClearShotAngle(stone.position);
      out = {.x = shortOf(stone.position.x), .z = shortOf(stone.position.z)};
      return angle;
    }
  }
  return -1;
}

std::int32_t OpponentShot::aimAtRandomStone(ruleset::Random& random) const {
  if (last_.state < 0) {
    return ratan2(FarBack.z, FarBack.x);
  }
  std::array<const Stone*, StonesPerTeam> candidates{};
  std::int32_t count = 0;
  for (const Stone& stone : teams_.at(PlayerTeam).stones) {
    if (stone.state == stone_state::Sliding) {
      candidates.at(static_cast<std::size_t>(count++)) = &stone;
    }
  }
  Point at = TargetCentre;
  if (count != 0) {
    const Stone& picked = *candidates.at(static_cast<std::size_t>(roll(random, count)));
    at = {.x = shortOf(picked.position.x), .z = shortOf(picked.position.z)};
  }
  return ratan2(at.z - OpponentMark.z, at.x - OpponentMark.x);
}

} // namespace dwe::game::curling
