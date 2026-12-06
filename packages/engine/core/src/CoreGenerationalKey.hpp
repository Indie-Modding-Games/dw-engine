#pragma once

#include <cstdint>
#include <limits>

namespace dwe::core {

// Where a value lives in a table that reuses its slots: its slot and that slot's generation, which
// tells a live value from an earlier one that used the same slot. Tag keeps the keys of different
// tables apart.
template <typename Tag>
struct GenerationalKey {
  static constexpr std::uint32_t InvalidIndex = std::numeric_limits<std::uint32_t>::max();

  std::uint32_t index = InvalidIndex;
  std::uint32_t generation = 0;

  [[nodiscard]] bool valid() const { return index != InvalidIndex; }
  friend bool operator==(const GenerationalKey&, const GenerationalKey&) = default;
};

} // namespace dwe::core
