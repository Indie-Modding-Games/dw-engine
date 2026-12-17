#pragma once

#include <CoreError.hpp>

#include <string>

namespace dwe::sim::testing {

// A failed result's message, or "" when it succeeded.
template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

} // namespace dwe::sim::testing
