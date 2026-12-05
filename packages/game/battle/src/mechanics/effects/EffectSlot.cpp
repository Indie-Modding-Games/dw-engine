#include "mechanics/effects/EffectSlot.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::battle {

namespace {

using assets::EffectWidth;

constexpr std::uint32_t ByteBits = 8;
constexpr std::int32_t Int32Bytes = 4;
constexpr std::int32_t PairBytes = 8;

} // namespace

std::int32_t EffectSlot::read(std::int32_t address, EffectWidth width) const {
  const auto size = static_cast<std::size_t>(width);
  if (address < 0 || static_cast<std::size_t>(address) + size > data.size()) {
    return 0;
  }
  std::uint32_t bits = 0;
  for (std::size_t i = size; i-- > 0;) {
    bits = (bits << ByteBits) |
           std::to_integer<std::uint32_t>(data[static_cast<std::size_t>(address) + i]);
  }
  const std::uint32_t shift = static_cast<std::uint32_t>(sizeof(std::uint32_t) - size) * ByteBits;
  return static_cast<std::int32_t>(bits << shift) >> shift;
}

void EffectSlot::write(std::int32_t address, EffectWidth width, std::int32_t value) {
  const auto size = static_cast<std::size_t>(width);
  if (address < 0 || static_cast<std::size_t>(address) + size > data.size()) {
    return;
  }
  auto bits = static_cast<std::uint32_t>(value);
  for (std::size_t i = 0; i < size; ++i) {
    data[static_cast<std::size_t>(address) + i] = static_cast<std::byte>(bits);
    bits >>= ByteBits;
  }
}

EffectVector EffectSlot::vectorAt(std::int32_t address) const {
  return {.x = read(address, EffectWidth::Int32),
          .y = read(address + Int32Bytes, EffectWidth::Int32),
          .z = read(address + PairBytes, EffectWidth::Int32)};
}

void EffectSlot::setVector(std::int32_t address, const EffectVector& value) {
  write(address, EffectWidth::Int32, value.x);
  write(address + Int32Bytes, EffectWidth::Int32, value.y);
  write(address + PairBytes, EffectWidth::Int32, value.z);
}

std::int32_t EffectSlot::frameOf(std::optional<std::uint32_t> instance) const {
  if (!instance) {
    return FreeFrame;
  }
  return read(static_cast<std::int32_t>(*instance), EffectWidth::Int32);
}

void EffectSlot::setFrame(std::optional<std::uint32_t> instance, std::int32_t frame) {
  if (instance) {
    write(static_cast<std::int32_t>(*instance), EffectWidth::Int32, frame);
  }
}

} // namespace dwe::game::battle
