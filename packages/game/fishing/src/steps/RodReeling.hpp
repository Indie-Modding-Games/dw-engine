#pragma once

#include <FishingScene.hpp>

#include <cstdint>

#include "steps/FishingFrame.hpp"
#include "steps/HookedFishFight.hpp"

namespace dwe::game::fishing {

// The line in the water (FISH_tickRod, FISH_updateTension): the wait for a bite with the junk that
// may snag, and the fight on the line until the catch lands, the line snaps or the hook comes off.
class RodReeling {
public:
  RodReeling(FishingScene& scene, FishingFrame& frame)
      : scene_{scene}, rod_{scene.rod}, tackle_{scene.tackle}, frame_{frame} {}

  void waiting();
  void reeling();

private:
  void reelBobber(float scale, float minus, float share);
  void checkBobber();
  // 1 when the line snaps, 2 when the hook comes off, 0 otherwise.
  [[nodiscard]] std::int32_t updateTension();
  void landed();
  // The view follows the bobber, or the d-pad moves it while the camera button is held: false then.
  bool followBobber();
  [[nodiscard]] HookedFishFight fight();

  FishingScene& scene_;
  RodStatus& rod_;
  TackleState& tackle_;
  FishingFrame& frame_;
};

} // namespace dwe::game::fishing
