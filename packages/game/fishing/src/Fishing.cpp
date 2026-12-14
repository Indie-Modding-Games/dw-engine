#include <CoreLog.hpp>
#include <Fishing.hpp>

#include <numbers>
#include <utility>

#include "steps/FishPopulation.hpp"
#include "steps/FishingCamera.hpp"
#include "steps/FishingFrame.hpp"
#include "steps/HookedFishFight.hpp"
#include "steps/RodMachine.hpp"

namespace dwe::game::fishing {

Fishing::Fishing(FishingRules rules, FishingTables tables, FishingPlace place)
    : setup_{.rules = rules, .tables = std::move(tables), .place = std::move(place), .boosts = {}} {
}

void Fishing::start(Rod rod, FishingBoosts boosts) {
  scene_.rod.rod = rod;
  setup_.boosts = boosts;
  core::logDebug("[port:fishing] FISH_loadFishing (fish.c:4551): the {} rod",
                 rod == Rod::Amazing ? "amazing" : "old");
  TackleState& tackle = scene_.tackle;
  tackle.bobberShown = false;
  tackle.lineShown = false;
  tackle.baitShown = false;
  tackle.bobber = {};
  // FISH_clearBobberAnim.
  tackle.animation.reset();
  if (std::optional<Fish>& hooked = scene_.fight.fish) {
    scene_.fight.escaped = true;
    hooked->state = FishState::Escaping;
    hooked->yaw += std::numbers::pi_v<float>;
  }
  scene_.rod.to(RodState::ToPlayer);
}

void Fishing::chooseBait(std::optional<std::int32_t> bait) {
  // FISH_closeBaitMenu, from FISH_tickBaitMenu's choice or cancel.
  scene_.rod.baitMenuOpen = false;
  scene_.rod.baitChosen = bait;
}

FishingOutput Fishing::tick(const FishingInput& input, const FishingView& view,
                            ruleset::Random& random) {
  FishingFrame frame{.setup = setup_, .input = input, .view = view, .random = random, .out = {}};
  TackleState& tackle = scene_.tackle;
  tackle.previousLineStart = tackle.lineStart;
  tackle.lineStart = input.lineStart;
  if (std::exchange(tackle.throwFromTip, false) && scene_.rod.state == RodState::Flying) {
    tackle.bobber.position += tackle.lineStart - tackle.previousLineStart;
  }
  if (!scene_.disabled) {
    if (scene_.rod.state != RodState::Off) {
      if (!scene_.camera) {
        // FISH_enableCameraControl: the view stays where the field left it until the rod moves it.
        scene_.camera = view.viewCentre();
      }
      RodMachine{scene_, frame}.tick();
    }
    FishPopulation{scene_, frame}.tick();
    HookedFishFight{scene_, frame}.tick();
  }
  ++scene_.frame;
  return std::move(frame.out);
}

void Fishing::scrollToNotice(glm::vec3 target, const FishingView& view) {
  FishingCamera{scene_.camera, view}.centreOn(target);
}

} // namespace dwe::game::fishing
