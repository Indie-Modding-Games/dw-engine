#pragma once

#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// The hours and days the partner lives through: its age, the hours its evolution counts and the
// lifetime they cost (clock.c: tickGameClock).
class PartnerDays {
public:
  explicit PartnerDays(PartnerCore& core) : core_(&core) {}

  // The clock's own rules for a frame, on the first frame of each hour and of each day.
  void stepClock(const FrameTime& time);
  // A new day; a new year may change the tamer's level.
  void startDay(const FrameTime& time);
  // Days a jump of the clock crossed.
  void addDays(std::int64_t days, bool ages);

private:
  PartnerCore* core_;
};

} // namespace dwe::game::partner
