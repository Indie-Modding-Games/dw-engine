#pragma once

#include <CoreError.hpp>
#include <Field.hpp>

#include <string>
#include <string_view>

#include "GymBatchBox.hpp"
#include "GymBoxes.hpp"
#include "GymCoopGate.hpp"
#include "GymCourse.hpp"
#include "GymGate.hpp"
#include "GymScreenDesc.hpp"

namespace dwe::app {

// gym("<course>"): runs a course of the gym (gym.yaml: courses), on its map only.
inline constexpr std::string_view GymCommand = "gym";

// The town gym on the field (src/trn): a course runs while the field goes on without the player's
// control, and its stats box counts the gains. The story starts it with routines 39 and 7 and
// waits for takeComplete(); the console starts a course directly.
class GymScreen {
public:
  // Everything in `desc` must outlive this object.
  explicit GymScreen(const GymScreenDesc& desc);

  // Routine 39 (map.c: loadTrainingLibrary): the course about to start is not complete.
  void loadLibrary();
  // Routine 7: the course the story's course variable picks.
  core::Result<void> startChosen();
  // A course by id (gym.yaml: courses).
  core::Result<void> start(std::string_view course);
  // tamer.c: isTrainingComplete: whether the last course finished, once.
  [[nodiscard]] bool takeComplete();

  // Batch training (gym_batch.hpp): how many sessions a course the story starts runs in a row, and
  // the box it asks the player with between two of them.
  [[nodiscard]] GymBatchBox& batch() { return batch_; }
  // Once per frame: starts the next session of a batch once the last one's boxes closed and the
  // field is idle (`moment`, whose map this screen fills in).
  void continueBatch(GymBatchMoment moment);

  // Whether a course runs (or waits for the co-op host's answer): the player has no control
  // meanwhile.
  [[nodiscard]] bool active() const { return course_.run() != nullptr || coop_.waiting(); }
  // Co-op: the host's gate for every course; none alone, where a course starts at once.
  void setGate(GymGate* gate) { follow(coop_.set(gate, course_)); }
  // The running course's id (gym.yaml: courses), empty when none runs.
  [[nodiscard]] std::string courseId() const;

  // The original's cancel (dw/input.h: CANCEL_BUTTON, the triangle on the American pad) is the
  // menu button here: while a course runs it ends the session instead of opening the menu.
  void pressCancel(bool pressed, bool held) { course_.pressCancel(pressed, held); }

  // One logic tick of the course, with the player's buttons. Without a course it only closes the
  // stats box of the last one.
  void tick(double seconds, const game::field::FieldInput& intent);

  // Once per frame: shows the roulette while it runs, and the stats box while a course counts its
  // gains.
  void update() { boxes_.update(course_.run(), course_.notices()); }

private:
  void follow(GymGateOutcome outcome);

  GymScreenDesc desc_;
  GymCourse course_;
  GymCoopGate coop_;
  GymBatchBox batch_;
  GymBoxes boxes_;
  bool complete_ = false;
};

} // namespace dwe::app
