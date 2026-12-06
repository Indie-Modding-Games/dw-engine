#pragma once

#include <PeerLink.hpp>
#include <RoomPhase.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::net {

// Where a room is in its phases, and how it ended.
class RoomPhases {
public:
  // Moves to `next` if the room's phases allow it and returns the phase it left; nothing when it is
  // already there or the phases do not allow it.
  std::optional<RoomPhase> enter(RoomPhase next, std::string_view code);

  [[nodiscard]] RoomPhase phase() const { return phase_; }
  // Ever reached Connected: the directory's entry outlives the room then, so «closed» is told.
  [[nodiscard]] bool connectedOnce() const { return connectedOnce_; }
  void endedBy(PeerFailure failure) { failure_ = failure; }
  void endedBecause(std::string reason) { reason_ = std::move(reason); }
  [[nodiscard]] PeerFailure failure() const { return failure_; }
  [[nodiscard]] const std::string& reason() const { return reason_; }

private:
  RoomPhase phase_ = RoomPhase::Connecting;
  bool connectedOnce_ = false;
  PeerFailure failure_ = PeerFailure::None;
  std::string reason_;
};

} // namespace dwe::net
