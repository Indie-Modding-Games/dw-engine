#pragma once

#include <concepts>
#include <cstddef>
#include <span>

namespace dwe::core {

// The little-endian unsigned integer of sizeof(T) bytes at offset; the caller has checked that they
// are there.
template <std::unsigned_integral T>
constexpr T littleEndianAt(std::span<const std::byte> bytes, std::size_t offset) {
  T value = 0;
  for (std::size_t i = sizeof(T); i-- > 0;) {
    value = static_cast<T>((value << 8U) | std::to_integer<T>(bytes[offset + i]));
  }
  return value;
}

} // namespace dwe::core
