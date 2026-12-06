#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace dwe::core {

constexpr std::size_t Unbounded = std::numeric_limits<std::size_t>::max();

// A Byte instruction takes a set of bytes: ASCII ones from the pattern's characters and classes,
// and the bytes of UTF-8 sequences from '.'.
constexpr std::size_t ByteValues = 256;

// The tree a pattern is read into before it is compiled.
struct PatternNode {
  enum class Kind : std::uint8_t { Set, Start, End, Sequence, Alternation, Repeat };

  Kind kind = Kind::Sequence;
  std::bitset<ByteValues> set;
  std::vector<PatternNode> children;
  std::size_t min = 0;
  std::size_t max = 0;
};

} // namespace dwe::core
