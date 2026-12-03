#include "GymCoopGate.hpp"

#include <dwe/core/log.hpp>

#include <utility>

namespace dwe::app {

void GymCoopGate::want(std::string_view course, bool withSlots) {
  pending_ = std::string{course};
  pendingSlots_ = withSlots;
  gate_->want(course);
}

GymGateOutcome GymCoopGate::set(GymGate* gate, GymCourse& course) {
  if (gate == gate_) {
    return GymGateOutcome::None;
  }
  gate_ = gate;
  if (gate_ != nullptr || !pending_) {
    return GymGateOutcome::None;
  }
  const std::string waiting = *std::exchange(pending_, std::nullopt);
  return course.launch(waiting, pendingSlots_, 0) ? GymGateOutcome::Launched
                                                  : GymGateOutcome::Failed;
}

GymGateOutcome GymCoopGate::follow(GymCourse& course) {
  if (gate_ == nullptr) {
    return GymGateOutcome::None;
  }
  if (pending_) {
    const GymGate::Answer answer = gate_->answer();
    if (answer == GymGate::Answer::Wait) {
      return GymGateOutcome::None;
    }
    const std::string waiting = *std::exchange(pending_, std::nullopt);
    if (answer == GymGate::Answer::Refused ||
        !course.launch(waiting, pendingSlots_, gate_->spot())) {
      core::logInfo("gym: the co-op host refused the course {}", waiting);
      return GymGateOutcome::Ended;
    }
    gate_->phase(game::coop::TrainingPhase::Running);
    return GymGateOutcome::Launched;
  }
  if (course.run() != nullptr && gate_->takeAbort()) {
    core::logWarning("gym: the co-op host ended the course {}; its partner goes back to its player",
                     course.run()->course().id);
    course.abort();
    gate_->phase(game::coop::TrainingPhase::Idle);
    return GymGateOutcome::Ended;
  }
  return GymGateOutcome::None;
}

void GymCoopGate::tellPhase(const game::gym::CourseRun& run) {
  if (gate_ == nullptr) {
    return;
  }
  if (!run.record().award.has_value()) {
    gate_->phase(game::coop::TrainingPhase::Running);
  } else if (run.countup().has_value() && !run.countup()->done()) {
    gate_->phase(game::coop::TrainingPhase::Awarding);
  } else {
    gate_->phase(game::coop::TrainingPhase::Releasing);
  }
}

void GymCoopGate::idle() {
  if (gate_ != nullptr) {
    gate_->phase(game::coop::TrainingPhase::Idle);
  }
}

} // namespace dwe::app
