#include <dwe/game/curling/curling.hpp>

#include <array>
#include <cstdlib>
#include <utility>

#include "kar_math.hpp"

// The stones on the ice: sliding, friction, walls and knocks (kar.c: KAR_tickStones,
// KAR_updateCollisions, KAR_bounceOffWall and the KAR_collide* family).
namespace dwe::game::curling {

namespace {

using kar::alongX;
using kar::alongZ;
using kar::distance;
using kar::ratan2;

// The stone states (KarStone.state).
constexpr std::int32_t Sliding = 1;
constexpr std::int32_t Pegged = 2;
constexpr std::int32_t Shaking = 3;
constexpr std::int32_t Out = -101;
constexpr std::int32_t PeggedType = 3;
constexpr std::int32_t Rolling = 0x0B;
constexpr std::int32_t RingsState = 0x0C;
constexpr std::int32_t AimSelectState = 5;

// Two stones touch closer than this; they are pushed apart to at least the next unit.
constexpr std::int32_t Touch = 0x96;
constexpr std::int32_t Apart = 0x97;
// KAR_updateCollisions: the frame is cut in ten steps (eleven tests).
constexpr std::int32_t Substeps = 10;
// KAR_resolveStoneCollision: a knock this hard (both speeds) sounds louder.
constexpr std::int32_t HardKnock = 0xBB8;
// KAR_checkStonesStopped: a stone at rest this far up the rink is out.
constexpr std::int32_t OutLine = 0xBE;
// KAR_getWallZone: the rink's walls. The sides at x -724 and 725 down to z -2000; below it the
// corner diagonals (z +- 2x < -3524) and the back wall (z < -2524); the front line at z 1125.
constexpr std::int32_t FrontLine = 0x465;
constexpr std::int32_t SideEnd = -0x7D0;
constexpr std::int32_t LeftWall = -0x2D4;
constexpr std::int32_t RightWall = 0x2D5;
constexpr std::int32_t Diagonal = -0xDC4;
constexpr std::int32_t DiagonalLeftEnd = 0x1AA;
constexpr std::int32_t DiagonalRightStart = 0x1A9;
constexpr std::int32_t BackWall = -0x9DC;
// KAR_bounceOffWall: the mirror lines of the side and back walls.
constexpr std::int32_t SideMirror = 0x2D5;
constexpr std::int32_t BackMirror = -0x9DD;
// KAR_findWallContact: the diagonals' line (z + 3525 +- 2x = 0).
constexpr std::int32_t DiagonalLine = 0xDC5;
constexpr std::int32_t HalfTurn = 0x800;
constexpr std::int32_t AngleMask = 0xFFF;
constexpr std::int32_t QuarterTurn = 0x400;
// The sounds of bank 8.
constexpr std::int32_t Bank = 8;
constexpr std::int32_t HardKnockSound = 1;
constexpr std::int32_t SoftKnockSound = 2;
constexpr std::int32_t WallSound = 3;
constexpr std::int32_t PegSound = 4;
// KAR_tickStones: a shaking pegged stone moves a tenth of its move.
constexpr std::int32_t ShakeDivisor = 10;
constexpr std::int32_t SpinStep = 0x14;
// An original bug: KAR_updateCollisions runs a knocked last step again until nothing
// touches, which two stones left inside each other never stop doing; it runs at most this often.
constexpr std::int32_t LastStepReruns = 8;
// The walks the original takes a unit at a time until two things part end after this many.
constexpr std::int32_t WalkLimit = 4 * Apart;

std::int32_t shortOf(std::int32_t value) {
  return static_cast<std::int16_t>(value);
}

// KAR_getWallZone: 0 inside, 1 left, 2 right, 3 and 4 the diagonals, 5 the back, 6 past the front.
std::int32_t wallZone(std::int32_t x, std::int32_t z) {
  x = shortOf(x);
  z = shortOf(z);
  if (z >= FrontLine) {
    return 6;
  }
  if (z >= SideEnd) {
    if (x < LeftWall) {
      return 1;
    }
    if (x >= RightWall) {
      return 2;
    }
  } else {
    if (z + (x * 2) < Diagonal && x < DiagonalLeftEnd) {
      return 3;
    }
    if (z - (x * 2) < Diagonal && x >= DiagonalRightStart) {
      return 4;
    }
    if (z < BackWall) {
      return 5;
    }
  }
  return 0;
}

// KAR_findWallContact: back along the stone's way until it is off the diagonal.
Point wallContact(const Stone& stone, bool right) {
  const std::int32_t back = (stone.angle + HalfTurn) & AngleMask;
  Point at;
  std::int32_t length = 0;
  std::int32_t side = 0;
  do {
    at.x = stone.position.x + alongX(length, back);
    at.z = stone.position.z + alongZ(length, back);
    ++length;
    side = right ? (at.z + DiagonalLine) - (at.x * 2) : (at.z + DiagonalLine) + (at.x * 2);
  } while (side <= 0 && length < WalkLimit);
  return at;
}

// KAR_reflectOffDiagonal.
void reflectOffDiagonal(Stone& stone, bool right) {
  const std::int32_t reversed = (stone.angle + HalfTurn) & AngleMask;
  const std::int32_t wall = right ? ratan2(1, -2) : ratan2(1, 2);
  stone.angle = (wall * 2) - reversed;
}

// KAR_placeAtContact: the rest of the frame's way from the contact, along the new angle.
void placeAtContact(Stone& stone, Point contact) {
  std::int32_t rest = distance(contact.x - stone.target.x, contact.z - stone.target.z);
  rest = distance(stone.target.z - stone.position.z, stone.target.x - stone.position.x) - rest;
  stone.position.x = contact.x + alongX(rest, stone.angle);
  stone.position.z = contact.z + alongZ(rest, stone.angle);
}

// The fix of the original's knock between two free stones (after the MIT-licensed
// dw1horizon project): they swap the part of their speed along the line between their centres
// and keep the rest, only when they close in, and stay where they touched for the rest of the
// frame. The original shared the speed by the angle alone and parted them by guessed amounts
// (KAR_collideRestingStone, KAR_collideMovingStones). Returns whether they were closing in.
bool exchangeAlongCentres(Stone& stoneA, Point a, Stone& stoneB, Point b) {
  const std::int32_t along = ratan2(b.z - a.z, b.x - a.x);
  const std::array<Stone*, 2> stones{&stoneA, &stoneB};
  std::array<std::int32_t, 2> normal{};
  std::array<std::int32_t, 2> tangent{};
  for (std::size_t i = 0; i < stones.size(); ++i) {
    if (stones.at(i)->speed > 0) {
      const std::int32_t off = (stones.at(i)->angle - along) & AngleMask;
      normal.at(i) = stones.at(i)->speed * kar::rcos(off) / kar::One;
      tangent.at(i) = stones.at(i)->speed * kar::rsin(off) / kar::One;
    }
  }
  if ((normal[0] * stoneB.weight) - (normal[1] * stoneA.weight) <= 0) {
    return false;
  }
  stoneA.position = stoneA.target = a;
  stoneB.position = stoneB.target = b;
  for (std::size_t i = 0; i < stones.size(); ++i) {
    const std::int32_t carried = normal.at(1 - i);
    stones.at(i)->speed = shortOf(distance(carried, tangent.at(i)));
    stones.at(i)->angle = (along + ratan2(tangent.at(i), carried)) & AngleMask;
  }
  return true;
}

} // namespace

void Match::tickStones() {
  for (std::size_t team = 0; team < Teams; ++team) {
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      Stone& stone = teams_.at(team).stones.at(index);
      if (stone.state != Shaking && stone.state != Pegged) {
        stone.target = stone.position;
      }
      if (state_ == AimSelectState) {
        if (std::cmp_equal(index, selected_) && std::cmp_equal(team, team_)) {
          stone.spin += SpinStep;
        } else {
          stone.spin = 0;
        }
      }
      if (stone.state <= 0 || stone.speed < 0) {
        continue;
      }
      const std::int32_t move = shortOf(stone.speed / stone.weight);
      stone.speed = shortOf(
          static_cast<std::int32_t>(static_cast<std::uint32_t>(stone.speed * rules_->frictionKeep) /
                                    static_cast<std::uint32_t>(rules_->frictionOf)));
      if (move < rules_->minMove) {
        stone.speed = 0;
      }
      if (stone.state < Shaking) {
        stone.position.x += alongX(move, stone.angle);
        stone.position.z += alongZ(move, stone.angle);
      }
      if (stone.state == Shaking) {
        if (stone.speed > 0) {
          const std::int32_t step = shortOf(move / ShakeDivisor);
          stone.angle -= HalfTurn;
          if (stone.angle < 0) {
            stone.angle += kar::Turn;
          }
          stone.position.x = stone.target.x + alongX(step, stone.angle);
          stone.position.z = stone.target.z + alongZ(step, stone.angle);
          if (step == 0) {
            stone.speed = 0;
          }
        } else {
          stone.speed = 0;
          stone.state = Pegged;
        }
      }
      if (stone.state == Sliding && move <= 0 && stone.type == PeggedType) {
        stone.state = Pegged;
        sound(Bank, PegSound);
      }
    }
  }
  updateCollisions();
}

