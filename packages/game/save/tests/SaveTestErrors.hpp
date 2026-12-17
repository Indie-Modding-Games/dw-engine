#pragma once

#include <CoreError.hpp>

#include <string>

template <typename T>
inline std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}
