#include <SessionRecorder.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::game::gym {

namespace {

std::int32_t apart(Point from, Point to) {
  return static_cast<std::int32_t>(std::lround(
      std::hypot(static_cast<double>(to.x - from.x), static_cast<double>(to.z - from.z))));
}

} // namespace

void SessionRecorder::arrive() {
  arriving_ = true;
  awarded_ = false;
  record_ = {};
}

void SessionRecorder::award(const Award& award) {
  record_.award = award;
  awarded_ = true;
}

void SessionRecorder::watch(GymPorts& ports) {
  const std::optional<Point> seen = ports.partnerPosition();
  if (!seen) {
    return;
  }
  if (std::exchange(arriving_, false)) {
    inSession_ = true;
    arrival_ = *seen;
    lastSeen_ = *seen;
    jumped_ = false;
    return;
  }
  if (!inSession_) {
    return;
  }
  ++record_.frames;
  record_.maxOffset = std::max(record_.maxOffset, apart(arrival_, *seen));
  if (!std::exchange(jumped_, false)) {
    record_.path += apart(lastSeen_, *seen);
  }
  lastSeen_ = *seen;
  if (std::exchange(awarded_, false)) {
    inSession_ = false;
  }
}

} // namespace dwe::game::gym
