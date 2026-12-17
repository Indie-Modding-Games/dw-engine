#pragma once

#include <NetDatagram.hpp>

#include <cstdint>

namespace dwe::game::coop::test {

inline dwe::net::Millis ms(std::int64_t value) {
  return dwe::net::Millis{value};
}

} // namespace dwe::game::coop::test
