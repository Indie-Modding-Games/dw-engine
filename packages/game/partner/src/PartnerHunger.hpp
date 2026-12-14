#pragma once

#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// Hunger and food: the meals the partner waits for, what it refuses and what eating does
// (partner_impl.c: tickHungerMechanics, partnerHandleFoodFeed; item.c: handleFood).
class PartnerHunger {
public:
  explicit PartnerHunger(PartnerCore& core) : core_(&core) {}

  // Whether the partner refuses an offered item; a refusal readies a stronger scold. A care-free
  // partner refuses every food.
  [[nodiscard]] bool refuses(const ItemOffer& offer);
  // Eats a food it did not refuse (item.c: handleFood, then partnerHandleFoodFeed); a meal that
  // ends the hunger sets the next one from the clock's time.
  void eat(const FoodEffect& food, const ruleset::GameClock& clock);
  // After a story order changed a stat: the energy stops at the species' cap, and a hungry partner
  // whose energy reached the threshold is fed (script_interp.c: scriptUpdateEnergyBoundaries).
  void keepEnergyInBounds(const ruleset::GameClock& clock);

  void tick(const FrameTime& time);

private:
  void applyFood(const FoodEffect& food);
  void answerHunger(const FoodEffect& food, std::int32_t hour, std::int32_t minute);
  void closeHungerWindow(std::int32_t hour, std::int32_t minute);

  PartnerCore* core_;
};

} // namespace dwe::game::partner
