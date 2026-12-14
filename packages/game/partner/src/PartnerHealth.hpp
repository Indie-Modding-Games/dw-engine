#pragma once

#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// Sickness and injuries, lives and the lifetime, and death (partner_impl.c:
// tickSicknessMechanics, tickDeathCondition; item.c: handleStatusItems).
class PartnerHealth {
public:
  explicit PartnerHealth(PartnerCore& core) : core_(&core) {}

  // A medicine or a bandage (item.c: handleStatusItems, handleMedicineHealing); true if it cured a
  // sickness.
  bool cure(const CureEffect& cure);
  // The lost life's scene ran on a partner counted dead with lives and lifetime left (a save or a
  // debug command made it so): it lives on, as the original's partner does once MURD_tick is over.
  // False when the partner stays as it was.
  bool surviveLostLife();
  // Changes the remaining lifetime (item.c: modifyLifetime; +96 hours on reaching ultimate without
  // an item).
  void addLifetime(std::int32_t hours);

  void fallSick();
  // A sickness from outside the care rules (the weather's): none for a care-free or already sick
  // partner; true when it fell sick.
  bool catchSickness();
  void cureInjury();
  void cureSickness();
  // item.c: handleItemSickness.
  void rollFoodSickness(std::int32_t percent);
  void loseLife();
  void spendLifetime(std::int32_t hours);
  void loseUnhappyLifetime();
  // The hour after waking holds back death, a long injury or sickness and the virus form.
  [[nodiscard]] bool inProtectedHour(std::int32_t hour) const;

  void tickDeath(const FrameTime& time, const CareContext& context);
  void tickSickness(const FrameTime& time, const CareContext& context);
  void tickUnhappyLifetime(const FrameTime& time);

private:
  void die(LifePhase phase);
  void tickLongIllness(bool wasSick, const CareContext& context);

  PartnerCore* core_;
};

} // namespace dwe::game::partner
