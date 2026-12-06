#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace dwe::dwx::validation {

inline std::string_view textOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

} // namespace dwe::dwx::validation
