#include "room/RoomPhases.hpp"

#include <CoreLog.hpp>

namespace dwe::net {

namespace {

// Which phases follow which: the room only moves forwards, but for taking «ready» back.
bool allowed(RoomPhase from, RoomPhase to) {
  if (to == RoomPhase::Closed) {
    return from != RoomPhase::Closed;
  }
  switch (from) {
  case RoomPhase::Connecting:
    return to == RoomPhase::Open || to == RoomPhase::Connected;
  case RoomPhase::Open:
    return to == RoomPhase::Connected;
  case RoomPhase::Connected:
    return to == RoomPhase::Ready || to == RoomPhase::Playing;
  case RoomPhase::Ready:
    return to == RoomPhase::Connected || to == RoomPhase::Playing;
  case RoomPhase::Playing:
  case RoomPhase::Closed:
    return false;
  }
  return false;
}

} // namespace

std::optional<RoomPhase> RoomPhases::enter(RoomPhase next, std::string_view code) {
  if (next == phase_) {
    return std::nullopt;
  }
  if (!allowed(phase_, next)) {
    core::logDebug("rooms: {} cannot go to {}", roomPhaseName(phase_), roomPhaseName(next));
    return std::nullopt;
  }
  core::logInfo("rooms: room {} {} -> {}", code.empty() ? std::string_view{"-"} : code,
                roomPhaseName(phase_), roomPhaseName(next));
  const RoomPhase from = phase_;
  phase_ = next;
  connectedOnce_ = connectedOnce_ || next == RoomPhase::Connected;
  return from;
}

} // namespace dwe::net