void Match::checkStonesStopped() {
  if (state_ != Rolling) {
    return;
  }
  bool moving = false;
  for (Team& team : teams_) {
    for (Stone& stone : team.stones) {
      if (stone.state > 0) {
        if (stone.speed > 0) {
          moving = true;
          break;
        }
        stone.speed = 0;
      }
    }
  }
  if (!moving) {
    state_ = RingsState;
  }
  for (Team& team : teams_) {
    for (Stone& stone : team.stones) {
      if (stone.state > 0 && stone.position.z >= OutLine && stone.speed <= 0) {
        stone.state = Out;
      }
    }
  }
}

void Match::updateCollisions() {
  bounceOffWall();
  if (state_ != Rolling) {
    return;
  }
  constexpr std::size_t All = Teams * StonesPerTeam;
  std::array<Point, All> now{};
  std::array<Point, All> before{};
  const auto at = [this](std::size_t slot) -> Stone& {
    return teams_.at(slot / StonesPerTeam).stones.at(slot % StonesPerTeam);
  };
  bool collided = false;
  std::int32_t reruns = 0;
  for (std::int32_t step = 0; step <= Substeps; ++step) {
    for (std::size_t slot = 0; slot < All; ++slot) {
      const Stone& stone = at(slot);
      if (stone.state > 0) {
        now.at(slot).x =
            ((stone.target.x * (Substeps - step)) + (stone.position.x * step)) / Substeps;
        now.at(slot).z =
            ((stone.target.z * (Substeps - step)) + (stone.position.z * step)) / Substeps;
      }
    }
    for (std::size_t a = 0; a < All; ++a) {
      if (at(a).state <= 0) {
        continue;
      }
      for (std::size_t b = a + 1; b < All; ++b) {
        if (at(b).state <= 0) {
          continue;
        }
        if (distance(now.at(a).x - now.at(b).x, now.at(a).z - now.at(b).z) < Touch) {
          collided = true;
          if (step == 0) {
            resolveStoneCollision(at(b), now.at(b), at(a), now.at(a));
          } else {
            resolveStoneCollision(at(b), before.at(b), at(a), before.at(a));
          }
        }
      }
    }
    before = now;
    // A knock on the last step runs that step again.
    if (collided && step == Substeps && reruns < LastStepReruns) {
      --step;
      ++reruns;
    }
    collided = false;
  }
}

