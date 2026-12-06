#include <CurlingAimLine.hpp>

#include <cstddef>

#include "kar_math.hpp"

namespace dwe::game::curling {

namespace {

// The dots 200 apart, mirrored off the walls at 0x2EE, the shade's wave over 0xBF on 0x40, the gap
// three frames on each dot, the head turned a quarter less.
constexpr std::int32_t ArrowStep = 200;
constexpr std::int32_t ArrowWall = 0x2EE;
constexpr std::int32_t ArrowShadeSpan = 0xBF;
constexpr std::int32_t ArrowShadeBase = 0x40;
constexpr std::int32_t ArrowGapTop = 0x28;
constexpr std::int32_t ArrowGapFrames = 3;
constexpr std::int32_t ArrowHeadTurn = 0xC00;

std::int32_t mirroredOffWalls(std::int32_t x) {
  while (x < -ArrowWall || x > ArrowWall) {
    if (x < -ArrowWall) {
      x -= 2 * (x + ArrowWall);
    }
    if (x > ArrowWall) {
      x -= 2 * (x - ArrowWall);
    }
  }
  return x;
}

std::int32_t shadeOf(std::int32_t counter, std::size_t dot) {
  const std::int32_t step = static_cast<std::int32_t>(dot) * ArrowShadeSpan;
  std::int32_t shade = (counter + (step / 15)) & 0xFF;
  if (shade >= ArrowShadeSpan) {
    shade = (shade - ArrowShadeSpan) & 0xFF;
  }
  return shade + ArrowShadeBase;
}

} // namespace

void AimLine::update(TurnState& turn, std::int32_t facing, Point from) {
  if (turn.state < static_cast<std::int32_t>(Phase::Aim) ||
      turn.state >= static_cast<std::int32_t>(Phase::Power)) {
    arrow_.reset();
    return;
  }
  // Its counters are unsigned 16-bit: the shade's (the intro counter) moves by 0xBE a frame unless
  // it is 0, which goes to 0xFFFF; the gap's runs 0 to 0x28.
  const auto shadeCounter = static_cast<std::uint16_t>(turn.counter);
  turn.counter = shadeCounter != 0 ? static_cast<std::uint16_t>(shadeCounter - 1 + ArrowShadeSpan)
                                   : std::uint16_t{0xFFFF};
  if (gap_++ >= ArrowGapTop) {
    gap_ = 0;
  }
  AimArrow arrow;
  arrow.hidden = static_cast<std::size_t>(gap_ / ArrowGapFrames);
  for (std::size_t dot = 0; dot < AimDots; ++dot) {
    // RotMatrix about y then ApplyMatrixSV of (0, 0, -200 (i + 1)).
    const std::int32_t length = -ArrowStep * static_cast<std::int32_t>(dot + 1);
    arrow.dots.at(dot) = {.x = mirroredOffWalls(from.x + ((kar::rsin(facing) * length) >> 12)),
                          .z = from.z + ((kar::rcos(facing) * length) >> 12)};
    arrow.shades.at(dot) = shadeOf(turn.counter, dot);
  }
  const Point head = arrow.dots.back();
  const Point before = arrow.dots.at(AimDots - 2);
  arrow.headTurn = -((kar::ratan2(before.z - head.z, before.x - head.x) - ArrowHeadTurn) % 0x1000);
  arrow_ = arrow;
}

} // namespace dwe::game::curling
