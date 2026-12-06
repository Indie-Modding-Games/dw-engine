#include <VideoMdec.hpp>

#include <algorithm>
#include <format>

#include "MdecCodes.hpp"

namespace dwe::formats::video {

namespace {

// The quantisation matrix libpress gives the MDEC (DecDCTReset): the default intra matrix of MPEG-1
// with a DC weight of 2, in natural order.
constexpr std::array<std::uint8_t, CoefficientCount> QuantizationMatrix = {
    2,  16, 19, 22, 26, 27, 29, 34, //
    16, 16, 22, 24, 27, 29, 34, 37, //
    19, 22, 26, 27, 29, 34, 34, 38, //
    22, 22, 26, 27, 29, 34, 37, 40, //
    22, 26, 27, 29, 32, 35, 40, 48, //
    26, 27, 29, 32, 35, 40, 48, 58, //
    26, 27, 29, 34, 38, 46, 56, 69, //
    27, 29, 35, 38, 46, 56, 69, 83, //
};

// The natural index of each coefficient in transmission order: the diagonals of the block,
// alternating direction.
constexpr std::array<std::uint8_t, CoefficientCount> makeZigZag() {
  std::array<std::uint8_t, CoefficientCount> order{};
  std::size_t next = 0;
  for (int diagonal = 0; diagonal < 15; ++diagonal) {
    for (int step = 0; step <= diagonal; ++step) {
      const int row = diagonal % 2 == 0 ? diagonal - step : step;
      const int column = diagonal - row;
      if (row < 8 && column < 8) {
        order[next++] = static_cast<std::uint8_t>((row * 8) + column);
      }
    }
  }
  return order;
}
constexpr std::array<std::uint8_t, CoefficientCount> ZigZag = makeZigZag();

// The IDCT matrix as the MDEC uses it, indexed [sample * 8 + frequency]: libpress's table
// (IdctTable, floor and not rounding, as in the library) transposed, and shifted right by 3 as the
// MDEC keeps it.
constexpr std::array<std::int32_t, CoefficientCount> makeIdctMatrix() {
  std::array<std::int32_t, CoefficientCount> matrix{};
  for (std::size_t x = 0; x < 8; ++x) {
    for (std::size_t u = 0; u < 8; ++u) {
      matrix[(x * 8) + u] = IdctTable[(u * 8) + x] >> 3;
    }
  }
  return matrix;
}
constexpr std::array<std::int32_t, CoefficientCount> IdctMatrix = makeIdctMatrix();

// The MDEC keeps 9 bits of a result and saturates them to a signed byte.
int wrapToByte(int value) {
  const auto nineBits = static_cast<int>(static_cast<unsigned>(value) & 0x1FFU);
  return std::clamp(nineBits >= 0x100 ? nineBits - 0x200 : nineBits, -128, 127);
}

// Stores a dequantised level as the MDEC does: times 16 with a bias of 8 towards zero, saturated to
// 15 bits. A zero quantisation (libpress never gives one) stores the level times 32.
std::int16_t storeCoefficient(int level, int dequantized, int quantization) {
  int value = level * 32;
  if (quantization != 0) {
    int bias = 0;
    if (level != 0) {
      bias = level < 0 ? 8 : -8;
    }
    value = (dequantized * 16) + bias;
  }
  return static_cast<std::int16_t>(std::clamp(value, -0x4000, 0x3FFF));
}

// Reads one block's codes from the MDEC's input and fills its coefficients in natural order, each
// as dequantize says. Padding codes before a block are skipped; a run that passes the last
// coefficient ends the block, as on the hardware. dequantize(level, scale, natural) gives a
// coefficient; the DC takes scale 0.
template <typename Coefficients, typename Dequantize>
core::Result<void> readCoefficients(std::span<const std::uint16_t> codes, std::size_t& position,
                                    Coefficients& coefficients, Dequantize dequantize) {
  coefficients.fill(0);
  while (position < codes.size() && codes[position] == MdecEndOfBlock) {
    ++position;
  }
  if (position >= codes.size()) {
    return core::fail("the MDEC codes end before the last block");
  }
  const unsigned first = codes[position++];
  const auto scale = static_cast<int>(first >> 10U);
  coefficients[ZigZag[0]] = dequantize(signed10(first), 0, ZigZag[0]);
  std::size_t index = 1;
  while (index < CoefficientCount) {
    if (position >= codes.size()) {
      return core::fail("the MDEC codes end inside a block");
    }
    const unsigned code = codes[position++];
    if (code == MdecEndOfBlock) {
      break;
    }
    index += code >> 10U;
    if (index < CoefficientCount) {
      const std::uint8_t natural = ZigZag[index];
      coefficients[natural] = dequantize(signed10(code), scale, natural);
      ++index;
    }
  }
  return {};
}

// The MDEC's dequantisation. The DC takes the matrix's first weight but not the scale.
core::Result<void> readBlock(std::span<const std::uint16_t> codes, std::size_t& position,
                             std::array<std::int16_t, CoefficientCount>& coefficients) {
  return readCoefficients(
      codes, position, coefficients, [](int level, int scale, std::uint8_t natural) {
        if (natural == ZigZag[0]) {
          return storeCoefficient(level, level * QuantizationMatrix[0], QuantizationMatrix[0]);
        }
        const int quantization = scale * QuantizationMatrix[natural];
        return storeCoefficient(level, (level * quantization) >> 3, quantization);
      });
}

// Exact dequantisation: each coefficient times 8 (DC: dc * weight * 8, AC: level * scale *
// weight), so nothing is rounded before the IDCT.
core::Result<void> readPreciseBlock(std::span<const std::uint16_t> codes, std::size_t& position,
                                    std::array<std::int32_t, CoefficientCount>& coefficients) {
  return readCoefficients(codes, position, coefficients,
                          [](int level, int scale, std::uint8_t natural) {
                            if (natural == ZigZag[0]) {
                              return level * QuantizationMatrix[0] * 8;
                            }
                            return level * scale * QuantizationMatrix[natural];
                          });
}

template <typename Sample, typename Value, typename Convert>
void placeSamples(const std::array<Sample, CoefficientCount>& samples, std::vector<Value>& plane,
                  std::size_t planeWidth, std::size_t left, std::size_t top, Convert convert) {
  for (std::size_t row = 0; row < 8; ++row) {
    for (std::size_t column = 0; column < 8; ++column) {
      plane[((top + row) * planeWidth) + left + column] = convert(samples[(row * 8) + column]);
    }
  }
}

// Places a precise block: centred samples plus grey, saturated to 0..PreciseMax.
void placeBlock(const std::array<std::int32_t, CoefficientCount>& samples,
                std::vector<std::int16_t>& plane, std::size_t planeWidth, std::size_t left,
                std::size_t top) {
  placeSamples(samples, plane, planeWidth, left, top, [](std::int32_t sample) {
    return static_cast<std::int16_t>(std::clamp(sample + (128 * PreciseOne), 0, PreciseMax));
  });
}

void placeBlock(const std::array<std::int8_t, CoefficientCount>& samples,
                std::vector<std::uint8_t>& plane, std::size_t planeWidth, std::size_t left,
                std::size_t top) {
  placeSamples(samples, plane, planeWidth, left, top,
               [](std::int8_t sample) { return static_cast<std::uint8_t>(sample + 128); });
}

int saturate9(int value) {
  return wrapToByte(value) + 128;
}

// Decodes every block of a frame's codes into its planes, macroblock by macroblock in columns. read
// fills a block's coefficients and transform turns them into samples.
template <typename Frame, typename Coefficients, typename Read, typename Transform>
core::Result<void> fillPlanes(std::span<const std::uint16_t> codes, Frame& frame, Read read,
                              Transform transform) {
  const std::size_t width = frame.width;
  const std::size_t rows = frame.height / 16;
  const std::size_t macroblocks = (width / 16) * rows;
  Coefficients coefficients{};
  std::size_t position = 0;
  for (std::size_t macroblock = 0; macroblock < macroblocks; ++macroblock) {
    const std::size_t column = macroblock / rows;
    const std::size_t row = macroblock % rows;
    for (std::size_t block = 0; block < BlocksPerMacroblock; ++block) {
      if (auto done = read(codes, position, coefficients); !done) {
        return std::unexpected{done.error()};
      }
      const auto samples = transform(coefficients);
      if (block < 2) {
        placeBlock(samples, block == 0 ? frame.cr : frame.cb, width / 2, column * 8, row * 8);
        continue;
      }
      const std::size_t luma = block - 2;
      placeBlock(samples, frame.y, width, (column * 16) + ((luma % 2) * 8),
                 (row * 16) + ((luma / 2) * 8));
    }
  }
  return {};
}

// The codes of every macroblock of a frame of this size.
core::Result<std::vector<std::uint16_t>> frameCodes(std::span<const std::byte> bitstream,
                                                    std::uint32_t width, std::uint32_t height) {
  return countMacroblocks(width, height).and_then([&](std::size_t count) {
    return decodeBitstream(bitstream, count);
  });
}

} // namespace

core::Result<std::size_t> countMacroblocks(std::uint32_t width, std::uint32_t height) {
  if (width == 0 || height == 0 || width % 16 != 0 || height % 16 != 0) {
    return core::fail(
        std::format("a frame of {}x{} is not made of 16x16 macroblocks", width, height));
  }
  return std::size_t{width / 16} * (height / 16);
}

core::Result<YCbCrFrame> decodeMacroblocks(std::span<const std::uint16_t> codes,
                                           std::uint32_t width, std::uint32_t height) {
  if (const auto count = countMacroblocks(width, height); !count) {
    return std::unexpected{count.error()};
  }
  YCbCrFrame frame{.width = width,
                   .height = height,
                   .y = std::vector<std::uint8_t>(std::size_t{width} * height),
                   .cb = std::vector<std::uint8_t>(std::size_t{width} * height / 4),
                   .cr = std::vector<std::uint8_t>(std::size_t{width} * height / 4)};
  using Coefficients = std::array<std::int16_t, CoefficientCount>;
  if (auto filled = fillPlanes<YCbCrFrame, Coefficients>(codes, frame, readBlock, inverseDct);
      !filled) {
    return std::unexpected{filled.error()};
  }
  return frame;
}

core::Result<YCbCrFrame> decodeFrame(std::span<const std::byte> bitstream, std::uint32_t width,
                                     std::uint32_t height) {
  return frameCodes(bitstream, width, height)
      .and_then([&](const std::vector<std::uint16_t>& codes) {
        return decodeMacroblocks(codes, width, height);
      });
}

std::array<std::int8_t, 64> inverseDct(const std::array<std::int16_t, 64>& coefficients) {
  // First pass: each column of frequencies becomes a column of samples. A column without
  // coefficients stays 0 and adds nothing to the second pass, so only the others are kept.
  std::array<std::int32_t, CoefficientCount> columns{};
  std::array<std::size_t, 8> used{};
  std::size_t usedCount = 0;
  for (std::size_t u = 0; u < 8; ++u) {
    bool empty = true;
    for (std::size_t v = 0; v < 8 && empty; ++v) {
      empty = coefficients[(v * 8) + u] == 0;
    }
    if (empty) {
      continue;
    }
    used[usedCount++] = u;
    for (std::size_t y = 0; y < 8; ++y) {
      std::int32_t sum = 0;
      for (std::size_t v = 0; v < 8; ++v) {
        sum += coefficients[(v * 8) + u] * IdctMatrix[(y * 8) + v];
      }
      // The pass's result is kept in 16 bits, as in the 16-bit buffer between the two passes of
      // Mednafen's MDEC, which this IDCT follows. It never actually wraps: the matrix's values are
      // below 4096, so eight products of 16-bit coefficients stay within 2^30 and the rounded
      // result within +-32144.
      columns[(y * 8) + u] = static_cast<std::int16_t>((sum + 0x4000) >> 15);
    }
  }
  std::array<std::int8_t, CoefficientCount> samples{};
  for (std::size_t y = 0; y < 8; ++y) {
    for (std::size_t x = 0; x < 8; ++x) {
      std::int32_t sum = 0;
      for (std::size_t i = 0; i < usedCount; ++i) {
        const std::size_t u = used[i];
        sum += columns[(y * 8) + u] * IdctMatrix[(x * 8) + u];
      }
      samples[(y * 8) + x] = static_cast<std::int8_t>(wrapToByte((sum + 0x4000) >> 15));
    }
  }
  return samples;
}

core::Result<PreciseFrame> decodePreciseFrame(std::span<const std::byte> bitstream,
                                              std::uint32_t width, std::uint32_t height) {
  const auto codes = frameCodes(bitstream, width, height);
  if (!codes) {
    return std::unexpected{codes.error()};
  }
  const auto header = readBitstreamHeader(bitstream);
  if (!header) {
    return std::unexpected{header.error()};
  }
  PreciseFrame frame{.width = width,
                     .height = height,
                     .quantizationScale = header->quantizationScale,
                     .y = std::vector<std::int16_t>(std::size_t{width} * height),
                     .cb = std::vector<std::int16_t>(std::size_t{width} * height / 4),
                     .cr = std::vector<std::int16_t>(std::size_t{width} * height / 4)};
  using Coefficients = std::array<std::int32_t, CoefficientCount>;
  if (auto filled = fillPlanes<PreciseFrame, Coefficients>(*codes, frame, readPreciseBlock,
                                                           preciseInverseDct);
      !filled) {
    return std::unexpected{filled.error()};
  }
  return frame;
}

std::array<std::int32_t, 64>
preciseInverseDct(const std::array<std::int32_t, 64>& coefficientsTimesEight) {
  // Coefficients times 8 and the basis times 2^24: the column pass keeps 2^15 of its 2^27 scale,
  // the row pass ends at 2^39 and one rounding brings that to sixteenths (2^4). The worst case
  // (levels of 511 at scale 63 and weight 83 everywhere) stays below 2^62.
  constexpr int ColumnShift = 12;
  constexpr int RowShift = 35;
  std::array<std::int64_t, CoefficientCount> columns{};
  for (std::size_t u = 0; u < 8; ++u) {
    for (std::size_t y = 0; y < 8; ++y) {
      std::int64_t sum = 0;
      for (std::size_t v = 0; v < 8; ++v) {
        sum += std::int64_t{coefficientsTimesEight[(v * 8) + u]} * PreciseIdctTable[(y * 8) + v];
      }
      columns[(y * 8) + u] = (sum + (std::int64_t{1} << (ColumnShift - 1))) >> ColumnShift;
    }
  }
  std::array<std::int32_t, CoefficientCount> samples{};
  for (std::size_t y = 0; y < 8; ++y) {
    for (std::size_t x = 0; x < 8; ++x) {
      std::int64_t sum = 0;
      for (std::size_t u = 0; u < 8; ++u) {
        sum += columns[(y * 8) + u] * PreciseIdctTable[(x * 8) + u];
      }
      samples[(y * 8) + x] =
          static_cast<std::int32_t>((sum + (std::int64_t{1} << (RowShift - 1))) >> RowShift);
    }
  }
  return samples;
}

Rgb8 toRgb(std::uint8_t y, std::uint8_t cb, std::uint8_t cr) {
  const int luma = int{y} - 128;
  const int blue = int{cb} - 128;
  const int red = int{cr} - 128;
  // The green term drops low bits of each product, as the hardware does.
  const int green = (static_cast<int>(static_cast<unsigned>(-88 * blue) & ~0x1FU) +
                     static_cast<int>(static_cast<unsigned>(-183 * red) & ~0x07U) + 0x80) >>
                    8;
  return Rgb8{.r = static_cast<std::uint8_t>(saturate9(luma + (((359 * red) + 0x80) >> 8))),
              .g = static_cast<std::uint8_t>(saturate9(luma + green)),
              .b = static_cast<std::uint8_t>(saturate9(luma + (((454 * blue) + 0x80) >> 8)))};
}

} // namespace dwe::formats::video
