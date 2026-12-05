#include <ByteReader.hpp>
#include <VideoMdec.hpp>

#include <array>
#include <format>
#include <string>

#include "MdecCodes.hpp"
#include "MdecVlc.hpp"

namespace dwe::formats::video {

namespace {

constexpr std::uint16_t HeaderMarker = 0x3800;
constexpr std::uint16_t MaxQuantizationScale = 63;
constexpr int MinDc = -512;
constexpr int MaxDc = 511;

// Reads a version 3 DC difference: a size code, then that many bits; a leading 0 bit means a
// negative value. The difference counts in steps of 4.
core::Result<int> readDcDifference(BitReader& bits, const std::vector<VlcEntry>& table) {
  const VlcEntry& entry = table[bits.peek(DcPeekBits)];
  if (entry.length == 0) {
    return core::fail(std::format("unknown DC size code {:08b}", bits.peek(DcPeekBits)));
  }
  bits.skip(entry.length);
  const unsigned size = entry.value;
  if (size == 0) {
    return 0;
  }
  const auto value = static_cast<int>(bits.read(size));
  const bool negative = (value >> (size - 1)) == 0;
  return (negative ? value - ((1 << size) - 1) : value) * 4;
}

// The DC of a block: 10 bits in version 2; in version 3 a difference from the previous DC of the
// same plane (previousDc: Y, Cb, Cr).
core::Result<int> readDc(BitReader& bits, std::uint16_t version, std::size_t block,
                         std::array<int, 3>& previousDc) {
  if (version == 2) {
    return signed10(bits.read(10));
  }
  const bool chroma = block < 2;
  const auto difference = readDcDifference(bits, chroma ? chromaDcTable() : lumaDcTable());
  if (!difference) {
    return std::unexpected{difference.error()};
  }
  int& previous = previousDc[chroma ? 2 - block : 0];
  previous += *difference;
  if (previous < MinDc || previous > MaxDc) {
    return core::fail(std::format("the DC {} leaves -512..511", previous));
  }
  return previous;
}

// Reads the AC codes of a block up to its end of block, and appends them as MDEC codes.
core::Result<void> readAcCodes(BitReader& bits, std::vector<std::uint16_t>& codes) {
  const auto& ac = acTable();
  std::size_t index = 0;
  for (;;) {
    const VlcEntry& entry = ac[bits.peek(AcPeekBits)];
    if (entry.length == 0) {
      return core::fail(std::format("unknown AC code {:016b}", bits.peek(AcPeekBits)));
    }
    bits.skip(entry.length);
    if (entry.kind == CodeKind::EndOfBlock) {
      codes.push_back(MdecEndOfBlock);
      return {};
    }
    std::uint16_t code = 0;
    if (entry.kind == CodeKind::Escape) {
      code = static_cast<std::uint16_t>(bits.read(16));
    } else {
      const bool negative = bits.read(1) != 0;
      code = mdecCode(entry.run, negative ? -int{entry.value} : int{entry.value});
    }
    index += (code >> 10U) + 1U;
    if (index >= CoefficientCount) {
      return core::fail("the block passes 64 coefficients");
    }
    codes.push_back(code);
  }
}

core::Result<void> readBlockCodes(BitReader& bits, const BitstreamHeader& header, std::size_t block,
                                  std::array<int, 3>& previousDc,
                                  std::vector<std::uint16_t>& codes) {
  const auto dc = readDc(bits, header.version, block, previousDc);
  if (!dc) {
    return std::unexpected{dc.error()};
  }
  codes.push_back(mdecCode(header.quantizationScale, *dc));
  return readAcCodes(bits, codes);
}

} // namespace

core::Result<BitstreamHeader> readBitstreamHeader(std::span<const std::byte> bitstream) {
  const ByteReader reader{bitstream};
  const auto count = reader.u16(0);
  const auto marker = reader.u16(2);
  const auto scale = reader.u16(4);
  const auto version = reader.u16(6);
  if (!count || !marker || !scale || !version) {
    return core::fail(
        std::format("a frame of {} bytes is shorter than its header", bitstream.size()));
  }
  if (*marker != HeaderMarker) {
    return core::fail(std::format("the frame header has {:#06x} where 0x3800 goes", *marker));
  }
  if (*scale == 0 || *scale > MaxQuantizationScale) {
    return core::fail(std::format("the frame's quantisation scale {} is outside 1..63", *scale));
  }
  if (*version != 2 && *version != 3) {
    return core::fail(
        std::format("bitstream version {} is not supported (only 2 and 3)", *version));
  }
  return BitstreamHeader{.halfCodeCount = *count, .quantizationScale = *scale, .version = *version};
}

core::Result<std::vector<std::uint16_t>> decodeBitstream(std::span<const std::byte> bitstream,
                                                         std::size_t macroblockCount) {
  const auto header = readBitstreamHeader(bitstream);
  if (!header) {
    return std::unexpected{header.error()};
  }
  BitReader bits{bitstream.subspan(BitstreamHeaderSize)};
  std::vector<std::uint16_t> codes;
  codes.reserve(std::size_t{header->halfCodeCount} * 2);
  std::array<int, 3> previousDc{}; // Y, Cb, Cr
  for (std::size_t macroblock = 0; macroblock < macroblockCount; ++macroblock) {
    for (std::size_t block = 0; block < BlocksPerMacroblock; ++block) {
      if (auto read = readBlockCodes(bits, *header, block, previousDc, codes); !read) {
        return core::fail(
            std::format("macroblock {} block {}: {}", macroblock, block, read.error().message));
      }
    }
    if (bits.overrun()) {
      return core::fail(std::format("the bitstream ends inside macroblock {}", macroblock));
    }
  }
  const std::size_t expected = (((codes.size() + 1) / 2) + 31) & ~std::size_t{31};
  if (expected != header->halfCodeCount) {
    return core::fail(std::format("the frame gives {} MDEC codes, but its header counts {} words",
                                  codes.size(), header->halfCodeCount));
  }
  return codes;
}

} // namespace dwe::formats::video
