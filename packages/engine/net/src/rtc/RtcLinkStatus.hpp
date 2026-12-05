#pragma once

#include <PeerLink.hpp>

namespace dwe::net {

// Where a WebRTC link is, and why it failed.
class RtcLinkStatus {
public:
  [[nodiscard]] PeerState state() const { return state_; }
  [[nodiscard]] PeerFailure failure() const { return failure_; }
  [[nodiscard]] bool failed() const { return state_ == PeerState::Failed; }
  void open() { state_ = PeerState::Open; }
  // Fails the link, logging why; once failed it stays so.
  void fail(PeerFailure why);

private:
  PeerState state_ = PeerState::Connecting;
  PeerFailure failure_ = PeerFailure::None;
};

} // namespace dwe::net
