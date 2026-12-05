#pragma once

#include <CoreMath.hpp>
#include <FishingScene.hpp>

#include <cstdint>

#include "steps/FishingFrame.hpp"

namespace dwe::game::fishing {

class FishPopulation;

// The bobber, its line and the bait on it (FISH_bobberCommand, FISH_tickBobberPhysics,
// FISH_tickBaitSprite, FISH_moveBaitToRodTip).
class BobberMotion {
public:
  BobberMotion(FishingScene& scene, FishingFrame& frame)
      : scene_{scene}, tackle_{scene.tackle}, frame_{frame} {}

  // FISH_bobberCommand: back to the hand, into the water, a nibble, a bite, the hook lost.
  void command(std::int32_t command);
  // The bait or the catch toward the hand, at most `maxStep` (0 jumps there): true while it moves.
  bool moveBaitToHand(float maxStep);
  // The bobber's animation, its flight on the line and the bait under it, once a frame.
  void tick();

private:
  // FISH_bobberCommand(0), once a frame: the floating bobber drifts and bobs.
  void tickAnimation();
  void tickBait(glm::vec3 previous);
  [[nodiscard]] FishPopulation water();

  FishingScene& scene_;
  TackleState& tackle_;
  FishingFrame& frame_;
};

} // namespace dwe::game::fishing
