#pragma once

#include <cstdint>

namespace dwe::net {

// The mask of a datagram acknowledges the 32 messages after the last one in order.
inline constexpr std::uint32_t ReliableMaskWidth = 32;

} // namespace dwe::net
