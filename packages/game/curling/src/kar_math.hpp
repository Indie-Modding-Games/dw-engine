#pragma once

#include <CoreOriginalMath.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>

// The integer maths the KAR overlay leans on: libgte rcos/rsin (4096 a turn, 4096 for 1), ratan2,
// SquareRoot0, its 16-bit stores and its rand() rolls.
namespace dwe::game::curling::kar {

inline constexpr std::int32_t Turn = 4096;
inline constexpr std::int32_t One = 4096;

[[nodiscard]] inline std::int32_t rcos(std::int32_t angle) {
  return core::original::rcos(angle);
}
[[nodiscard]] inline std::int32_t rsin(std::int32_t angle) {
  return core::original::rsin(angle);
}

// libgte ratan2 (from -2048 to 2048).
[[nodiscard]] inline std::int32_t ratan2(std::int32_t y, std::int32_t x) {
  return core::original::ratan2(y, x);
}

// kar.c: KAR_distance: SquareRoot0 of the sum of the squares, in 32 bits.
[[nodiscard]] inline std::int32_t distance(std::int32_t x, std::int32_t y) {
  const auto xx = static_cast<std::uint32_t>(x) * static_cast<std::uint32_t>(x);
  const auto yy = static_cast<std::uint32_t>(y) * static_cast<std::uint32_t>(y);
  return core::original::squareRoot0(xx + yy);
}

// `length` along `angle`: the original's `length * rcos(angle) / 4096`.
[[nodiscard]] inline std::int32_t alongX(std::int32_t length, std::int32_t angle) {
  return length * rcos(angle) / One;
}
[[nodiscard]] inline std::int32_t alongZ(std::int32_t length, std::int32_t angle) {
  return length * rsin(angle) / One;
}

// A value stored in one of the overlay's 16-bit fields.
[[nodiscard]] inline std::int32_t shortOf(std::int32_t value) {
  return static_cast<std::int16_t>(value);
}

// libc rand() % limit, as the overlay rolls.
[[nodiscard]] inline std::int32_t roll(ruleset::Random& random, std::int32_t limit) {
  return static_cast<std::int32_t>(random.next() % static_cast<std::uint32_t>(limit));
}

} // namespace dwe::game::curling::kar
