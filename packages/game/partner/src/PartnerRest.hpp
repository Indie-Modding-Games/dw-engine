#pragma once

#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// Sleep: getting sleepy, the nights slept or missed, and the rest a night gives (partner_impl.c:
// tickSleepMechanics, sleepRegen, handleSleeping; partner.c: partnerTickSleep).
class PartnerRest {
public:
  explicit PartnerRest(PartnerCore& core) : core_(&core) {}

  // Whether the partner is sleepy enough to be put to bed.
  [[nodiscard]] bool canSleep() const;
  // Sleeps until its wake hour: the clock jumps there and the night is accounted. Emits Slept, and
  // NewDay if midnight passed.
  void sleep(ruleset::GameClock& clock, const SleepContext& context);
  // A night cut short: takes back the part of its rest (HP, MP and tiredness) it did not sleep.
  void loseRest(std::int32_t hp, std::int32_t mp, std::int32_t tiredness);
  void regainRest(std::int32_t hp, std::int32_t mp, std::int32_t tiredness);

  void tick(const FrameTime& time);

private:
  void tickSleepiness(const FrameTime& time, bool wasSleepy);
  void cutAwakeTime();
  // The wake hour came and the partner was never put to bed.
  void missSleep();
  void regenerateWhileAsleep(std::int32_t hour, std::int32_t minute, const SleepContext& context);
  [[nodiscard]] std::int32_t hoursUntilWake(std::int32_t hour) const;
  void wakeUp(std::int32_t hour, std::int32_t minute, std::int32_t hoursSlept);

  PartnerCore* core_;
};

} // namespace dwe::game::partner
