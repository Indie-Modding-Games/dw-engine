#pragma once

#include <CoopProtocol.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::coop {

enum class LinkPhase : std::uint8_t { Connecting, Ready, Rejected, Failed, Left };
enum class LinkFailure : std::uint8_t {
  None,
  NoAnswer,
  Silence,
  ProtocolMismatch,
  VersionMismatch,
  ContentMismatch,
  RoomFull,
  Busy,
  // The game is under way and closed to new players.
  RoomClosed,
  Damaged,
  Disconnected
};

// How a coop link stands: connecting, ready, or ended (rejected, failed or left) and why.
class LinkStatus {
public:
  [[nodiscard]] LinkPhase phase() const { return phase_; }
  [[nodiscard]] LinkFailure failure() const { return failure_; }
  // Why the other side said it left (once the phase is Left by its message); none when the link
  // dropped without a word.
  [[nodiscard]] std::optional<LeaveReason> leaveReason() const { return leaveReason_; }

protected:
  // Rejected, failed or left: the first of these holds, whatever the transport does next.
  [[nodiscard]] bool ended() const {
    return phase_ == LinkPhase::Rejected || phase_ == LinkPhase::Failed ||
           phase_ == LinkPhase::Left;
  }
  void enter(LinkPhase phase, LinkFailure failure = LinkFailure::None) {
    phase_ = phase;
    if (failure != LinkFailure::None)
      failure_ = failure;
  }
  void heardLeave(LeaveReason reason) {
    leaveReason_ = reason;
    phase_ = LinkPhase::Left;
  }

private:
  LinkPhase phase_ = LinkPhase::Connecting;
  LinkFailure failure_ = LinkFailure::None;
  std::optional<LeaveReason> leaveReason_;
};

} // namespace dwe::game::coop
