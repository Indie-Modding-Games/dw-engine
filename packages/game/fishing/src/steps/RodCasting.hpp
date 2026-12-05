#pragma once

#include <FishingScene.hpp>

#include "steps/BobberMotion.hpp"
#include "steps/FishingFrame.hpp"

namespace dwe::game::fishing {

// The cast (FISH_tickRod): the bobber back to the hand, the throw, the splash, and the end of the
// fishing with the catch shown or the rod put away.
class RodCasting {
public:
  RodCasting(FishingScene& scene, FishingFrame& frame)
      : scene_{scene}, rod_{scene.rod}, tackle_{scene.tackle}, frame_{frame} {}

  // The bobber back in the hand, ready to aim; with the bait eaten the cast starts over.
  void cast();
  void release();
  // The bobber lands: on the water it floats and waits, elsewhere it comes back.
  void splash();
  void showCatch();
  void finish();
  // FISH_endFishing: the rod is put away and the field's camera follows the player again.
  void end();

private:
  void giveUp();
  [[nodiscard]] BobberMotion bobber();

  FishingScene& scene_;
  RodStatus& rod_;
  TackleState& tackle_;
  FishingFrame& frame_;
};

} // namespace dwe::game::fishing
