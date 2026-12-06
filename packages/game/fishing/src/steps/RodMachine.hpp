#pragma once

#include <FishingScene.hpp>
#include <FishingTypes.hpp>

#include <cstdint>

#include "steps/FishingCamera.hpp"
#include "steps/FishingFrame.hpp"
#include "steps/RodCasting.hpp"

namespace dwe::game::fishing {

// The rod's states, one step a frame (FISH_tickRod): the bait menu, the aim and the throw, the
// wait for a bite, the strike, the catch on its way to the hand and the lost line.
class RodMachine {
public:
  RodMachine(FishingScene& scene, FishingFrame& frame)
      : scene_{scene}, rod_{scene.rod}, tackle_{scene.tackle}, frame_{frame} {}

  // The rod's state of this frame, then the bobber.
  void tick();

private:
  void tickChoosingBait();
  void tickAiming(std::int32_t turn);
  void tickWindingUp();
  void tickFlying();
  void tickHookedRod();
  void tickLanding();
  void tickLostLine();
  void tickSnagged();
  void tickSeaSerpentAshore();
  void message(FishingMessage message);
  [[nodiscard]] FishingCamera camera();
  [[nodiscard]] RodCasting casting();

  FishingScene& scene_;
  RodStatus& rod_;
  TackleState& tackle_;
  FishingFrame& frame_;
};

} // namespace dwe::game::fishing
