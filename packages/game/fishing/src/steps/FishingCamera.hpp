#pragma once

#include <CoreMath.hpp>
#include <FishingTypes.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::fishing {

// The view while the fishing holds the camera (FISH_panCameraTo, FISH_panCameraWithDPad,
// FISH_scrollViewToTarget): it moves the scene's camera centre within the view's range. Each pan
// says whether the view moved; with no camera held nothing moves.
class FishingCamera {
public:
  FishingCamera(std::optional<glm::ivec2>& centre, const FishingView& view)
      : centre_{centre}, view_{view} {}

  bool panTo(glm::vec3 world, std::int32_t radius, glm::ivec2 deadZone);
  // FISH_tickRod's camera on the bobber: 16 pixels a frame, with the bobber's dead zone.
  bool follow(glm::vec3 world);
  // A point in the middle, 16 pixels a frame and no dead zone: the player (FISH_panCameraToTamer)
  // or a notice's point.
  bool centreOn(glm::vec3 world);
  // With the camera button held the d-pad moves the view 5 pixels a frame.
  void panWithDPad(const FishingInput& input);

private:
  std::optional<glm::ivec2>& centre_;
  const FishingView& view_;
};

} // namespace dwe::game::fishing
