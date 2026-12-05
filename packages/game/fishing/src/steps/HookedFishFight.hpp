#pragma once

#include <FishingScene.hpp>
#include <FishingTypes.hpp>

#include <cstddef>

#include "steps/BobberMotion.hpp"
#include "steps/FishPopulation.hpp"
#include "steps/FishingFrame.hpp"

namespace dwe::game::fishing {

// The fish on the hook (FISH_hookFish, FISH_tickHookedFish): it nibbles, pulls the bobber down,
// struggles and runs against the line, escapes, or swims ashore when reeled in.
class HookedFishFight {
public:
  HookedFishFight(FishingScene& scene, FishingFrame& frame)
      : scene_{scene}, fight_{scene.fight}, frame_{frame} {}

  // The pond's fish at `index` takes the bait.
  void hook(std::size_t index);
  void tick();
  // The fish lets go and swims away.
  void escapes();
  // Confirm while the fish pulls the bobber down, in the first half of the pull: it is hooked.
  bool tryStrike();

private:
  void grabbed();
  void steerFromShore();
  void approachBobber(Fish& fish) const;
  void tickNibbling(Fish& fish);
  void tickStruggling(Fish& fish);
  void tickRunning(Fish& fish);
  void tickLanding(Fish& fish);
  [[nodiscard]] FishPopulation water() { return {scene_, frame_}; }
  [[nodiscard]] BobberMotion bobber() { return {scene_, frame_}; }

  FishingScene& scene_;
  FightState& fight_;
  FishingFrame& frame_;
};

} // namespace dwe::game::fishing
