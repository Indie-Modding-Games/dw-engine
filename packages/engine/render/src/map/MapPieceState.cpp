#include <map/MapPieceState.hpp>

#include <algorithm>

namespace dwe::render {

namespace {

// Seconds a piece takes to get going or to stop, a shy one to be gone, and to come back.
constexpr float PaceTime = 1.2F;
constexpr float FleeTime = 0.45F;
constexpr float ReturnTime = 2.5F;
// A shy piece comes back when the player is this much farther than what scared it.
constexpr float CalmAgain = 1.4F;

} // namespace

float eased(float now, bool wanted, double seconds, float took) {
  const float step = static_cast<float>(seconds) / took;
  return std::clamp(wanted ? now + step : now - step, 0.0F, 1.0F);
}

void MapPieceState::update(const assets::MapPiece& piece, double passed, glm::vec2 player,
                           bool on) {
  pace = eased(pace, on, passed, PaceTime);
  seconds += passed * static_cast<double>(pace);
  if (piece.shy <= 0.0F) {
    return;
  }
  const glm::vec2 from = piece.position + (piece.size * 0.5F) - player;
  const float distance = glm::length(from);
  const bool scared = distance < piece.shy * (gone > 0.0F ? CalmAgain : 1.0F);
  if (scared && gone == 0.0F && distance > 0.0F) {
    away = from / distance;
  }
  gone = eased(gone, scared, passed, scared ? FleeTime : ReturnTime);
}

glm::vec2 MapPieceState::moved(const assets::MapPiece& piece) const {
  return away * (piece.shy * glm::smoothstep(0.0F, 1.0F, gone));
}

} // namespace dwe::render
