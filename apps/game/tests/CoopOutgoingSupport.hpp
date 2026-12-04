#pragma once

#include <doctest/doctest.h>

#include <variant>
#include <vector>

#include "coop/world/CoopWorldShare.hpp"

namespace dwe::app::test {

// The messages of type T a co-op world's tick sends to this player.
template <typename T>
std::vector<T> messagesOf(const std::vector<CoopOutgoing>& out, game::coop::PlayerId to) {
  std::vector<T> found;
  for (const CoopOutgoing& message : out) {
    if (const auto* typed = std::get_if<T>(&message.message);
        typed != nullptr && message.to == to) {
      found.push_back(*typed);
    }
  }
  return found;
}

// The one message of type T the tick sends to this player.
template <typename T>
T onlyMessageOf(const std::vector<CoopOutgoing>& out, game::coop::PlayerId to) {
  const std::vector<T> found = messagesOf<T>(out, to);
  REQUIRE(found.size() == 1);
  return found.front();
}

} // namespace dwe::app::test
