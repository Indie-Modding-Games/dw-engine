#pragma once

#include <CoreError.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// What a training session gave.
struct TrainingResult {
  StatBlock gains;
};

// What takes the partner's time in one go: battles, training and the scripts' time skips. Each
// passes its time with its own accounting instead of the frame by frame rules, as the original
// does.
class PartnerActivities {
public:
  explicit PartnerActivities(PartnerCore& core) : core_(&core) {}

  // A battle the battle system settled ended: its care, injury, lives and minutes as it gives them,
  // with the partner's hourly accounting when the battle ends an hour (tamer.c: advanceBattleTime).
  // Its stats after the battle come in with setStats and addStatGains first.
  void applyBattle(const BattleConsequences& battle, ruleset::GameClock& clock);
  // A training session: its gains, and an hour passes with its own accounting.
  core::Result<TrainingResult> train(const TrainingRequest& request, ruleset::GameClock& clock);
  // A script's time skip (resting, waiting): the hours' effects on the care, before the session
  // moves the clock (partner_impl.c: skipHours).
  void skipHours(std::int32_t hours, const ruleset::GameClock& clock);
  // Co-op: a world midnight at `clock`'s time that the partner was ahead of (a training course's
  // hour already lived it) still starts its day, without the hour's accounting.
  void startWorldDay(const ruleset::GameClock& clock);
  // The clock was moved `days` midnights on to `clock`'s time without the partner living them: the
  // new days start for the world, and its age, care and lifetime stay.
  void crossDays(std::int64_t days, const ruleset::GameClock& clock);

private:
  // The care accounting of time passed in one go: the hours awake while sleepy and with an injury
  // or a sickness, the hunger window or the food timer, and the toilet urge or the poop timer.
  struct PassedTime {
    std::int32_t hours = 0;
    std::int32_t windowSteps = 0;
    std::int32_t foodMinutes = 0;
    std::int32_t urgeFrames = 0;
    std::int32_t poopSteps = 0;
  };
  void passTime(const PassedTime& passed);
  void passBattleTime(ruleset::GameClock& clock, const BattleConsequences& battle);
  void passTrainingHour(const TrainingPlace& place, const TrainingCourse& course,
                        ruleset::GameClock& clock, bool sharedClock);
  // How many times a skip of hours from this hour checks the unhappiness (skipHours).
  [[nodiscard]] std::int32_t unhappyChecksWhileSkipping(std::int32_t hour,
                                                        std::int32_t hours) const;

  PartnerCore* core_;
};

} // namespace dwe::game::partner
