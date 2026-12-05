#pragma once

#include <GymCoursePorts.hpp>
#include <GymCourseTypes.hpp>
#include <GymRules.hpp>
#include <SlotMachine.hpp>
#include <StatCountup.hpp>

#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym {

// One run of a course, as trn_*.c: TRN_tick*Training: the actors walk to the machine, the partner
// works until the session ends or the player cancels, the stats box counts the gains, and the
// partner goes back. It steps whole frames of the original; each course's steps are numbered as
// the original's TRAINING_STATE.
class CourseRun {
public:
  // The rules must outlive the run. With the roulette, it decides when the session ends and the
  // rate of the gains.
  CourseRun(const GymRules& gym, const CourseRules& course, bool withSlots);

  // Real seconds of a logic tick; `frameSeconds` is how long a frame of the original lasts.
  void tick(GymPorts& ports, double seconds, double frameSeconds, const GymInput& input);

  // TRAINING_COMPLETE.
  [[nodiscard]] bool finished() const { return steps_.finished; }
  // The stats box while it is on screen.
  [[nodiscard]] const std::optional<StatCountup>& countup() const { return steps_.hud.countup(); }
  [[nodiscard]] const CourseRules& course() const { return *steps_.course; }
  // The roulette while it is on screen.
  [[nodiscard]] const std::optional<SlotMachine>& slots() const { return steps_.hud.slots(); }
  // The session so far; complete once it has its award.
  [[nodiscard]] const SessionRecord& record() const { return steps_.recorder.record(); }

private:
  void frame(GymPorts& ports, const GymInput& input);

  steps::CourseSteps steps_;
  double pendingSeconds_ = 0.0;
  // An input seen during a tick that steps no frame still counts on the next frame.
  GymInput pending_;
};

} // namespace dwe::game::gym
