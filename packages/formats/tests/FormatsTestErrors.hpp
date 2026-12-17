#pragma once

#include <CoreError.hpp>

#include <string>

namespace dwe::formats::test {

// A failed result's message, or "" when it succeeded.
template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

} // namespace dwe::formats::test