void Match::bounceOffWall() {
  for (Team& team : teams_) {
    for (Stone& stone : team.stones) {
      if (stone.state <= 0 || stone.speed == 0) {
        continue;
      }
      const std::int32_t zone = wallZone(stone.position.x, stone.position.z);
      if (zone > 0 && zone < 6) {
        sound(Bank, WallSound);
      }
      switch (zone) {
      case 1: {
        const std::int32_t past = stone.position.x + SideMirror;
        stone.position.x -= past * 2;
        stone.angle = HalfTurn - stone.angle;
        break;
      }
      case 2: {
        stone.angle = (kar::Turn + HalfTurn) - stone.angle;
        const std::int32_t past = stone.position.x - SideMirror;
        stone.position.x -= past * 2;
        break;
      }
      case 3:
      case 4: {
        const bool right = zone == 4;
        const Point contact = wallContact(stone, right);
        reflectOffDiagonal(stone, right);
        placeAtContact(stone, contact);
        break;
      }
      case 5: {
        stone.angle = -stone.angle;
        const std::int32_t past = BackMirror - stone.position.z;
        stone.position.z += past * 2;
        break;
      }
      case 6:
        if (stone.target.z < FrontLine) {
          sound(Bank, WallSound);
          stone.angle = -stone.angle;
          const std::int32_t past = stone.position.z - FrontLine;
          stone.position.z -= past * 2;
        }
        break;
      default:
        break;
      }
    }
  }
}

void Match::resolveStoneCollision(Stone& a, Point atA, Stone& b, Point atB) {
  const std::int32_t speed = shortOf(a.speed + b.speed);
  if (a.pegged() || b.pegged()) {
    sound(Bank, speed >= HardKnock ? HardKnockSound : SoftKnockSound);
    if (a.pegged()) {
      collidePeggedStone(a, atA, b, atB);
    } else {
      collidePeggedStone(b, atB, a, atA);
    }
  } else if (exchangeAlongCentres(a, atA, b, atB)) {
    sound(Bank, speed >= HardKnock ? HardKnockSound : SoftKnockSound);
  }
}

// KAR_collidePeggedStone: the mover glances off a fixed stone, which shakes with half its speed
// scaled by how square the knock was.
void Match::collidePeggedStone(Stone& pegged, Point a, Stone& mover, Point b) {
  const std::int32_t heading =
      ratan2(mover.target.z - mover.position.z, mover.target.x - mover.position.x) & AngleMask;
  const std::int32_t normal = ratan2(b.z - a.z, b.x - a.x) & AngleMask;
  std::int32_t bounce = (normal * 2) - heading;
  if (bounce >= kar::Turn) {
    bounce %= kar::Turn;
  }
  std::int32_t share = std::abs(normal - heading) % QuarterTurn;
  share = QuarterTurn - share;
  std::int32_t length = distance(mover.position.x - b.x, mover.position.z - b.z);
  length = share * length / QuarterTurn;
  std::int32_t gap = 0;
  do {
    mover.position.x = b.x + alongX(length, bounce);
    mover.position.z = b.z + alongZ(length, bounce);
    ++length;
    gap = distance(mover.position.x - pegged.position.x, mover.position.z - pegged.position.z);
  } while (gap < Apart && length < WalkLimit);
  const std::int32_t given = (mover.speed >> 1) * share / QuarterTurn;
  pegged.speed = shortOf(given);
  mover.speed = shortOf(mover.speed - given);
  pegged.angle = ratan2(mover.target.z - b.z, mover.target.x - b.x);
  mover.angle = bounce;
  pegged.state = Shaking;
  mover.target = b;
}

} // namespace dwe::game::curling
