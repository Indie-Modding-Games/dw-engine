#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::formats::video {

// Reads a bitstream as libpress does: 16-bit little-endian words, most significant bit first. The
// words are read once up front: every code peeks at two of them.
class BitReader {
public:
  explicit BitReader(std::span<const std::byte> bytes);

  // Returns the next count bits (1 to 17) without taking them. Bits past the end read as 0;
  // overrun() tells.
  [[nodiscard]] std::uint32_t peek(unsigned count) const {
    const std::size_t word = position_ / 16;
    const std::uint32_t window = (wordAt(word) << 16U) | wordAt(word + 1);
    return (window << (position_ % 16)) >> (32U - count);
  }

  std::uint32_t read(unsigned count) {
    const std::uint32_t value = peek(count);
    position_ += count;
    return value;
  }

  void skip(unsigned count) { position_ += count; }

  [[nodiscard]] bool overrun() const { return position_ > bits_; }

private:
  [[nodiscard]] std::uint32_t wordAt(std::size_t word) const {
    return word < words_.size() ? words_[word] : 0;
  }

  std::vector<std::uint16_t> words_;
  std::size_t bits_;
  std::size_t position_ = 0;
};

// What a code means. DC size codes are all Value.
enum class CodeKind : std::uint8_t {
  Value,      // AC: a run and a level, followed by a sign bit
  EndOfBlock, // AC
  Escape,     // AC: followed by a 6-bit run and a 10-bit level
};

// A variable-length code of a lookup table, decoded by peeking a fixed number of bits.
struct VlcEntry {
  std::uint8_t length = 0; // 0: no code starts with these bits
  CodeKind kind = CodeKind::Value;
  std::uint8_t run = 0;
  std::uint8_t value = 0; // AC level or DC size
};

inline constexpr unsigned AcPeekBits = 16;
inline constexpr unsigned DcPeekBits = 8;

// The lookup tables, indexed by the next AcPeekBits or DcPeekBits bits.
const std::vector<VlcEntry>& acTable();
const std::vector<VlcEntry>& lumaDcTable();
const std::vector<VlcEntry>& chromaDcTable();

} // namespace dwe::formats::video
