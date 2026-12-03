#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/gym/course_flow.hpp>
#include <dwe/game/gym/gym_rules.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "GymPorts.hpp"
#include "GymScreenDesc.hpp"

namespace dwe::app {

// A course found on the player's map, and whether the roulette runs over it.
struct GymStart {
  std::string course;
  bool withSlots = false;
};

// What a tick of the course tells the screen.
struct GymCourseTick {
  // A cancel before the award ended the session early.
  bool cancelledEarly = false;
  // The session's award came: its record is ready to publish.
  bool awarded = false;
};

// One course of the gym on the field: the rules read when it starts, its run and the brains
// course's lines under the stats.
class GymCourse {
public:
  explicit GymCourse(const GymScreenDesc& desc);
  GymCourse(const GymCourse&) = delete;
  GymCourse& operator=(const GymCourse&) = delete;
  GymCourse(GymCourse&&) = delete;
  GymCourse& operator=(GymCourse&&) = delete;
  ~GymCourse();

  // Reads the gym's rules and finds the course on the player's map; an error off its map.
  core::Result<GymStart> prepare(std::string_view course);
  // Starts a course of the rules read last at the co-op machine's `spot`; false when the map has
  // no such course.
  bool launch(std::string_view course, bool withSlots, std::uint8_t spot);
  void pressCancel(bool pressed, bool held);
  GymCourseTick tick(double seconds, const game::field::FieldInput& intent);
  // The run once it finished: true once, and the run goes.
  [[nodiscard]] bool takeFinished();
  // The co-op host ended it: the partner goes back to its player.
  void abort();
  [[nodiscard]] const game::gym::CourseRun* run() const { return run_.get(); }
  [[nodiscard]] const std::vector<GymNotice>& notices() const { return notices_; }

private:
  struct Presses {
    bool cancelPressed = false;
    bool cancelHeld = false;
    bool recordPublished = false;
  };

  const GymScreenDesc* desc_;
  game::gym::GymRules rules_;
  std::vector<GymNotice> notices_;
  std::unique_ptr<GymPorts> ports_;
  std::unique_ptr<game::gym::CourseRun> run_;
  Presses presses_;
};

} // namespace dwe::app
