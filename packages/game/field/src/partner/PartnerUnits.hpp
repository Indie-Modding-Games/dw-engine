#pragma once

#include <cstdint>

namespace dwe::game::field {

// The original's angles (4096 a turn) and its collision cells around the grid's origin.
inline constexpr std::int32_t OriginalAngleMask = 0xFFF;
inline constexpr std::int32_t OriginalQuarterTurn = 0x400;
inline constexpr std::int32_t OriginalHalfTurn = 0x800;
inline constexpr std::int32_t OriginalThreeQuarters = 0xC00;
inline constexpr std::int32_t OriginalTurn = 0x1000;
inline constexpr std::int32_t OriginalCellSize = 100;
inline constexpr std::int32_t OriginalGridOrigin = 50;

// anim.c: animFlag bit 1 (no step) and the bits collisionGrace sets for each blocked side.
inline constexpr std::uint8_t HeldStep = 2;
inline constexpr std::uint8_t NoStepTowardMinusZ = 8;
inline constexpr std::uint8_t NoStepTowardMinusX = 0x10;
inline constexpr std::uint8_t NoStepTowardPlusZ = 0x20;
inline constexpr std::uint8_t NoStepTowardPlusX = 0x40;

// The original's integer division (toward zero), for its cell maths.
[[nodiscard]] constexpr std::int32_t originalCellIndex(std::int32_t value) {
  return value / OriginalCellSize;
}

} // namespace dwe::game::field
