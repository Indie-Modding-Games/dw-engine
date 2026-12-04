#pragma once

#include <dwe/net/wire.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::protocol {

// A bool on the wire is one byte, 0 or 1; any other byte is damage.
[[nodiscard]] bool getFlag(net::WireReader& in, bool& value);

template <class Enum>
  requires std::is_enum_v<Enum>
[[nodiscard]] bool getEnum(net::WireReader& in, Enum& value, Enum last) {
  const auto raw = in.get<std::underlying_type_t<Enum>>();
  value = static_cast<Enum>(raw);
  return in.ok() && raw <= std::to_underlying(last);
}

// A u16 count, then the bits eight to a byte, lowest bit first.
void putBits(net::WireWriter& out, const std::vector<bool>& bits);
[[nodiscard]] bool getBits(net::WireReader& in, std::vector<bool>& bits, std::size_t most);

template <class Range, class Projection = std::identity>
[[nodiscard]] bool distinct(const Range& values, Projection projection = {}) {
  for (auto at = std::ranges::begin(values); at != std::ranges::end(values); ++at) {
    const auto& key = std::invoke(projection, *at);
    if (std::ranges::any_of(
            std::ranges::next(at), std::ranges::end(values),
            [&](const auto& other) { return std::invoke(projection, other) == key; })) {
      return false;
    }
  }
  return true;
}

template <class T, class Variant>
inline constexpr bool IsAlternative = false;
template <class T, class... Types>
inline constexpr bool IsAlternative<T, std::variant<Types...>> = (std::is_same_v<T, Types> || ...);

} // namespace dwe::protocol
