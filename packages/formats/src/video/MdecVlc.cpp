#include "MdecVlc.hpp"

#include <ByteReader.hpp>

#include <array>
#include <string_view>

namespace dwe::formats::video {

BitReader::BitReader(std::span<const std::byte> bytes) : bits_(bytes.size() * 8) {
  const ByteReader reader{bytes};
  words_.reserve((bytes.size() + 1) / 2);
  for (std::size_t offset = 0; offset < bytes.size(); offset += 2) {
    words_.push_back(reader.u16(offset).value_or(reader.u8(offset).value_or(0)));
  }
}

namespace {

// The codes of a table as written in the standard: bits, run and level (AC) or size (DC).
struct VlcCode {
  std::string_view bits;
  std::uint8_t run;
  std::uint8_t value;
};

// The DCT coefficient codes of MPEG-1 (ISO/IEC 11172-2 table B.14, without the sign bit that
// follows each one), the table libpress builds in DecDCTvlcBuild.
constexpr auto AcCodes = std::to_array<VlcCode>({
    {.bits = "11", .run = 0, .value = 1},
    {.bits = "011", .run = 1, .value = 1},
    {.bits = "0100", .run = 0, .value = 2},
    {.bits = "0101", .run = 2, .value = 1},
    {.bits = "00101", .run = 0, .value = 3},
    {.bits = "00110", .run = 4, .value = 1},
    {.bits = "00111", .run = 3, .value = 1},
    {.bits = "000100", .run = 7, .value = 1},
    {.bits = "000101", .run = 6, .value = 1},
    {.bits = "000110", .run = 1, .value = 2},
    {.bits = "000111", .run = 5, .value = 1},
    {.bits = "0000100", .run = 2, .value = 2},
    {.bits = "0000101", .run = 9, .value = 1},
    {.bits = "0000110", .run = 0, .value = 4},
    {.bits = "0000111", .run = 8, .value = 1},
    {.bits = "00100000", .run = 13, .value = 1},
    {.bits = "00100001", .run = 0, .value = 6},
    {.bits = "00100010", .run = 12, .value = 1},
    {.bits = "00100011", .run = 11, .value = 1},
    {.bits = "00100100", .run = 3, .value = 2},
    {.bits = "00100101", .run = 1, .value = 3},
    {.bits = "00100110", .run = 0, .value = 5},
    {.bits = "00100111", .run = 10, .value = 1},
    {.bits = "0000001000", .run = 16, .value = 1},
    {.bits = "0000001001", .run = 5, .value = 2},
    {.bits = "0000001010", .run = 0, .value = 7},
    {.bits = "0000001011", .run = 2, .value = 3},
    {.bits = "0000001100", .run = 1, .value = 4},
    {.bits = "0000001101", .run = 15, .value = 1},
    {.bits = "0000001110", .run = 14, .value = 1},
    {.bits = "0000001111", .run = 4, .value = 2},
    {.bits = "000000010000", .run = 0, .value = 11},
    {.bits = "000000010001", .run = 8, .value = 2},
    {.bits = "000000010010", .run = 4, .value = 3},
    {.bits = "000000010011", .run = 0, .value = 10},
    {.bits = "000000010100", .run = 2, .value = 4},
    {.bits = "000000010101", .run = 7, .value = 2},
    {.bits = "000000010110", .run = 21, .value = 1},
    {.bits = "000000010111", .run = 20, .value = 1},
    {.bits = "000000011000", .run = 0, .value = 9},
    {.bits = "000000011001", .run = 19, .value = 1},
    {.bits = "000000011010", .run = 18, .value = 1},
    {.bits = "000000011011", .run = 1, .value = 5},
    {.bits = "000000011100", .run = 3, .value = 3},
    {.bits = "000000011101", .run = 0, .value = 8},
    {.bits = "000000011110", .run = 6, .value = 2},
    {.bits = "000000011111", .run = 17, .value = 1},
    {.bits = "0000000010000", .run = 10, .value = 2},
    {.bits = "0000000010001", .run = 9, .value = 2},
    {.bits = "0000000010010", .run = 5, .value = 3},
    {.bits = "0000000010011", .run = 3, .value = 4},
    {.bits = "0000000010100", .run = 2, .value = 5},
    {.bits = "0000000010101", .run = 1, .value = 7},
    {.bits = "0000000010110", .run = 1, .value = 6},
    {.bits = "0000000010111", .run = 0, .value = 15},
    {.bits = "0000000011000", .run = 0, .value = 14},
    {.bits = "0000000011001", .run = 0, .value = 13},
    {.bits = "0000000011010", .run = 0, .value = 12},
    {.bits = "0000000011011", .run = 26, .value = 1},
    {.bits = "0000000011100", .run = 25, .value = 1},
    {.bits = "0000000011101", .run = 24, .value = 1},
    {.bits = "0000000011110", .run = 23, .value = 1},
    {.bits = "0000000011111", .run = 22, .value = 1},
    {.bits = "00000000010000", .run = 0, .value = 31},
    {.bits = "00000000010001", .run = 0, .value = 30},
    {.bits = "00000000010010", .run = 0, .value = 29},
    {.bits = "00000000010011", .run = 0, .value = 28},
    {.bits = "00000000010100", .run = 0, .value = 27},
    {.bits = "00000000010101", .run = 0, .value = 26},
    {.bits = "00000000010110", .run = 0, .value = 25},
    {.bits = "00000000010111", .run = 0, .value = 24},
    {.bits = "00000000011000", .run = 0, .value = 23},
    {.bits = "00000000011001", .run = 0, .value = 22},
    {.bits = "00000000011010", .run = 0, .value = 21},
    {.bits = "00000000011011", .run = 0, .value = 20},
    {.bits = "00000000011100", .run = 0, .value = 19},
    {.bits = "00000000011101", .run = 0, .value = 18},
    {.bits = "00000000011110", .run = 0, .value = 17},
    {.bits = "00000000011111", .run = 0, .value = 16},
    {.bits = "000000000010000", .run = 0, .value = 40},
    {.bits = "000000000010001", .run = 0, .value = 39},
    {.bits = "000000000010010", .run = 0, .value = 38},
    {.bits = "000000000010011", .run = 0, .value = 37},
    {.bits = "000000000010100", .run = 0, .value = 36},
    {.bits = "000000000010101", .run = 0, .value = 35},
    {.bits = "000000000010110", .run = 0, .value = 34},
    {.bits = "000000000010111", .run = 0, .value = 33},
    {.bits = "000000000011000", .run = 0, .value = 32},
    {.bits = "000000000011001", .run = 1, .value = 14},
    {.bits = "000000000011010", .run = 1, .value = 13},
    {.bits = "000000000011011", .run = 1, .value = 12},
    {.bits = "000000000011100", .run = 1, .value = 11},
    {.bits = "000000000011101", .run = 1, .value = 10},
    {.bits = "000000000011110", .run = 1, .value = 9},
    {.bits = "000000000011111", .run = 1, .value = 8},
    {.bits = "0000000000010000", .run = 1, .value = 18},
    {.bits = "0000000000010001", .run = 1, .value = 17},
    {.bits = "0000000000010010", .run = 1, .value = 16},
    {.bits = "0000000000010011", .run = 1, .value = 15},
    {.bits = "0000000000010100", .run = 6, .value = 3},
    {.bits = "0000000000010101", .run = 16, .value = 2},
    {.bits = "0000000000010110", .run = 15, .value = 2},
    {.bits = "0000000000010111", .run = 14, .value = 2},
    {.bits = "0000000000011000", .run = 13, .value = 2},
    {.bits = "0000000000011001", .run = 12, .value = 2},
    {.bits = "0000000000011010", .run = 11, .value = 2},
    {.bits = "0000000000011011", .run = 31, .value = 1},
    {.bits = "0000000000011100", .run = 30, .value = 1},
    {.bits = "0000000000011101", .run = 29, .value = 1},
    {.bits = "0000000000011110", .run = 28, .value = 1},
    {.bits = "0000000000011111", .run = 27, .value = 1},
});
constexpr std::string_view EndOfBlockBits = "10";
constexpr std::string_view EscapeBits = "000001";

// The DC size codes of version 3 (ISO/IEC 11172-2 tables B.12 and B.13): the size is the number of
// bits of the difference that follows.
constexpr auto LumaDcCodes = std::to_array<VlcCode>({
    {.bits = "100", .run = 0, .value = 0},
    {.bits = "00", .run = 0, .value = 1},
    {.bits = "01", .run = 0, .value = 2},
    {.bits = "101", .run = 0, .value = 3},
    {.bits = "110", .run = 0, .value = 4},
    {.bits = "1110", .run = 0, .value = 5},
    {.bits = "11110", .run = 0, .value = 6},
    {.bits = "111110", .run = 0, .value = 7},
    {.bits = "1111110", .run = 0, .value = 8},
});
constexpr auto ChromaDcCodes = std::to_array<VlcCode>({
    {.bits = "00", .run = 0, .value = 0},
    {.bits = "01", .run = 0, .value = 1},
    {.bits = "10", .run = 0, .value = 2},
    {.bits = "110", .run = 0, .value = 3},
    {.bits = "1110", .run = 0, .value = 4},
    {.bits = "11110", .run = 0, .value = 5},
    {.bits = "111110", .run = 0, .value = 6},
    {.bits = "1111110", .run = 0, .value = 7},
    {.bits = "11111110", .run = 0, .value = 8},
});

// Fills every entry of a table indexed by the next peekBits bits that starts with the code.
void addCode(std::vector<VlcEntry>& table, unsigned peekBits, std::string_view bits,
             VlcEntry entry) {
  std::uint32_t prefix = 0;
  for (const char bit : bits) {
    prefix = (prefix << 1U) | (bit == '1' ? 1U : 0U);
  }
  const unsigned free = peekBits - static_cast<unsigned>(bits.size());
  entry.length = static_cast<std::uint8_t>(bits.size());
  for (std::uint32_t rest = 0; rest < (1U << free); ++rest) {
    table[(prefix << free) | rest] = entry;
  }
}

std::vector<VlcEntry> buildTable(unsigned peekBits, std::span<const VlcCode> codes) {
  std::vector<VlcEntry> table(std::size_t{1} << peekBits);
  for (const auto& code : codes) {
    addCode(table, peekBits, code.bits,
            VlcEntry{.length = 0, .kind = CodeKind::Value, .run = code.run, .value = code.value});
  }
  return table;
}

} // namespace

const std::vector<VlcEntry>& acTable() {
  static const std::vector<VlcEntry> table = [] {
    auto built = buildTable(AcPeekBits, AcCodes);
    addCode(built, AcPeekBits, EndOfBlockBits,
            VlcEntry{.length = 0, .kind = CodeKind::EndOfBlock, .run = 0, .value = 0});
    addCode(built, AcPeekBits, EscapeBits,
            VlcEntry{.length = 0, .kind = CodeKind::Escape, .run = 0, .value = 0});
    return built;
  }();
  return table;
}

const std::vector<VlcEntry>& lumaDcTable() {
  static const std::vector<VlcEntry> table = buildTable(DcPeekBits, LumaDcCodes);
  return table;
}

const std::vector<VlcEntry>& chromaDcTable() {
  static const std::vector<VlcEntry> table = buildTable(DcPeekBits, ChromaDcCodes);
  return table;
}

} // namespace dwe::formats::video
