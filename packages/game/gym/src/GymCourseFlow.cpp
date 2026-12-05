#include <CoreLog.hpp>
#include <GymCourseFlow.hpp>

#include <type_traits>
#include <variant>

namespace dwe::game::gym {

CourseRun::CourseRun(const GymRules& gym, const CourseRules& course, bool withSlots)
    : steps_(gym, course, withSlots) {
  core::logDebug("[port:gym] TRN_setup*Training (src/trn): course {}, roulette {}", course.id,
                 withSlots);
}

void CourseRun::tick(GymPorts& ports, double seconds, double frameSeconds, const GymInput& input) {
  pending_.confirm = pending_.confirm || input.confirm;
  pending_.cancel = pending_.cancel || input.cancel;
  pending_.cancelHeld = pending_.cancelHeld || input.cancelHeld;
  if (steps_.finished || frameSeconds <= 0.0) {
    return;
  }
  pendingSeconds_ += seconds;
  while (pendingSeconds_ >= frameSeconds && !steps_.finished) {
    pendingSeconds_ -= frameSeconds;
    frame(ports, pending_);
    pending_ = {};
  }
}

void CourseRun::frame(GymPorts& ports, const GymInput& input) {
  // The boxes tick on their own (trn_hud.c: TRN_tickPostTrainingStatsBox), whatever the course
  // does.
  steps_.hud.tick(ports, steps_.gym->count, input);
  std::visit(
      [&](const auto& detail) {
        using Detail = std::decay_t<decltype(detail)>;
        if constexpr (std::is_same_v<Detail, HpCourse>) {
          steps::hpFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, MpCourse>) {
          steps::mpFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, OffenseCourse>) {
          steps::offenseFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, DefenseCourse>) {
          steps::defenseFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, SpeedCourse>) {
          steps::speedFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, BrainCourse>) {
          steps::brainFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, DefensePulseCourse>) {
          steps::defensePulseFrame(steps_, ports, detail, input);
        } else if constexpr (std::is_same_v<Detail, DefenseDropCourse>) {
          steps::defenseDropFrame(steps_, ports, detail, input);
        } else {
          steps::treadmillFrame(steps_, ports, detail, input);
        }
      },
      steps_.course->detail);
  // tamer.c: tamerTickTraining, state 1: the player turns to the partner every frame.
  if (steps_.watching) {
    ports.lookAt(Actor::Tamer, Actor::Partner);
  }
  steps_.recorder.watch(ports);
}

} // namespace dwe::game::gym
