#pragma once

#include <CoopProtocol.hpp>

#include <doctest/doctest.h>

#include <variant>

namespace dwe::game::coop::test {

template <typename T>
void roundTrip(const T& value) {
  const auto decoded = decode(encode(Message{value}));
  REQUIRE((decoded && decoded->has_value()));
  CHECK(std::get<T>(**decoded) == value);
}

} // namespace dwe::game::coop::test
