#pragma once

#include <dwe/game/gym/course_flow.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "GymCourse.hpp"
#include "GymGate.hpp"

namespace dwe::app {

// What following the co-op gate did to the course.
enum class GymGateOutcome : std::uint8_t {
  None,
  Launched,
  // The waiting course is not on the map: the story goes on.
  Failed,
  // The host refused or ended the course: the batch stops too.
  Ended,
};

// The co-op gate a course asks before it starts (GymGate), with the course that waits on its
// answer.
class GymCoopGate {
public:
  [[nodiscard]] bool linked() const { return gate_ != nullptr; }
  [[nodiscard]] bool waiting() const { return pending_.has_value(); }
  // The course asks the host for a spot of its machine.
  void want(std::string_view course, bool withSlots);
  // A course that waited on a gate that went starts alone.
  GymGateOutcome set(GymGate* gate, GymCourse& course);
  // Once per tick: the host's answer to the waiting course, or its end of the running one.
  GymGateOutcome follow(GymCourse& course);
  // Tells the host how the running course goes.
  void tellPhase(const game::gym::CourseRun& run);
  void idle();

private:
  GymGate* gate_ = nullptr;
  std::optional<std::string> pending_;
  bool pendingSlots_ = false;
};

} // namespace dwe::app
