#pragma once

#include <GymCoursePorts.hpp>
#include <GymCourseTypes.hpp>
#include <GymRules.hpp>

namespace dwe::game::gym {

// The session's record after each frame: the partner's position from its arrival to the award.
class SessionRecorder {
public:
  // TRN_startSlotSpin: the partner is at the machine; the next frame's position is the arrival.
  void arrive();
  // placePartner: a jump the record's path leaves out.
  void jump() { jumped_ = true; }
  // The award's frame is the session's last.
  void award(const Award& award);
  void watch(GymPorts& ports);
  [[nodiscard]] const SessionRecord& record() const { return record_; }

private:
  SessionRecord record_;
  // Arrived but not yet watched, under way, and where the partner arrived and was last seen.
  bool arriving_ = false;
  bool inSession_ = false;
  bool awarded_ = false;
  bool jumped_ = false;
  Point arrival_{};
  Point lastSeen_{};
};

} // namespace dwe::game::gym
