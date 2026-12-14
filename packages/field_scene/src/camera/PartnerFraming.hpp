#pragma once

#include <glm/common.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <optional>
#include <span>

namespace dwe::app {

// Frames a tall partner (option frame_tall_partner): the camera's focus shifts from the player
// toward the middle of the box the player and the partner make on the background, within
// `least`..`most` pixels of the player, and settles there `pixelsPerSecond` per axis.
struct FramingRules {
  float liftFrom = 450.0F;
  float pixelsPerSecond = 60.0F;
  glm::vec2 least{-24.0F, -64.0F};
  glm::vec2 most{24.0F, 24.0F};
};

// The shift that centres the box of the player's and the partner's background pixels, clamped.
[[nodiscard]] inline glm::vec2 framingTarget(glm::vec2 player, std::span<const glm::vec2> partner,
                                             const FramingRules& rules) {
  glm::vec2 low = player;
  glm::vec2 high = player;
  for (const glm::vec2 point : partner) {
    low = glm::min(low, point);
    high = glm::max(high, point);
  }
  return glm::clamp(((low + high) * 0.5F) - player, rules.least, rules.most);
}

class PartnerFraming {
public:
  // Moves the shift toward `target` (none: back to the player) and returns it.
  glm::vec2 settle(std::optional<glm::vec2> target, double seconds, const FramingRules& rules) {
    const glm::vec2 goal = target.value_or(glm::vec2{0.0F});
    const float step = rules.pixelsPerSecond * static_cast<float>(seconds);
    shift_ += glm::clamp(goal - shift_, glm::vec2{-step}, glm::vec2{step});
    return shift_;
  }
  void reset() { shift_ = glm::vec2{0.0F}; }
  [[nodiscard]] glm::vec2 shift() const { return shift_; }

private:
  glm::vec2 shift_{0.0F};
};

} // namespace dwe::app
