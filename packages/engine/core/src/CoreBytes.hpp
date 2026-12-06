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

// Writes value as sizeof(T) little-endian bytes at offset; the caller has checked that they are
// there.
template <std::unsigned_integral T>
constexpr void storeLittleEndian(std::span<std::byte> bytes, std::size_t offset, T value) {
  for (std::size_t i = 0; i < sizeof(T); ++i) {
    bytes[offset + i] = static_cast<std::byte>((value >> (8U * i)) & 0xFFU);
  }
}

} // namespace dwe::core
