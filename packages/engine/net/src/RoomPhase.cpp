#include <RoomPhase.hpp>

namespace dwe::net {

std::string_view roomPhaseName(RoomPhase phase) {
  switch (phase) {
  case RoomPhase::Connecting:
    return "connecting";
  case RoomPhase::Open:
    return "open";
  case RoomPhase::Connected:
    return "connected";
  case RoomPhase::Ready:
    return "ready";
  case RoomPhase::Playing:
    return "playing";
  case RoomPhase::Closed:
    return "closed";
  }
  return "closed";
}

} // namespace dwe::net
