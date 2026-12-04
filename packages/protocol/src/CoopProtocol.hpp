#pragma once

#include <CoopMessages.hpp>
#include <dwe/core/error.hpp>
#include <dwe/net/datagram.hpp>

#include <cstdint>
#include <optional>
#include <span>

namespace dwe::game::coop {

[[nodiscard]] constexpr bool validPlayer(PlayerId id) {
  return id < MaxPlayers;
}
[[nodiscard]] constexpr bool validGuest(PlayerId id) {
  return id != HostPlayerId && validPlayer(id);
}
[[nodiscard]] constexpr bool validCoordinate(std::int32_t value,
                                             std::int32_t limit = MaxWorldCoordinate) {
  return value >= -limit && value <= limit;
}

[[nodiscard]] constexpr std::int16_t allyFigureSlot(PlayerId owner) {
  return static_cast<std::int16_t>(-2 - static_cast<std::int16_t>(owner));
}
inline constexpr std::int16_t LowestFigureSlot = allyFigureSlot(MaxPlayers - 1);

[[nodiscard]] constexpr std::int32_t battleOrderValue(std::int32_t slot,
                                                      std::optional<std::int32_t> target) {
  return ((target ? *target + 1 : 0) * OrderSlots) + slot;
}

[[nodiscard]] net::Bytes encode(const Message& message);
// Empty for a message of another protocol. A message of this one is rejected when truncated,
// followed by stray bytes, or out of its schema's bounds (packages/protocol/netplay.yaml).
[[nodiscard]] core::Result<std::optional<Message>> decode(std::span<const std::uint8_t> bytes);

} // namespace dwe::game::coop
