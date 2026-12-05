#pragma once

#include <CoreMath.hpp>
#include <FishingEffects.hpp>
#include <FishingRules.hpp>
#include <FishingTypes.hpp>
#include <FishingView.hpp>

#include <cstdint>
#include <optional>
#include <vector>

// The state of a fishing between frames, one part per concern; the steps of a frame (steps/) work
// on it and the Fishing facade owns it.
namespace dwe::game::fishing {

// What a fishing is made of: its numbers, the map's fish tables and the place.
struct FishingSetup {
  FishingRules rules;
  FishingTables tables;
  FishingPlace place;
};

// The water: the fish that swim there, the pause after a scare, the marks over the fish that
// rolled a bite and the ripples (FISH_tickFishingWorld).
struct PondState {
  std::vector<Fish> fish;
  std::int32_t scaredPause = 0;
  MarkerPool markers;
  RipplePool ripples;
};

// The fish on the hook and the numbers of its fight (FISH_hookFish).
struct FightState {
  std::optional<Fish> fish;
  bool escaped = false;
  std::int32_t nibbleTime = 0;
  std::int32_t pullTime = 0;
  std::int32_t power = 0;
  std::int32_t powerMax = 0;
};

// The bobber's body (FISH_tickBobberPhysics).
struct BobberBody {
  glm::vec3 position{0.0F};
  glm::vec3 velocity{0.0F};
  // 0 rests, 1 hangs from the hand, 2 to 4 flies.
  std::int32_t mode = 0;
  float gravity = 0.0F;
  // The line's length while it swings from the rod; 0 when free.
  float lineLength = 0.0F;
};

// The bobber, its line and the bait or the catch on it.
struct TackleState {
  BobberBody bobber;
  // The bobber's frame is animation.frame() (FISH_bobberCommand's sprite): 1 to 7, 0 or less
  // hidden (lookup with bobberSprite, FishingLook.hpp).
  BobberAnimation animation;
  bool bobberShown = false;
  bool lineShown = false;
  // FISH_tickRod release poses the rod on the throw's first frame before the bobber leaves its
  // tip; the player's pose reaches the throw one tick later, and the bobber follows the tip there.
  bool throwFromTip = false;
  // Where the line starts: the rod's tip of the last frame (rod->lineStart).
  glm::vec3 lineStart{0.0F};
  glm::vec3 previousLineStart{0.0F};
  bool baitShown = false;
  glm::vec3 baitPosition{0.0F};

  // The bait or the catch on its way to the hand; nothing while hidden.
  [[nodiscard]] std::optional<glm::vec3> bait() const {
    return baitShown ? std::optional{baitPosition} : std::nullopt;
  }
};

// The rod: its state (FISH_tickRod's fishingState), the bait menu, the bait on the hook, the
// catch and the line's tension.
struct RodStatus {
  RodState state = RodState::Off;
  std::int32_t framesOnState = 0;
  Rod rod = Rod::Old;
  bool baitMenuOpen = false;
  std::optional<std::optional<std::int32_t>> baitChosen;
  // The bait's item; after a catch, the catch's.
  std::int32_t bait = 0;
  bool baitEaten = false;
  std::int32_t pressedFrames = 0;
  std::int32_t caughtKind = 0;
  std::int32_t caughtSize = 0;
  Tension tension;

  void to(RodState next) {
    state = next;
    framesOnState = -1;
  }
};

struct FishingScene {
  PondState pond;
  FightState fight;
  TackleState tackle;
  RodStatus rod;
  // Where the view centres while the fishing holds the camera, in the view's screen pixels.
  std::optional<glm::ivec2> camera;
  bool disabled = false;
  std::uint32_t frame = 0;
};

} // namespace dwe::game::fishing
