#include "mechanics/movement/Facings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "mechanics/effects/effect_math.hpp"
#include "mechanics/movement/movement.hpp"

namespace dwe::game::battle {

namespace {

constexpr std::int32_t AngleMask = AngleUnitsPerTurn - 1;
constexpr std::int32_t EighthTurn = AngleUnitsPerTurn / 8;
// Below tan(pi / 8) the arctangent series converges fast enough.
constexpr double TanEighthPi = 0.41421356237309503;
constexpr int ArcTangentTerms = 12;

double arcTangentSeries(double t) {
  const double t2 = t * t;
  double power = t;
  double sum = 0.0;
  for (int k = 0; k < ArcTangentTerms; ++k) {
    sum += (k % 2 == 0 ? power : -power) / ((2.0 * k) + 1.0);
    power *= t2;
  }
  return sum;
}

// The arctangent of t in [0, 1], by its series: plain arithmetic, like sineOf.
double arcTangent(double t) {
  if (t > TanEighthPi) {
    return (Tau / 8.0) + arcTangentSeries((t - 1.0) / (t + 1.0));
  }
  return arcTangentSeries(t);
}

} // namespace

std::int64_t integerSqrt(std::int64_t value) {
  if (value <= 0) {
    return 0;
  }
  std::int64_t root = 0;
  std::int64_t bit = std::int64_t{1} << 62;
  while (bit > value) {
    bit >>= 2;
  }
  while (bit != 0) {
    if (value >= root + bit) {
      value -= root + bit;
      root = (root >> 1) + bit;
    } else {
      root >>= 1;
    }
    bit >>= 2;
  }
  return root;
}

// Sine and cosine for angles up to an eighth of a turn, by their series: plain arithmetic, so every
// platform gets the same result.
double sineOf(double x) {
  const double x2 = x * x;
  return x * (1.0 - ((x2 / 6.0) * (1.0 - ((x2 / 20.0) * (1.0 - (x2 / 42.0))))));
}

double cosineOf(double x) {
  const double x2 = x * x;
  return 1.0 - ((x2 / 2.0) * (1.0 - ((x2 / 12.0) * (1.0 - ((x2 / 30.0) * (1.0 - (x2 / 56.0)))))));
}

std::int32_t wrapAngle(std::int32_t angle) {
  return angle & AngleMask;
}

// The facing of an angle (forward is (sin, cos) in the original's axes, (sin, -cos) in world axes).
Facing facingOf(std::int32_t angle) {
  angle = wrapAngle(angle);
  const std::int32_t rest = angle % QuarterTurn;
  double sine = 0.0;
  double cosine = 0.0;
  if (rest <= EighthTurn) {
    const double x = Tau * rest / AngleUnitsPerTurn;
    sine = sineOf(x);
    cosine = cosineOf(x);
  } else {
    const double x = Tau * (QuarterTurn - rest) / AngleUnitsPerTurn;
    sine = cosineOf(x);
    cosine = sineOf(x);
  }
  switch (angle / QuarterTurn) {
  case 1:
    std::tie(sine, cosine) = std::pair{cosine, -sine};
    break;
  case 2:
    std::tie(sine, cosine) = std::pair{-sine, -cosine};
    break;
  case 3:
    std::tie(sine, cosine) = std::pair{-cosine, sine};
    break;
  default:
    break;
  }
  return {.x = static_cast<std::int32_t>(std::lround(sine * FacingScale)),
          .z = static_cast<std::int32_t>(std::lround(-cosine * FacingScale))};
}

// The angle of a facing (map.c: entityLookAtLocation's _atan).
std::int32_t angleOf(Facing facing) {
  const double sine = facing.x;
  const double cosine = -static_cast<double>(facing.z);
  if (sine == 0.0 && cosine == 0.0) {
    return 0;
  }
  const double s = std::abs(sine);
  const double c = std::abs(cosine);
  double angle = s <= c ? arcTangent(s / c) : (Tau / 4.0) - arcTangent(c / s);
  if (cosine < 0.0) {
    angle = (Tau / 2.0) - angle;
  }
  if (sine < 0.0) {
    angle = -angle;
  }
  return wrapAngle(static_cast<std::int32_t>(std::lround(angle * AngleUnitsPerTurn / Tau)));
}

// Turns from `from` toward `to` by at most `limit`, the shorter way (counterclockwise on a tie).
std::int32_t turnToward(std::int32_t from, std::int32_t to, std::int32_t limit) {
  std::int32_t turn = wrapAngle(to - from);
  if (turn > HalfTurn) {
    turn -= AngleUnitsPerTurn;
  }
  return wrapAngle(from + std::clamp(turn, -limit, limit));
}

// The angle from `from` toward `to` (math.c: _atan, as entityLookAtLocation calls it). _atan takes
// the original's z, which runs the other way, and its angles are half a turn from these.
std::int32_t angleToward(Point from, Point to) {
  return wrapAngle(effect_math::atan4096(from.z - to.z, to.x - from.x) - HalfTurn);
}

std::int64_t floorUnits(std::int64_t parts) {
  return parts >= 0 ? parts / FacingScale : -((-parts + FacingScale - 1) / FacingScale);
}

Point stepFrom(Point point, Facing facing, std::int32_t step) {
  return {.x = point.x +
               static_cast<std::int32_t>(static_cast<std::int64_t>(facing.x) * step / FacingScale),
          .z = point.z +
               static_cast<std::int32_t>(static_cast<std::int64_t>(facing.z) * step / FacingScale)};
}

Facing facingToward(Point from, Point to) {
  return facingOf(angleToward(from, to));
}

Point wholeUnits(std::int64_t x, std::int64_t z) {
  return {.x = static_cast<std::int32_t>(floorUnits(x)),
          .z = static_cast<std::int32_t>(-floorUnits(-z))};
}

Point unitRemainder(std::int64_t x, std::int64_t z, Point whole) {
  return {.x = static_cast<std::int32_t>(x - (static_cast<std::int64_t>(whole.x) * FacingScale)),
          .z = static_cast<std::int32_t>(z - (static_cast<std::int64_t>(whole.z) * FacingScale))};
}

Point bodyPointToward(Point at, Point toward, std::int32_t radius) {
  // The original's angle away from `toward` (_atan plus half a turn) turns (0, 0, radius) back
  // toward it; ApplyMatrixSV rounds down along the original's axes (world z runs the other way).
  const std::int32_t angle = effect_math::atan4096(at.z - toward.z, toward.x - at.x) + HalfTurn;
  const std::int64_t x = static_cast<std::int64_t>(effect_math::rsin(angle)) * radius;
  const std::int64_t z = static_cast<std::int64_t>(effect_math::rcos(angle)) * radius;
  return {.x = at.x + static_cast<std::int32_t>(floorUnits(x)),
          .z = at.z - static_cast<std::int32_t>(floorUnits(z))};
}

void lookAt(Fighter& fighter, Point point) {
  fighter.facing = facingToward(fighter.position, point);
}

bool turnForHit(Fighter& fighter, Point attack) {
  const std::int32_t facing = wrapAngle(angleOf(fighter.facing));
  const std::int32_t toward = angleToward(fighter.position, attack);
  // The three cases of the original come to the attack within a quarter turn either way.
  const std::int32_t apart = wrapAngle(toward - facing + HalfTurn) - HalfTurn;
  const bool fromBehind = !fighter.status.flattened && std::abs(apart) > QuarterTurn;
  // From behind it looks along the attack, the attack point's own _atan (not `toward` plus half a
  // turn: the two differ on the axes).
  fighter.facing = fromBehind ? facingToward(attack, fighter.position) : facingOf(toward);
  return fromBehind;
}

} // namespace dwe::game::battle
