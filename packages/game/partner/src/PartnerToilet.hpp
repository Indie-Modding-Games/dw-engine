#pragma once

#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// The toilet: the need building up, the toilets and the portable potty, the piles left on the
// ground, the poop some species eat, and the virus bar the piles fill (partner_impl.c:
// tickPoopingMechanic, handleToilet; partner.c: tickWildPoop).
class PartnerToilet {
public:
  explicit PartnerToilet(PartnerCore& core) : core_(&core) {}

  // Goes at a toilet (handleToilet).
  void useToilet();
  // Whether a toilet cell sends the partner to the toilet (tamer.c: checkMapInteraction): it needs
  // it (condition 8) and no pile on the ground waits for its scene, which holds the player from its
  // first frame (partner.c: tickWildPoop sets the player's state 6).
  [[nodiscard]] bool goesToToilet() const;
  // The portable potty item (item.c: handlePortaPotty).
  void usePortableToilet();
  // Whether this species eats the poop it finds (tickPoopDetection).
  [[nodiscard]] bool eatsPoop() const;
  // Eats a poop pile of this size (handleEatingPoop).
  void eatPoop(std::int32_t pileSize);
  // A pile on the ground waits for its scene (partner state 7, CareContext::fieldScenes).
  [[nodiscard]] bool wildPoopDue() const { return core_->state.toilet.wildPoopDue; }
  // The scene's pile with its care effects (partner.c: tickWildPoop sub state 2: createPoopPile,
  // handleWildPoop). Does nothing if no pile waits.
  void leaveWildPile();
  // The scene's end (tickWildPoop sub state 3): the tamer level may drop.
  void finishWildPoop();
  // Waking up needing the toilet leaves a pile, but is no care mistake.
  void leavePileOnWaking();

  void tick(const FrameTime& time, const CareContext& context);
  // A full virus bar turns the partner into its virus form; the form and stats it had are kept to
  // come back from it (tickConditions).
  void tickVirusBar();

private:
  void poopOnGround();
  void leavePoopPile();
  [[nodiscard]] std::int32_t poopLevelAfterGoing() const;
  void loseWeightAfterPoop();

  PartnerCore* core_;
};

} // namespace dwe::game::partner
