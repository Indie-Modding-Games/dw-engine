#pragma once

#include <ActionMap.hpp>

#include <cstdint>
#include <utility>

namespace dwe::input {

// The controls in use: the player's, and the touch screen's own, which never change.
class ControlMaps {
public:
  explicit ControlMaps(ActionMap map) : player_{std::move(map)}, touch_{player_} {}

  void setPlayer(ActionMap map) {
    player_ = std::move(map);
    ++revision_;
  }

  [[nodiscard]] const ActionMap& player() const { return player_; }
  [[nodiscard]] const ActionMap& touch() const { return touch_; }
  // Grows with each change of the player's controls: what shows them draws them again.
  [[nodiscard]] std::uint32_t revision() const { return revision_; }

private:
  ActionMap player_;
  ActionMap touch_;
  std::uint32_t revision_ = 0;
};

} // namespace dwe::input
