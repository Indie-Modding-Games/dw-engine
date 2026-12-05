#include "steps/FishingCamera.hpp"

#include <FishingView.hpp>

#include <cmath>

#include "fishing_math.hpp"

namespace dwe::game::fishing {

namespace {

constexpr std::int32_t PanRadius = 0x10;
constexpr std::int32_t DPadStep = 5;

} // namespace

bool FishingCamera::panTo(glm::vec3 world, std::int32_t radius, glm::ivec2 deadZone) {
  if (!centre_) {
    return false;
  }
  const std::optional<glm::vec2> screen = view_.toScreen(world);
  if (!screen) {
    return false;
  }
  const glm::ivec2 target{static_cast<std::int32_t>(std::lround(screen->x)),
                          static_cast<std::int32_t>(std::lround(screen->y))};
  const std::optional<glm::ivec2> next =
      panCameraTo(*centre_, target, view_.viewRange(), radius, deadZone);
  if (!next) {
    return false;
  }
  centre_ = *next;
  return true;
}

bool FishingCamera::follow(glm::vec3 world) {
  return panTo(world, PanRadius, BobberDeadZone);
}

bool FishingCamera::centreOn(glm::vec3 world) {
  return panTo(world, PanRadius, glm::ivec2{0});
}

void FishingCamera::panWithDPad(const FishingInput& input) {
  if (!centre_) {
    return;
  }
  const glm::ivec2 direction{(input.turnRight ? 1 : 0) - (input.turnLeft ? 1 : 0),
                             (input.lookDown ? 1 : 0) - (input.lookUp ? 1 : 0)};
  if (const std::optional<glm::ivec2> next =
          panCameraWithDPad(*centre_, direction, view_.viewRange(), DPadStep)) {
    centre_ = *next;
  }
}

} // namespace dwe::game::fishing
