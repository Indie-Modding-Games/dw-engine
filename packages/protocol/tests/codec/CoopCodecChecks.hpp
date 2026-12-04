#pragma once

#include <CoopProtocol.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::game::coop::checks {

inline Identity sampleIdentity() {
  Identity sample;
  sample.gameVersion = "1.2.3";
  sample.contentHash = "content-hash";
  return sample;
}

// Encodes `value` as a whole message and expects the same value back.
template <class T>
void roundTrip(const T& value) {
  const auto decoded = decode(encode(Message{value}));
  REQUIRE(decoded);
  const T* back = decoded->has_value() ? std::get_if<T>(&**decoded) : nullptr;
  REQUIRE(back != nullptr);
  CHECK(*back == value);
}

inline LobbySeat seat(PlayerId id, std::string name = "x", SeatState state = SeatState::Connected) {
  return {.id = id, .name = std::move(name), .state = state};
}

inline SyncHeld held(PlayerId id, std::string mapId = "m", std::int32_t x = 0) {
  return {.id = id, .mapId = std::move(mapId), .x = x, .y = 0, .z = 0};
}

inline SyncReport report(std::uint32_t sequence, std::vector<SyncHeld> players = {}) {
  return {.sequence = sequence, .players = std::move(players)};
}

} // namespace dwe::game::coop::checks
