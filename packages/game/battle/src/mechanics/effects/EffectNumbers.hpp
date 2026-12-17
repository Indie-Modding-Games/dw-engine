#pragma once

#include <RulesetRandom.hpp>

#include <cstdint>

// The fixed-point units, masks and sizes the effect scripts and the battle's particles share.
namespace dwe::game::battle {

inline constexpr std::int32_t One = 4096;
inline constexpr std::int32_t FixedShift = 12;
inline constexpr std::int32_t Quarter512 = 0x80;
inline constexpr std::int32_t ByteMask = 0xFF;
inline constexpr std::int32_t Int16Bytes = 2;
inline constexpr std::int32_t Int32Bytes = 4;
inline constexpr std::int32_t PairBytes = 8;
inline constexpr std::int32_t RateMask = 3;
// The ordering table's entries; a projected point's entry is SZ / 16 (BTL_projectPositionToScreen:
// otz << 2 >> 4).
inline constexpr std::int32_t OrderingTableEntries = 0x1000;
inline constexpr std::int32_t OrderShift = 4;
inline constexpr std::uint32_t RandMask = 0x7FFF;

// The console's rand(): 15 random bits.
inline std::int32_t rand15(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

// A value cut to the console's 16 bits.
inline std::int32_t int16(std::int32_t value) {
  return static_cast<std::int16_t>(value);
}

} // namespace dwe::game::battle
