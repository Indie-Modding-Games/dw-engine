#include "GlbCooker.hpp"

#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <vector>

namespace dwe::dwx {

namespace {

constexpr std::uint32_t GlbMagic = 0x46546C67; // "glTF"
constexpr std::uint32_t GlbVersion = 2;
constexpr std::size_t GlbHeaderSize = 12;

std::uint32_t u32At(std::span<const std::byte> bytes, std::size_t offset) {
  std::uint32_t value = 0;
  for (std::size_t i = 0; i < 4; ++i) {
    value |= std::to_integer<std::uint32_t>(bytes[offset + i]) << (8U * i);
  }
  return value;
}

} // namespace

core::Result<std::vector<std::byte>> checkGlb(std::span<const std::byte> source,
                                              const CookOptions& /*options*/) {
  if (source.size() < GlbHeaderSize || u32At(source, 0) != GlbMagic) {
    return core::fail("not a binary glTF file");
  }
  if (u32At(source, 4) != GlbVersion) {
    return core::fail(std::format("binary glTF version {}, not {}", u32At(source, 4), GlbVersion));
  }
  if (u32At(source, 8) != source.size()) {
    return core::fail(std::format("the binary glTF header says {} bytes, but the file has {}",
                                  u32At(source, 8), source.size()));
  }
  return std::vector<std::byte>{source.begin(), source.end()};
}

} // namespace dwe::dwx
