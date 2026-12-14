#pragma once

#include <CoreMath.hpp>
#include <FishingRules.hpp>
#include <FishingScene.hpp>
#include <FishingTypes.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>
#include <optional>

// The fishing of a map (the FISH overlay, fish.c): the fish that swim there, the rod, the bobber,
// the hooked fish and the line's tension. One tick is one frame of the original (20 a second). The
// water and the fish spots are in the original's screen space, so a FishingView maps them onto the
// map's ground (FISH_projectPoint, mapToWorldPosition). Positions are in world space on the water's
// plane, y = 0; the bobber and the bait fly above it. The fishing holds the camera while the rod is
// out (FISH_enableCameraControl) and says where the view centres (cameraCentre); the player's
// model, the messages and the items are the caller's: the fishing asks for them through its events.
namespace dwe::game::fishing {

class Fishing {
public:
  Fishing(FishingRules rules, FishingTables tables, FishingPlace place);

  // Fishing stops on the map until a scene allows it again (setFishingDisabled).
  void setDisabled(bool disabled) { scene_.disabled = disabled; }
  [[nodiscard]] bool disabled() const { return scene_.disabled; }

  // FISH_loadFishing: the player takes the rod out, with the boosts of this outing.
  void start(Rod rod, FishingBoosts boosts = {});
  [[nodiscard]] bool fishing() const { return scene_.rod.state != RodState::Off; }

  // The answer to OpenBaitMenu: the bait chosen, or nothing.
  void chooseBait(std::optional<std::int32_t> bait);
  [[nodiscard]] bool choosingBait() const { return scene_.rod.baitMenuOpen; }

  // One frame: the rod (FISH_tamerTick), then the water (FISH_tickFishingWorld). Call it only while
  // no message of the fishing is open.
  FishingOutput tick(const FishingInput& input, const FishingView& view, ruleset::Random& random);
  // A frame while a message of the fishing is open: the view moves to the message's point
  // (FISH_scrollViewToTarget), 16 pixels a frame.
  void scrollToNotice(glm::vec3 target, const FishingView& view);

  // The fish, and the marks and ripples ticked with the water and kept while a message is open
  // (FISH_tickFishingWorld waits on FISH_isTextBoxVisible).
  [[nodiscard]] const PondState& pond() const { return scene_.pond; }
  // The fish on the hook and the numbers of its fight.
  [[nodiscard]] const FightState& fight() const { return scene_.fight; }
  [[nodiscard]] RodState state() const { return scene_.rod.state; }
  // Where the view centres while the fishing holds the camera, in the view's screen pixels;
  // nothing while the field's camera follows the player.
  [[nodiscard]] const std::optional<glm::ivec2>& cameraCentre() const { return scene_.camera; }
  [[nodiscard]] const Tension& tension() const { return scene_.rod.tension; }
  // The bobber, the line and the bait or the catch on its way to the hand.
  [[nodiscard]] const TackleState& tackle() const { return scene_.tackle; }
  // The rod the player fishes with.
  [[nodiscard]] Rod rod() const { return scene_.rod.rod; }
  // The map the fishing is on.
  [[nodiscard]] const FishingPlace& place() const { return setup_.place; }
  [[nodiscard]] std::int32_t baitItem() const { return scene_.rod.bait; }

private:
  FishingSetup setup_;
  FishingScene scene_;
};

// Whether confirm on this frame hooks the fish on the bobber.
[[nodiscard]] inline bool strikeLands(const Fishing& water) {
  return water.state() == RodState::Hooked && strikeHooks(water.fight());
}

} // namespace dwe::game::fishing
