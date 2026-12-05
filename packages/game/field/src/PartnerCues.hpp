#pragma once

#include <PartnerFollow.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace dwe::game::field {

// What the game tells the following partner from outside the field: its mood, its dice and the
// camera's view.
class PartnerCues {
public:
  // What the partner's state says about how it stands, walks and gestures (partner.c).
  void setMood(const PartnerMood& mood) { mood_ = mood; }
  // The original's randomLimit for the partner's wait before its gesture; without one it waits one
  // play of its idle clip.
  void setRandom(std::function<std::int32_t(std::int32_t)> randomBelow) {
    random_ = std::move(randomBelow);
  }
  // Whether a ground point is out of the camera's view, with the original's margin around the
  // screen (map.c: isTileOffScreen). With it a partner left too far and out of view comes back
  // from the screen's edge, and one still in view walks on; without it (no camera) it is placed
  // behind the player.
  void setOffScreenTest(std::function<bool(glm::vec3)> offScreen) {
    offScreen_ = std::move(offScreen);
  }
  [[nodiscard]] const PartnerMood& mood() const { return mood_; }
  [[nodiscard]] const auto& randomBelow() const { return random_; }
  [[nodiscard]] const auto& offScreen() const { return offScreen_; }

private:
  PartnerMood mood_;
  std::function<std::int32_t(std::int32_t)> random_;
  std::function<bool(glm::vec3)> offScreen_;
};

} // namespace dwe::game::field
