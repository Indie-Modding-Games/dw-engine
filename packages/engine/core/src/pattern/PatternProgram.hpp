#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>

namespace dwe::core {

enum class PatternOp : std::uint8_t { Byte, Split, Jump, Start, End, Match };

struct PatternInstruction {
  PatternOp op = PatternOp::Match;
  std::bitset<256> set; // the bytes a Byte instruction takes
  std::size_t x = 0;
  std::size_t y = 0;
};

} // namespace dwe::core
