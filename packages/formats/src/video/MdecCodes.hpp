#pragma once

#include <cstddef>
#include <cstdint>

namespace dwe::formats::video {

inline constexpr std::size_t BlocksPerMacroblock = 6; // Cr, Cb, Y0, Y1, Y2, Y3
inline constexpr std::size_t CoefficientCount = 64;

// An MDEC code: a run or quantisation scale in the top 6 bits, a 10-bit value below.
inline std::uint16_t mdecCode(unsigned top6, int bottom10) {
  return static_cast<std::uint16_t>((top6 << 10U) | (static_cast<unsigned>(bottom10) & 0x3FFU));
}

inline int signed10(unsigned value) {
  return static_cast<int>(value & 0x3FFU) - static_cast<int>((value & 0x200U) << 1U);
}

} // namespace dwe::formats::video
