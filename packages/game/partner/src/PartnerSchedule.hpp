#pragma once

#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// When the partner gets sleepy and hungry next, and the care that starts again with a species
// (partner_impl.c: setSleepTimes, setFoodTimer, resetPartnerPara).
class PartnerSchedule {
public:
  explicit PartnerSchedule(PartnerCore& core) : core_(&core) {}

  void setSleepTimes(std::int32_t hour);
  // The night after a wake (tickSleepMechanics and handleSleeping set it alike).
  void scheduleNextSleep();
  [[nodiscard]] const SleepPattern& sleepPattern() const;
  [[nodiscard]] const SleepyPenalty& sleepyPenalty() const;
  [[nodiscard]] std::int32_t awakeCutsPerHour() const;
  // How much later the traits put it to sleep: the sleep keeps at least an hour.
  [[nodiscard]] std::int32_t laterHours(std::int32_t asleepHours) const;
  void setFoodTimer(std::int32_t hour, std::int32_t minute);
  // resetPartnerPara.
  void resetCare(std::int32_t hour, std::int32_t minute);
  // Starts the care of a species (initializePartner, initializeEvolvedPartner,
  // initializeReincarnatedPartner).
  void startCare(std::int32_t hour, std::int32_t minute);

private:
  [[nodiscard]] std::int32_t nextAdultMealHour(std::int32_t hour) const;

  PartnerCore* core_;
};

} // namespace dwe::game::partner
