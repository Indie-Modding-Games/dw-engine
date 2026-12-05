#pragma once

#include <CurlingTypes.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::curling {

// The two throwers and the partner as the match moves them: where the stone in a hand rides and
// the facing (rotation.vy) the match gave each one (0 the player, 1 the opponent, 2 the partner).
class Cast {
public:
  void face(std::int32_t who, std::int32_t rotation) {
    facing_.at(static_cast<std::size_t>(who)) = rotation;
  }
  [[nodiscard]] std::optional<std::int32_t> facing(std::size_t who) const {
    return who < facing_.size() ? facing_.at(who) : std::nullopt;
  }
  void setHands(Point player, Point opponent) {
    playerHand_ = player;
    opponentHand_ = opponent;
  }
  [[nodiscard]] Point playerHand() const { return playerHand_; }
  [[nodiscard]] Point opponentHand() const { return opponentHand_; }

private:
  std::array<std::optional<std::int32_t>, 3> facing_{};
  Point playerHand_ = PlayerMark;
  Point opponentHand_ = OpponentMark;
};

} // namespace dwe::game::curling
