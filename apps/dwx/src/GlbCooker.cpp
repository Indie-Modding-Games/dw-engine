#include "GlbCooker.hpp"

#include <CoreBytes.hpp>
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

} // namespace

core::Result<std::vector<std::byte>> checkGlb(std::span<const std::byte> source,
                                              const CookOptions& /*options*/) {
  if (source.size() < GlbHeaderSize || core::littleEndianAt<std::uint32_t>(source, 0) != GlbMagic) {
    return core::fail("not a binary glTF file");
  }
  if (core::littleEndianAt<std::uint32_t>(source, 4) != GlbVersion) {
    return core::fail(std::format("binary glTF version {}, not {}",
                                  core::littleEndianAt<std::uint32_t>(source, 4), GlbVersion));
  }
  if (core::littleEndianAt<std::uint32_t>(source, 8) != source.size()) {
    return core::fail(std::format("the binary glTF header says {} bytes, but the file has {}",
                                  core::littleEndianAt<std::uint32_t>(source, 8), source.size()));
  }
  return std::vector<std::byte>{source.begin(), source.end()};
}

} // namespace dwe::dwx
