#pragma once

#include <GymCoursePorts.hpp>
#include <GymCourseTypes.hpp>
#include <GymRules.hpp>
#include <SlotMachine.hpp>
#include <StatCountup.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::gym {

// The boxes over a session: the roulette that decides it (when the run plays with it) and the
// stats box that counts its gains.
class TrainingHud {
public:
  explicit TrainingHud(bool withSlots) : withSlots_(withSlots) {}

  // One frame of the stats box (trn_hud.c: TRN_tickPostTrainingStatsBox) and of the roulette.
  void tick(GymPorts& ports, const CountRules& count, const GymInput& input);
  // TRN_startSlotSession (TRN2_ the same): the session's first tick opens the machine; here the
  // run holds the machine itself.
  void startSlots(GymPorts& ports, const SlotRules& rules, std::int32_t symbol);
  // TRN_startSlotSpin: the partner is at the machine.
  void startSpin();
  // TRN_award*TrainingGains: closes the roulette and opens the stats box on the session's gains.
  Award award(GymPorts& ports, const CountRules& count, const CourseRules& course);
  // TRN_closeUIBox.
  void closeStats() { countup_.reset(); }

  [[nodiscard]] bool withSlots() const { return withSlots_; }
  // The roulette gave its rate.
  [[nodiscard]] bool decided() const { return slots_.has_value() && slots_->result().has_value(); }
  // No stats box, or it counted everything.
  [[nodiscard]] bool counted() const { return !countup_.has_value() || countup_->done(); }
  [[nodiscard]] const std::optional<StatCountup>& countup() const { return countup_; }
  [[nodiscard]] const std::optional<SlotMachine>& slots() const { return slots_; }

private:
  bool withSlots_ = false;
  std::optional<StatCountup> countup_;
  std::optional<SlotMachine> slots_;
};

} // namespace dwe::game::gym
