#include <PartnerSteps.hpp>

#include <algorithm>

#include "motion/CollisionGrace.hpp"
#include "partner/PartnerUnits.hpp"

namespace dwe::game::field {

namespace {

// map.c: isRectInRect: the segment from (left, top) to (right, bottom) against a square of
// half-side `half` around `centre`; touching edges count.
bool segmentInSquare(OriginalPoint centre, std::int32_t half, std::int32_t left, std::int32_t top,
                     std::int32_t right, std::int32_t bottom) {
  return centre.x + half >= left && right >= centre.x - half && top >= centre.z - half &&
         bottom <= centre.z + half;
}

std::int32_t rowOf(std::int32_t z) {
  std::int32_t row = (OriginalGridOrigin - 1) - originalCellIndex(z);
  if (z < 0) {
    ++row;
  }
  return row;
}

std::int32_t columnOf(std::int32_t x) {
  std::int32_t column = originalCellIndex(x) + OriginalGridOrigin;
  if (x < 0) {
    --column;
  }
  return column;
}

} // namespace

std::int32_t PartnerSteps::closeness(OriginalPoint partner, OriginalPoint player) const {
  const std::int64_t dx = player.x - partner.x;
  const std::int64_t dz = player.z - partner.z;
  const std::int64_t distance = (dx * dx) + (dz * dz);
  const std::int64_t walk = radius_ * 5 / 2;
  const std::int64_t run = radius_ * 7 / 2;
  if (distance > run * run) {
    return 0;
  }
  return distance >= walk * walk ? 1 : 2;
}

bool PartnerSteps::mapBlocks(const assets::MapCollision& map, OriginalPoint at,
                             OriginalPoint step) const {
  // map.c: checkMapCollision (map_collision.c: checkMapCollisionX/Z): the leading edge of the
  // partner's square, half its radius to each side, on each axis it moves along.
  const std::int32_t half = radius_ / 2;
  const auto blocked = [&](std::int32_t column, std::int32_t row) {
    return (map.value({.column = column, .row = row}) & assets::MapCollision::BlockedBit) != 0;
  };
  if (step.z != 0) {
    const std::int32_t row = rowOf(step.z > 0 ? at.z + radius_ : at.z - radius_);
    for (std::int32_t column = columnOf(at.x - half); column <= columnOf(at.x + half); ++column) {
      if (blocked(column, row)) {
        return true;
      }
    }
  }
  if (step.x != 0) {
    const std::int32_t column = columnOf(step.x < 0 ? at.x - radius_ : at.x + radius_);
    for (std::int32_t row = rowOf(at.z + half); row <= rowOf(at.z - half); ++row) {
      if (blocked(column, row)) {
        return true;
      }
    }
  }
  return false;
}

bool PartnerSteps::playerBlocks(const PartnerFrame& frame, OriginalPoint to,
                                OriginalPoint step) const {
  // entityCheckEntityCollision: the leading edges of the partner's square against the player's.
  const std::int32_t left = to.x - radius_;
  const std::int32_t right = to.x + radius_;
  const std::int32_t near = to.z + radius_;
  const std::int32_t far = to.z - radius_;
  const std::int32_t half = frame.playerRadius;
  return (step.x < 0 && segmentInSquare(frame.player, half, left, near, left, far)) ||
         (step.x > 0 && segmentInSquare(frame.player, half, right, near, right, far)) ||
         (step.z < 0 && segmentInSquare(frame.player, half, left, far, right, far)) ||
         (step.z > 0 && segmentInSquare(frame.player, half, left, near, right, near));
}

PartnerBlocker PartnerSteps::check(const PartnerFrame& frame, const PartnerBody& body,
                                   bool pastPlayer) const {
  const OriginalPoint to = body.ahead();
  const OriginalPoint position = body.position();
  const std::int32_t rotation = body.rotation();
  OriginalPoint step{.x = to.x - position.x, .z = to.z - position.z};
  if (rotation == OriginalQuarterTurn || rotation == OriginalThreeQuarters) {
    step.z = 0;
  }
  if (rotation == 0 || rotation == OriginalHalfTurn) {
    step.x = 0;
  }
  if (frame.map != nullptr && mapBlocks(*frame.map, to, step)) {
    return PartnerBlocker::Map;
  }
  if (!pastPlayer && playerBlocks(frame, to, step)) {
    return PartnerBlocker::Player;
  }
  if ((step.x != 0 || step.z != 0) && frame.npcBlocks && frame.npcBlocks(position, to)) {
    return PartnerBlocker::Npc;
  }
  return PartnerBlocker::None;
}

void PartnerSteps::grace(const PartnerFrame& frame, PartnerBody& body) const {
  std::uint8_t& held = body.playing().held;
  std::int32_t& rotation = body.rotation();
  held = 0;
  if (check(frame, body, true) == PartnerBlocker::None) {
    return;
  }
  const std::int32_t start = rotation;
  std::uint8_t sides = 0;
  for (const std::int32_t side :
       GraceRotations.at(static_cast<std::size_t>(start / (OriginalHalfTurn / 4)))) {
    rotation = side;
    if (check(frame, body, true) != PartnerBlocker::None) {
      sides =
          static_cast<std::uint8_t>(sides | (NoStepTowardMinusZ << (side / OriginalQuarterTurn)));
      continue;
    }
    const std::int32_t clockwise = (start - side + OriginalTurn) & OriginalAngleMask;
    const std::int32_t counter = (side - start + OriginalTurn) & OriginalAngleMask;
    if (clockwise < counter) {
      rotation = (start - std::min(clockwise, GraceTurn) + OriginalTurn) & OriginalAngleMask;
    } else {
      rotation = (start + std::min(counter, GraceTurn)) & OriginalAngleMask;
    }
    held = sides;
    return;
  }
  rotation = (start + StuckTurn) & OriginalAngleMask;
  held = HeldStep;
}

} // namespace dwe::game::field
