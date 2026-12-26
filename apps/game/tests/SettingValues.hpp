#pragma once

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <variant>

#include "packages/screens/tests/ScreensTestFixture.hpp"

namespace dwe::app::test {

template <class Value>
Value settingOf(const screens::ScreenSettings& settings, std::string_view name) {
  const auto* value = screens_test::valueNamed(settings, name);
  REQUIRE_MESSAGE(value != nullptr, name);
  return std::get<Value>(*value);
}

inline double numberOf(const screens::ScreenSettings& settings, std::string_view name) {
  return settingOf<double>(settings, name);
}

inline std::string textOf(const screens::ScreenSettings& settings, std::string_view name) {
  return settingOf<std::string>(settings, name);
}

} // namespace dwe::app::test
